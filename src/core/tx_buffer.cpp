#include "core/tx_buffer.hpp"

#include <cstdio>
#include <cstring>
#include <new>


namespace l2fwd {
namespace core {


// ============================================================================
// 构造函数和析构函数
// ============================================================================

common::result<void, TxBufferError> TxBuffer::create(
    common::port_id port_id,
    common::queue_id queue_id,
    const TxBufferConfig& config,
    TxBuffer& output) {

    // 验证配置
    if (!validate_config(config)) {
        return common::result<void, TxBufferError>(TxBufferError::invalid_config);
    }

    // 验证端口 ID
    if (port_id >= common::MAX_PORTS) {
        return common::result<void, TxBufferError>(TxBufferError::invalid_port_id);
    }

    // 验证队列 ID
    if (queue_id >= common::MAX_TX_QUEUES) {
        return common::result<void, TxBufferError>(TxBufferError::invalid_queue_id);
    }

    // 所有验证通过，在 output 上直接构造
    new (&output) TxBuffer(port_id, queue_id);

    // 初始化成员变量
    output.buffer_size_ = config.buffer_size;
    output.flush_interval_cycles_ = config.flush_interval_cycles;

    // 分配缓冲区内存
    output.buffer_ = new struct rte_mbuf*[output.buffer_size_];

    // 初始化缓冲区
    for (uint16_t i = 0; i < output.buffer_size_; ++i) {
        output.buffer_[i] = nullptr;
    }

    // 初始化时间戳
    output.last_flush_timestamp_ = output.read_tsc();

    return common::result<void, TxBufferError>();
}


TxBuffer::TxBuffer(common::port_id port_id,
                   common::queue_id queue_id)
    : port_id_(port_id),
      queue_id_(queue_id),
      buffer_size_(0),
      flush_interval_cycles_(0),
      buffer_(nullptr),
      count_(0),
      last_flush_timestamp_(0),
      total_tx_packets_(0),
      total_flush_count_(0) {
    // 默认构造，实际初始化在 create() 中完成
}


TxBuffer::~TxBuffer() {
    // 刷新剩余数据包
    if (count_ > 0) {
        flush();
    }

    // 释放缓冲区内存
    delete[] buffer_;
    buffer_ = nullptr;
}


// ============================================================================
// 数据面操作（noexcept 保证）
// ============================================================================

uint16_t TxBuffer::send(struct rte_mbuf** pkts, uint16_t nb_pkts) noexcept {
    if (pkts == nullptr || nb_pkts == 0) {
        return 0;
    }

    uint16_t sent = 0;

    for (uint16_t i = 0; i < nb_pkts; ++i) {
        if (!send(pkts[i])) {
            // 缓冲区已满，先刷新
            flush();

            // 刷新后再次尝试
            if (!send(pkts[i])) {
                // 刷新后仍然无法加入，停止发送
                break;
            }
        }
        ++sent;
    }

    // 检查缓冲区是否已满，如果满了则自动刷新
    if (count_ >= buffer_size_) {
        flush();
    }

    return sent;
}


bool TxBuffer::send(struct rte_mbuf* pkt) noexcept {
    if (pkt == nullptr) {
        return false;
    }

    // 检查缓冲区是否已满
    if (count_ >= buffer_size_) {
        return false;
    }

    // 将数据包加入缓冲区
    buffer_[count_] = pkt;
    ++count_;

    return true;
}


uint16_t TxBuffer::flush() noexcept {
    if (count_ == 0) {
        return 0;
    }

    // 使用 DPDK TX burst 发送数据包
    uint16_t nb_tx = rte_eth_tx_burst(port_id_, queue_id_, buffer_, count_);

    // 更新统计信息
    total_tx_packets_ += nb_tx;
    ++total_flush_count_;

    // 如果有未发送的数据包，需要释放
    if (nb_tx < count_) {
        // 释放未发送的数据包
        for (uint16_t i = nb_tx; i < count_; ++i) {
            rte_pktmbuf_free(buffer_[i]);
            buffer_[i] = nullptr;
        }
    }

    // 清空缓冲区
    count_ = 0;

    // 更新刷新时间戳
    last_flush_timestamp_ = read_tsc();

    return nb_tx;
}


bool TxBuffer::needs_flush() const noexcept {
    common::cycle_count current_tsc = read_tsc();
    common::cycle_count elapsed = current_tsc - last_flush_timestamp_;

    return elapsed >= flush_interval_cycles_;
}


uint16_t TxBuffer::get_count() const noexcept {
    return count_;
}


// ============================================================================
// 控制面操作
// ============================================================================

common::port_id TxBuffer::get_port_id() const {
    return port_id_;
}


common::queue_id TxBuffer::get_queue_id() const {
    return queue_id_;
}


uint16_t TxBuffer::get_buffer_size() const {
    return buffer_size_;
}


uint64_t TxBuffer::get_flush_interval() const {
    return flush_interval_cycles_;
}


common::result<void, TxBufferError>
TxBuffer::set_flush_interval(uint64_t interval_cycles) {
    if (interval_cycles < MIN_FLUSH_INTERVAL_CYCLES ||
        interval_cycles > MAX_FLUSH_INTERVAL_CYCLES) {
        return common::result<void, TxBufferError>(TxBufferError::invalid_flush_interval);
    }

    flush_interval_cycles_ = interval_cycles;
    return common::result<void, TxBufferError>();
}


TxBufferStatus TxBuffer::get_status() const {
    TxBufferStatus status;
    status.port_id = port_id_;
    status.queue_id = queue_id_;
    status.buffer_size = buffer_size_;
    status.current_count = count_;
    status.is_empty = (count_ == 0);
    status.is_full = (count_ >= buffer_size_);
    status.last_flush_timestamp = last_flush_timestamp_;
    status.total_tx_packets = total_tx_packets_;
    status.total_flush_count = total_flush_count_;

    return status;
}


void TxBuffer::reset_stats() {
    total_tx_packets_ = 0;
    total_flush_count_ = 0;
}


void TxBuffer::clear() {
    // 清空缓冲区计数
    count_ = 0;

    // 更新刷新时间戳
    last_flush_timestamp_ = read_tsc();
}


// ============================================================================
// 静态工具函数
// ============================================================================

bool TxBuffer::validate_config(const TxBufferConfig& config) {
    // 检查缓冲区大小
    if (config.buffer_size == 0 || config.buffer_size > MAX_TX_BUFFER_SIZE) {
        return false;
    }

    // 检查刷新间隔
    if (config.flush_interval_cycles < MIN_FLUSH_INTERVAL_CYCLES ||
        config.flush_interval_cycles > MAX_FLUSH_INTERVAL_CYCLES) {
        return false;
    }

    return true;
}


// ============================================================================
// 内部辅助方法
// ============================================================================

bool TxBuffer::is_valid_port_id(common::port_id port_id) const {
    return port_id < common::MAX_PORTS;
}


bool TxBuffer::is_valid_queue_id(common::queue_id queue_id) const {
    return queue_id < common::MAX_TX_QUEUES;
}


common::cycle_count TxBuffer::read_tsc() const {
    return rte_rdtsc();
}


} // namespace core
} // namespace l2fwd
