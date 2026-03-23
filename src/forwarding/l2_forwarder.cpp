#include "forwarding/l2_forwarder.hpp"

#include <ctime>
#include <cstring>

#include <rte_cycles.h>
#include <rte_errno.h>
#include <rte_ethdev.h>


namespace l2fwd {
namespace forwarding {


// ============================================================================
// 构造函数和析构函数
// ============================================================================

L2Forwarder::L2Forwarder(core::PortManager& port_manager,
                         const L2ForwarderConfig& config)
    : port_manager_(port_manager),
      config_(),
      mac_table_(),
      mac_table_count_(0),
      forwarding_ports_(),
      forwarding_port_count_(0),
      port_stats_(),
      tx_buffers_(),
      rx_buffer_(nullptr),
      rx_buffer_size_(0) {
    // 验证配置
    if (!validate_config(config)) {
        throw L2ForwarderConfigInvalidException("Invalid L2 forwarder configuration");
    }

    // 保存配置
    config_ = config;

    // 初始化 MAC 表
    for (uint32_t i = 0; i < MAC_TABLE_SIZE; ++i) {
        mac_table_[i].valid = false;
    }

    // 初始化端口列表
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        forwarding_ports_[i] = common::INVALID_PORT_ID;
        port_stats_[i] = nullptr;
        tx_buffers_[i] = nullptr;
    }

    // 分配 RX 缓冲区
    rx_buffer_size_ = config_.rx_burst_size;
    rx_buffer_ = new struct rte_mbuf*[rx_buffer_size_];
    for (uint16_t i = 0; i < rx_buffer_size_; ++i) {
        rx_buffer_[i] = nullptr;
    }
}


L2Forwarder::~L2Forwarder() {
    // 释放 RX 缓冲区
    delete[] rx_buffer_;
    rx_buffer_ = nullptr;

    // 释放 TX 缓冲区
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        if (tx_buffers_[i] != nullptr) {
            delete tx_buffers_[i];
            tx_buffers_[i] = nullptr;
        }
    }

    // 释放统计信息
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_stats_[i] != nullptr) {
            delete port_stats_[i];
            port_stats_[i] = nullptr;
        }
    }
}


// ============================================================================
// 数据面操作（noexcept 保证）
// ============================================================================

uint16_t L2Forwarder::forward_packets(common::port_id rx_port_id,
                                      ForwardResult& result) noexcept {
    // 重置结果
    result.reset();

    // 检查端口是否有效
    if (!is_valid_port_id(rx_port_id)) {
        return 0;
    }

    // 接收数据包
    uint16_t nb_rx = rx_burst(rx_port_id, rx_buffer_, rx_buffer_size_);
    result.rx_count = nb_rx;

    if (nb_rx == 0) {
        return 0;
    }

    // 按目的端口分组数据包
    // 为每个端口分配临时数组
    struct rte_mbuf* temp_buffers[common::MAX_PORTS][32];
    uint16_t tx_counts[common::MAX_PORTS];

    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        tx_counts[i] = 0;
        for (uint16_t j = 0; j < 32; ++j) {
            temp_buffers[i][j] = nullptr;
        }
    }

    // 处理每个接收的数据包
    for (uint16_t i = 0; i < nb_rx; ++i) {
        struct rte_mbuf* pkt = rx_buffer_[i];
        if (pkt == nullptr) {
            continue;
        }

        // 提取 MAC 地址
        dpdk::MacAddr src_mac = extract_src_mac(pkt);
        dpdk::MacAddr dst_mac = extract_dst_mac(pkt);

        // 学习源 MAC 地址
        if (config_.mac_learning_enabled) {
            if (learn_mac_addr(src_mac, rx_port_id)) {
                ++result.learned_count;
            }
        }

        // 查找目的端口
        common::port_id dst_port = common::INVALID_PORT_ID;

        if (is_broadcast_mac(dst_mac)) {
            // 广播：发送到所有其他端口
            for (uint16_t j = 0; j < forwarding_port_count_; ++j) {
                common::port_id port_id = forwarding_ports_[j];
                if (port_id != rx_port_id && tx_counts[port_id] < 32) {
                    temp_buffers[port_id][tx_counts[port_id]] = pkt;
                    ++tx_counts[port_id];
                }
            }
            // 增加包引用计数
            for (uint16_t j = 0; j < forwarding_port_count_; ++j) {
                if (forwarding_ports_[j] != rx_port_id) {
                    rte_mbuf_refcnt_update(pkt, 1);
                }
            }
            continue;
        } else if (is_multicast_mac(dst_mac)) {
            // 多播：发送到所有其他端口
            for (uint16_t j = 0; j < forwarding_port_count_; ++j) {
                common::port_id port_id = forwarding_ports_[j];
                if (port_id != rx_port_id && tx_counts[port_id] < 32) {
                    temp_buffers[port_id][tx_counts[port_id]] = pkt;
                    ++tx_counts[port_id];
                }
            }
            continue;
        } else {
            // 单播：查找 MAC 表
            dst_port = lookup_mac_addr(dst_mac);
        }

        // 处理查找结果
        if (dst_port == common::INVALID_PORT_ID) {
            // 未知单播：泛洪到所有其他端口
            for (uint16_t j = 0; j < forwarding_port_count_; ++j) {
                common::port_id port_id = forwarding_ports_[j];
                if (port_id != rx_port_id && tx_counts[port_id] < 32) {
                    temp_buffers[port_id][tx_counts[port_id]] = pkt;
                    ++tx_counts[port_id];
                }
            }
        } else if (dst_port == rx_port_id) {
            // 目的端口与源端口相同，丢弃
            rte_pktmbuf_free(pkt);
            ++result.dropped_count;
        } else {
            // 正常转发
            if (tx_counts[dst_port] < 32) {
                temp_buffers[dst_port][tx_counts[dst_port]] = pkt;
                ++tx_counts[dst_port];
            } else {
                // 发送队列已满，丢弃
                rte_pktmbuf_free(pkt);
                ++result.dropped_count;
            }
        }
    }

    // 发送数据包到各个端口
    for (uint16_t i = 0; i < forwarding_port_count_; ++i) {
        common::port_id port_id = forwarding_ports_[i];
        if (port_id == rx_port_id) {
            continue;
        }

        if (tx_counts[port_id] > 0) {
            uint16_t nb_tx = tx_burst(port_id, temp_buffers[port_id],
                                      tx_counts[port_id]);
            result.tx_count += nb_tx;

            // 释放未发送的数据包
            if (nb_tx < tx_counts[port_id]) {
                for (uint16_t j = nb_tx; j < tx_counts[port_id]; ++j) {
                    rte_pktmbuf_free(temp_buffers[port_id][j]);
                }
                result.dropped_count += (tx_counts[port_id] - nb_tx);
            }
        }
    }

    // 刷新 TX 缓冲区
    flush_all_tx_buffers();

    return nb_rx;
}


uint16_t L2Forwarder::rx_burst(common::port_id port_id,
                                struct rte_mbuf** pkts,
                                uint16_t nb_pkts) noexcept {
    if (pkts == nullptr || nb_pkts == 0) {
        return 0;
    }

    dpdk::Ethdev* ethdev = port_manager_.get_ethdev(port_id);
    if (ethdev == nullptr) {
        return 0;
    }

    // 使用队列 0 进行接收
    uint16_t nb_rx = ethdev->rx_burst(0, pkts, nb_pkts);

    // 更新统计信息
    if (port_stats_[port_id] != nullptr) {
        uint64_t rx_bytes = 0;
        for (uint16_t i = 0; i < nb_rx; ++i) {
            rx_bytes += pkts[i]->pkt_len;
        }
        port_stats_[port_id]->add_rx_packets(nb_rx);
        port_stats_[port_id]->add_rx_bytes(rx_bytes);
    }

    return nb_rx;
}


uint16_t L2Forwarder::tx_burst(common::port_id port_id,
                                struct rte_mbuf** pkts,
                                uint16_t nb_pkts) noexcept {
    if (pkts == nullptr || nb_pkts == 0) {
        return 0;
    }

    // 使用 TX 缓冲区发送
    if (tx_buffers_[port_id] != nullptr) {
        return tx_buffers_[port_id]->send(pkts, nb_pkts);
    }

    // 直接发送
    dpdk::Ethdev* ethdev = port_manager_.get_ethdev(port_id);
    if (ethdev == nullptr) {
        return 0;
    }

    uint16_t nb_tx = ethdev->tx_burst(0, pkts, nb_pkts);

    // 更新统计信息
    if (port_stats_[port_id] != nullptr) {
        uint64_t tx_bytes = 0;
        for (uint16_t i = 0; i < nb_tx; ++i) {
            tx_bytes += pkts[i]->pkt_len;
        }
        port_stats_[port_id]->add_tx_packets(nb_tx);
        port_stats_[port_id]->add_tx_bytes(tx_bytes);

        if (nb_tx < nb_pkts) {
            port_stats_[port_id]->add_tx_dropped(nb_pkts - nb_tx);
        }
    }

    return nb_tx;
}


bool L2Forwarder::learn_mac_addr(const dpdk::MacAddr& mac_addr,
                                  common::port_id port_id) noexcept {
    // 忽略零地址和广播地址
    if (mac_addr.is_zero() || is_broadcast_mac(mac_addr)) {
        return false;
    }

    // 查找或创建条目
    uint32_t index = get_mac_table_index(mac_addr);
    MacTableEntry& entry = mac_table_[index];

    // 检查是否需要更新
    if (!entry.valid || entry.mac_addr != mac_addr ||
        entry.port_id != port_id) {
        entry.mac_addr = mac_addr;
        entry.port_id = port_id;
        entry.last_seen = get_current_seconds();
        entry.valid = true;
        return true;
    }

    // 更新时间戳
    entry.last_seen = get_current_seconds();
    return false;
}


common::port_id L2Forwarder::lookup_mac_addr(const dpdk::MacAddr& mac_addr) noexcept {
    // 处理特殊地址
    if (mac_addr.is_zero() || is_broadcast_mac(mac_addr)) {
        return common::INVALID_PORT_ID;
    }

    // 查找 MAC 表
    uint32_t index = get_mac_table_index(mac_addr);
    const MacTableEntry& entry = mac_table_[index];

    if (entry.valid && entry.mac_addr == mac_addr) {
        // 检查是否过期
        if (config_.mac_aging_enabled && is_mac_entry_expired(entry)) {
            return common::INVALID_PORT_ID;
        }
        return entry.port_id;
    }

    return common::INVALID_PORT_ID;
}


// ============================================================================
// MAC 表操作
// ============================================================================

uint32_t L2Forwarder::age_mac_entries() {
    if (!config_.mac_aging_enabled) {
        return 0;
    }

    uint32_t aged_count = 0;
    uint32_t current_time = get_current_seconds();

    for (uint32_t i = 0; i < MAC_TABLE_SIZE; ++i) {
        MacTableEntry& entry = mac_table_[i];
        if (entry.valid) {
            uint32_t elapsed = current_time - entry.last_seen;
            if (elapsed >= config_.mac_aging_time) {
                entry.valid = false;
                ++aged_count;
            }
        }
    }

    return aged_count;
}


void L2Forwarder::clear_mac_table() {
    for (uint32_t i = 0; i < MAC_TABLE_SIZE; ++i) {
        mac_table_[i].valid = false;
    }
    mac_table_count_ = 0;
}


uint32_t L2Forwarder::get_mac_table_size() const {
    uint32_t count = 0;
    for (uint32_t i = 0; i < MAC_TABLE_SIZE; ++i) {
        if (mac_table_[i].valid) {
            ++count;
        }
    }
    return count;
}


uint32_t L2Forwarder::get_mac_table_capacity() const {
    return MAC_TABLE_SIZE;
}


// ============================================================================
// 端口管理
// ============================================================================

void L2Forwarder::add_port(common::port_id port_id) {
    if (!port_manager_.has_port(port_id)) {
        throw L2ForwarderPortNotFoundException(
            "Port not found in port manager: " + std::to_string(port_id));
    }

    // 检查是否已添加
    if (has_port(port_id)) {
        return;
    }

    // 添加到端口列表
    if (forwarding_port_count_ >= common::MAX_PORTS) {
        throw L2ForwarderConfigInvalidException("Too many forwarding ports");
    }

    forwarding_ports_[forwarding_port_count_] = port_id;
    ++forwarding_port_count_;

    // 创建统计信息
    if (port_stats_[port_id] == nullptr) {
        port_stats_[port_id] = new PortStats();
    }

    // 创建 TX 缓冲区
    if (tx_buffers_[port_id] == nullptr) {
        core::TxBufferConfig tx_config;
        tx_config.buffer_size = 32;
        tx_buffers_[port_id] = new core::TxBuffer(port_id, 0, tx_config);
    }
}


void L2Forwarder::remove_port(common::port_id port_id) {
    // 从端口列表中移除
    bool found = false;
    for (uint16_t i = 0; i < forwarding_port_count_; ++i) {
        if (forwarding_ports_[i] == port_id) {
            found = true;
            // 将后面的端口前移
            for (uint16_t j = i; j < forwarding_port_count_ - 1; ++j) {
                forwarding_ports_[j] = forwarding_ports_[j + 1];
            }
            --forwarding_port_count_;
            forwarding_ports_[forwarding_port_count_] = common::INVALID_PORT_ID;
            break;
        }
    }

    if (found) {
        // 清理该端口的 MAC 表条目
        for (uint32_t i = 0; i < MAC_TABLE_SIZE; ++i) {
            if (mac_table_[i].valid && mac_table_[i].port_id == port_id) {
                mac_table_[i].valid = false;
            }
        }
    }
}


bool L2Forwarder::has_port(common::port_id port_id) const {
    for (uint16_t i = 0; i < forwarding_port_count_; ++i) {
        if (forwarding_ports_[i] == port_id) {
            return true;
        }
    }
    return false;
}


uint16_t L2Forwarder::get_port_count() const {
    return forwarding_port_count_;
}


uint16_t L2Forwarder::get_port_list(common::port_id* port_ids,
                                     uint16_t max_ports) const {
    if (port_ids == nullptr || max_ports == 0) {
        return 0;
    }

    uint16_t count = (forwarding_port_count_ < max_ports) ?
        forwarding_port_count_ : max_ports;

    for (uint16_t i = 0; i < count; ++i) {
        port_ids[i] = forwarding_ports_[i];
    }

    return count;
}


// ============================================================================
// 统计信息
// ============================================================================

const PortStats& L2Forwarder::get_port_stats(common::port_id port_id) const {
    static PortStats empty_stats;

    if (port_id >= common::MAX_PORTS || port_stats_[port_id] == nullptr) {
        return empty_stats;
    }

    return *(port_stats_[port_id]);
}


void L2Forwarder::reset_port_stats(common::port_id port_id) {
    if (port_id < common::MAX_PORTS && port_stats_[port_id] != nullptr) {
        port_stats_[port_id]->reset();
    }
}


void L2Forwarder::reset_all_stats() {
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_stats_[i] != nullptr) {
            port_stats_[i]->reset();
        }
    }

    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        if (tx_buffers_[i] != nullptr) {
            tx_buffers_[i]->reset_stats();
        }
    }
}


// ============================================================================
// 配置查询
// ============================================================================

uint16_t L2Forwarder::get_rx_burst_size() const {
    return config_.rx_burst_size;
}


void L2Forwarder::set_rx_burst_size(uint16_t size) {
    if (size == 0 || size > MAX_RX_BURST_SIZE) {
        throw L2ForwarderConfigInvalidException(
            "Invalid RX burst size: " + std::to_string(size));
    }

    config_.rx_burst_size = size;

    // 重新分配 RX 缓冲区
    delete[] rx_buffer_;
    rx_buffer_size_ = size;
    rx_buffer_ = new struct rte_mbuf*[rx_buffer_size_];
    for (uint16_t i = 0; i < rx_buffer_size_; ++i) {
        rx_buffer_[i] = nullptr;
    }
}


uint32_t L2Forwarder::get_mac_aging_time() const {
    return config_.mac_aging_time;
}


void L2Forwarder::set_mac_aging_time(uint32_t seconds) {
    config_.mac_aging_time = seconds;
}


bool L2Forwarder::is_mac_learning_enabled() const {
    return config_.mac_learning_enabled;
}


void L2Forwarder::set_mac_learning_enabled(bool enabled) {
    config_.mac_learning_enabled = enabled;
}


bool L2Forwarder::is_mac_aging_enabled() const {
    return config_.mac_aging_enabled;
}


void L2Forwarder::set_mac_aging_enabled(bool enabled) {
    config_.mac_aging_enabled = enabled;
}


// ============================================================================
// 静态工具函数
// ============================================================================

bool L2Forwarder::is_broadcast_mac(const dpdk::MacAddr& mac_addr) {
    // 广播地址：FF:FF:FF:FF:FF:FF
    for (std::size_t i = 0; i < 6; ++i) {
        if (mac_addr[i] != 0xFF) {
            return false;
        }
    }
    return true;
}


bool L2Forwarder::is_multicast_mac(const dpdk::MacAddr& mac_addr) {
    // 多播地址：第一字节最低位为 1
    return (mac_addr[0] & MULTICAST_MAC_MASK) != 0;
}


bool L2Forwarder::validate_config(const L2ForwarderConfig& config) {
    // 检查 RX burst 大小
    if (config.rx_burst_size == 0 || config.rx_burst_size > MAX_RX_BURST_SIZE) {
        return false;
    }

    // 检查 MAC 老化时间
    if (config.mac_aging_time == 0 || config.mac_aging_time > 86400) {
        return false;
    }

    return true;
}


// ============================================================================
// 内部辅助方法
// ============================================================================

uint32_t L2Forwarder::get_mac_table_index(const dpdk::MacAddr& mac_addr) const {
    // 使用简单的哈希函数
    uint32_t hash = 0;
    for (std::size_t i = 0; i < 6; ++i) {
        hash = (hash << 4) + mac_addr[i];
        hash ^= (hash >> 24);
    }
    return hash % MAC_TABLE_SIZE;
}


bool L2Forwarder::is_mac_entry_expired(const MacTableEntry& entry) const {
    if (!entry.valid) {
        return true;
    }

    uint32_t current_time = get_current_seconds();
    if (current_time < entry.last_seen) {
        // 时间回滚，认为已过期
        return true;
    }

    uint32_t elapsed = current_time - entry.last_seen;
    return elapsed >= config_.mac_aging_time;
}


uint32_t L2Forwarder::get_current_seconds() const {
    return static_cast<uint32_t>(std::time(nullptr));
}


bool L2Forwarder::is_valid_port_id(common::port_id port_id) const {
    return port_id < common::MAX_PORTS && has_port(port_id);
}


uint16_t L2Forwarder::flush_tx_buffer(common::port_id port_id) noexcept {
    if (tx_buffers_[port_id] == nullptr) {
        return 0;
    }

    uint16_t nb_tx = tx_buffers_[port_id]->flush();

    // 更新统计信息
    if (port_stats_[port_id] != nullptr) {
        port_stats_[port_id]->add_tx_packets(nb_tx);
    }

    return nb_tx;
}


void L2Forwarder::flush_all_tx_buffers() noexcept {
    for (uint16_t i = 0; i < forwarding_port_count_; ++i) {
        common::port_id port_id = forwarding_ports_[i];
        flush_tx_buffer(port_id);
    }
}


dpdk::MacAddr L2Forwarder::extract_src_mac(struct rte_mbuf* pkt) const noexcept {
    if (pkt == nullptr) {
        return dpdk::MacAddr();
    }

    struct rte_ether_hdr* eth_hdr = rte_pktmbuf_mtod(pkt, struct rte_ether_hdr*);
    if (eth_hdr == nullptr) {
        return dpdk::MacAddr();
    }

    return dpdk::MacAddr(eth_hdr->src_addr);
}


dpdk::MacAddr L2Forwarder::extract_dst_mac(struct rte_mbuf* pkt) const noexcept {
    if (pkt == nullptr) {
        return dpdk::MacAddr();
    }

    struct rte_ether_hdr* eth_hdr = rte_pktmbuf_mtod(pkt, struct rte_ether_hdr*);
    if (eth_hdr == nullptr) {
        return dpdk::MacAddr();
    }

    return dpdk::MacAddr(eth_hdr->dst_addr);
}


} // namespace forwarding
} // namespace l2fwd
