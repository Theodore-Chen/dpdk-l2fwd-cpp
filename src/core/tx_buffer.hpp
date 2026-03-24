#ifndef L2FWD_CORE_TX_BUFFER_HPP
#define L2FWD_CORE_TX_BUFFER_HPP


#include <cstdint>

#include "common/types.hpp"
#include "common/constants.hpp"
#include "common/result.hpp"

// DPDK 头文件
extern "C" {
#include <rte_ethdev.h>
#include <rte_mbuf.h>
#include <rte_cycles.h>
}


namespace l2fwd {
namespace core {


// ============================================================================
// 常量定义
// ============================================================================

namespace {
    /// @brief 默认 TX 缓冲区大小
    constexpr uint16_t DEFAULT_TX_BUFFER_SIZE = 32;

    /// @brief 最大 TX 缓冲区大小
    constexpr uint16_t MAX_TX_BUFFER_SIZE = 512;

    /// @brief 默认定时刷新间隔（TSC 周期）
    /// 约 1 微秒（假设 CPU 频率为 3GHz）
    constexpr uint64_t DEFAULT_FLUSH_INTERVAL_CYCLES = 3000;

    /// @brief 最小定时刷新间隔（TSC 周期）
    constexpr uint64_t MIN_FLUSH_INTERVAL_CYCLES = 100;

    /// @brief 最大定时刷新间隔（TSC 周期）
    /// 约 100 毫秒
    constexpr uint64_t MAX_FLUSH_INTERVAL_CYCLES = 300000000;
} // namespace


// ============================================================================
// 错误类型定义
// ============================================================================

/// @brief TX 缓冲区错误类型
enum class TxBufferError {
    /// @brief 配置无效
    invalid_config,
    /// @brief 端口 ID 无效
    invalid_port_id,
    /// @brief 队列 ID 无效
    invalid_queue_id,
    /// @brief 刷新间隔参数无效
    invalid_flush_interval
};


// ============================================================================
// TX 缓冲区配置结构
// ============================================================================

/// @brief TX 缓冲区配置参数
struct TxBufferConfig {
    /// @brief 缓冲区大小
    uint16_t buffer_size;

    /// @brief 定时刷新间隔（TSC 周期）
    uint64_t flush_interval_cycles;

    /// @brief 默认构造函数
    TxBufferConfig()
        : buffer_size(DEFAULT_TX_BUFFER_SIZE),
          flush_interval_cycles(DEFAULT_FLUSH_INTERVAL_CYCLES) {}
};


// ============================================================================
// TX 缓冲区状态结构
// ============================================================================

/// @brief TX 缓冲区状态信息
struct TxBufferStatus {
    /// @brief 端口 ID
    common::port_id port_id;

    /// @brief 队列 ID
    common::queue_id queue_id;

    /// @brief 缓冲区大小
    uint16_t buffer_size;

    /// @brief 当前缓冲区中的数据包数量
    uint16_t current_count;

    /// @brief 缓冲区是否为空
    bool is_empty;

    /// @brief 缓冲区是否已满
    bool is_full;

    /// @brief 上次刷新的时间戳（TSC）
    common::cycle_count last_flush_timestamp;

    /// @brief 总发送数据包数量
    common::packet_count total_tx_packets;

    /// @brief 总刷新次数
    common::packet_count total_flush_count;

    /// @brief 默认构造函数
    TxBufferStatus()
        : port_id(common::INVALID_PORT_ID),
          queue_id(common::INVALID_QUEUE_ID),
          buffer_size(0),
          current_count(0),
          is_empty(true),
          is_full(false),
          last_flush_timestamp(0),
          total_tx_packets(0),
          total_flush_count(0) {}
};


// ============================================================================
// TxBuffer 类
// ============================================================================

/// @brief TX 缓冲区类
///
/// 功能：
/// - 管理发送缓冲区，累积数据包
/// - 缓冲区满时自动刷新
/// - 定时刷新机制（基于 TSC）
/// - 批量发送优化
/// - 数据面 noexcept 保证
///
/// 使用示例：
/// @code
/// // 创建 TX 缓冲区
/// auto result = l2fwd::core::TxBuffer::create(0, 0, config);
/// if (result.is_err()) { /* 处理错误 */ }
/// auto& tx_buffer = result.unwrap();
///
/// // 发送数据包
/// struct rte_mbuf* pkts[16];
/// uint16_t nb_tx = tx_buffer.send(pkts, 16);
///
/// // 手动刷新
/// tx_buffer.flush();
///
/// // 检查是否需要定时刷新
/// if (tx_buffer.needs_flush()) {
///     tx_buffer.flush();
/// }
/// @endcode
class TxBuffer {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 工厂方法：创建 TX 缓冲区实例
    /// @param port_id 端口 ID
    /// @param queue_id 队列 ID
    /// @param config 缓冲区配置
    /// @param output 输出参数，成功时写入创建的缓冲区
    /// @return 成功返回 ok()，失败返回错误
    static common::result<void, TxBufferError> create(
        common::port_id port_id,
        common::queue_id queue_id,
        const TxBufferConfig& config,
        TxBuffer& output);

    /// @brief 禁止拷贝
    TxBuffer(const TxBuffer&) = delete;

    /// @brief 禁止拷贝赋值
    TxBuffer& operator=(const TxBuffer&) = delete;

    /// @brief 禁止移动
    TxBuffer(TxBuffer&&) = delete;

    /// @brief 禁止移动赋值
    TxBuffer& operator=(TxBuffer&&) = delete;

    /// @brief 析构函数
    ~TxBuffer();


    // ========================================================================
    // 数据面操作（noexcept 保证）
    // ========================================================================

    /// @brief 发送数据包（自动处理缓冲和刷新）
    /// @param pkts 要发送的 mbuf 数组
    /// @param nb_pkts 要发送的包数量
    /// @return 实际发送（加入缓冲区）的包数量
    /// @note 满足数据面 noexcept 要求
    uint16_t send(struct rte_mbuf** pkts, uint16_t nb_pkts) noexcept;

    /// @brief 发送单个数据包
    /// @param pkt 要发送的 mbuf
    /// @return true 成功加入缓冲区，false 失败
    /// @note 满足数据面 noexcept 要求
    bool send(struct rte_mbuf* pkt) noexcept;

    /// @brief 刷新缓冲区到网卡
    /// @return 实际发送的包数量
    /// @note 满足数据面 noexcept 要求
    uint16_t flush() noexcept;

    /// @brief 检查是否需要定时刷新
    /// @return true 需要刷新，false 不需要
    /// @note 满足数据面 noexcept 要求
    bool needs_flush() const noexcept;

    /// @brief 获取当前缓冲区中的数据包数量
    /// @return 当前缓冲的包数量
    /// @note 满足数据面 noexcept 要求
    uint16_t get_count() const noexcept;


    // ========================================================================
    // 控制面操作
    // ========================================================================

    /// @brief 获取端口 ID
    /// @return 端口 ID
    common::port_id get_port_id() const;

    /// @brief 获取队列 ID
    /// @return 队列 ID
    common::queue_id get_queue_id() const;

    /// @brief 获取缓冲区大小
    /// @return 缓冲区大小
    uint16_t get_buffer_size() const;

    /// @brief 获取定时刷新间隔
    /// @return 刷新间隔（TSC 周期）
    uint64_t get_flush_interval() const;

    /// @brief 设置定时刷新间隔
    /// @param interval_cycles 刷新间隔（TSC 周期）
    /// @return 成功返回 ok()，失败返回错误
    common::result<void, TxBufferError> set_flush_interval(uint64_t interval_cycles);

    /// @brief 获取状态信息
    /// @return 缓冲区状态信息
    TxBufferStatus get_status() const;

    /// @brief 重置统计信息
    void reset_stats();

    /// @brief 清空缓冲区
    /// @note 不会释放已缓冲的 mbuf，需要手动刷新后释放
    void clear();


    // ========================================================================
    // 静态工具函数
    // ========================================================================

    /// @brief 验证缓冲区配置
    /// @param config 缓冲区配置
    /// @return true 有效，false 无效
    static bool validate_config(const TxBufferConfig& config);


private:
    // ========================================================================
    // 构造函数（私有，使用工厂方法）
    // ========================================================================

    /// @brief 私有构造函数
    TxBuffer(common::port_id port_id,
             common::queue_id queue_id);


    // ========================================================================
    // 内部辅助方法
    // ========================================================================

    /// @brief 检查端口 ID 是否有效
    /// @param port_id 端口 ID
    /// @return true 有效，false 无效
    bool is_valid_port_id(common::port_id port_id) const;

    /// @brief 检查队列 ID 是否有效
    /// @param queue_id 队列 ID
    /// @return true 有效，false 无效
    bool is_valid_queue_id(common::queue_id queue_id) const;

    /// @brief 读取当前 TSC
    /// @return 当前 TSC 值
    common::cycle_count read_tsc() const;


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief 端口 ID
    common::port_id port_id_;

    /// @brief 队列 ID
    common::queue_id queue_id_;

    /// @brief 缓冲区大小
    uint16_t buffer_size_;

    /// @brief 定时刷新间隔（TSC 周期）
    uint64_t flush_interval_cycles_;

    /// @brief 缓冲区数组
    struct rte_mbuf** buffer_;

    /// @brief 当前缓冲区中的数据包数量
    uint16_t count_;

    /// @brief 上次刷新的时间戳（TSC）
    common::cycle_count last_flush_timestamp_;

    /// @brief 总发送数据包数量
    common::packet_count total_tx_packets_;

    /// @brief 总刷新次数
    common::packet_count total_flush_count_;
};


} // namespace core
} // namespace l2fwd


#endif // L2FWD_CORE_TX_BUFFER_HPP
