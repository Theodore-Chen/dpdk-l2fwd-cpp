/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#ifndef L2FWD_FORWARDING_L2FWD_MAIN_LOOP_HPP
#define L2FWD_FORWARDING_L2FWD_MAIN_LOOP_HPP


#include <cstdint>
#include <functional>
#include <atomic>

#include "common/types.hpp"
#include "common/constants.hpp"
#include "core/lcore_queue_conf.hpp"
#include "core/tx_buffer.hpp"

// DPDK 头文件
extern "C" {
#include <rte_ethdev.h>
#include <rte_mbuf.h>
#include <rte_lcore.h>
#include <rte_cycles.h>
}


namespace l2fwd {
namespace forwarding {


// ============================================================================
// 常量定义
// ============================================================================

namespace {
    /// @brief 默认 TX 缓冲区刷新间隔（微秒）
    constexpr uint32_t DEFAULT_TX_DRAIN_US = 100;

    /// @brief 最小 TX 缓冲区刷新间隔（微秒）
    constexpr uint32_t MIN_TX_DRAIN_US = 1;

    /// @brief 最大 TX 缓冲区刷新间隔（微秒）
    constexpr uint32_t MAX_TX_DRAIN_US = 1000000;

    /// @brief 默认 RX burst 大小
    constexpr uint16_t MAX_PKT_BURST = 32;
}


// ============================================================================
// 端口统计结构
// ============================================================================

/// @brief 端口统计信息
///
/// 线程安全的统计计数器，使用 std::atomic 保证原子操作。
/// 直接访问 atomic 成员进行操作，无需额外的包装方法。
struct PortStats {
    std::atomic<uint64_t> rx_packets{0};   ///< 接收包数
    std::atomic<uint64_t> rx_bytes{0};     ///< 接收字节数
    std::atomic<uint64_t> tx_packets{0};   ///< 发送包数
    std::atomic<uint64_t> tx_bytes{0};     ///< 发送字节数

    /// @brief 非原子快照，用于计算差值
    struct Snapshot {
        uint64_t rx_packets{0};
        uint64_t rx_bytes{0};
        uint64_t tx_packets{0};
        uint64_t tx_bytes{0};

        /// @brief 计算差值
        Snapshot operator-(const Snapshot& other) const noexcept {
            Snapshot result;
            result.rx_packets = (rx_packets >= other.rx_packets) ? (rx_packets - other.rx_packets) : 0;
            result.rx_bytes = (rx_bytes >= other.rx_bytes) ? (rx_bytes - other.rx_bytes) : 0;
            result.tx_packets = (tx_packets >= other.tx_packets) ? (tx_packets - other.tx_packets) : 0;
            result.tx_bytes = (tx_bytes >= other.tx_bytes) ? (tx_bytes - other.tx_bytes) : 0;
            return result;
        }

        /// @brief 总包数
        uint64_t total_packets() const noexcept { return rx_packets + tx_packets; }

        /// @brief 总字节数
        uint64_t total_bytes() const noexcept { return rx_bytes + tx_bytes; }
    };

    /// @brief 创建统计快照
    Snapshot get_snapshot() const noexcept {
        Snapshot snap;
        snap.rx_packets = rx_packets.load(std::memory_order_relaxed);
        snap.rx_bytes = rx_bytes.load(std::memory_order_relaxed);
        snap.tx_packets = tx_packets.load(std::memory_order_relaxed);
        snap.tx_bytes = tx_bytes.load(std::memory_order_relaxed);
        return snap;
    }

    /// @brief 重置所有统计计数器
    void reset() noexcept {
        rx_packets.store(0, std::memory_order_relaxed);
        rx_bytes.store(0, std::memory_order_relaxed);
        tx_packets.store(0, std::memory_order_relaxed);
        tx_bytes.store(0, std::memory_order_relaxed);
    }
};


// ============================================================================
// 端口对映射器接口
// ============================================================================

/// @brief 端口对映射器接口
///
/// 用于获取指定端口的目标转发端口。
/// 参考 PortPairMapper 或后续 T027 任务的完整实现。
class IPortPairMapper {
public:
    virtual ~IPortPairMapper() = default;

    /// @brief 获取目标端口
    /// @param src_port 源端口 ID
    /// @return 目标端口 ID
    virtual common::port_id get_dst_port(common::port_id src_port) const noexcept = 0;
};


// ============================================================================
// 统计打印回调类型
// ============================================================================

/// @brief 统计打印回调函数类型
using StatsPrintCallback = std::function<void()>;

// ============================================================================
// 简单端口对映射器实现
// ============================================================================

/// @brief 简单的端口对映射器
///
/// 实现简单的端口对转发逻辑：port[i] -> port[i+1]，port[i+1] -> port[i]
class SimplePortPairMapper : public IPortPairMapper {
public:
    /// @brief 构造函数
    /// @param ports 端口列表
    explicit SimplePortPairMapper(const std::vector<common::port_id>& ports);

    /// @brief 获取目标端口
    /// @param src_port 源端口 ID
    /// @return 目标端口 ID，未找到返回 INVALID_PORT_ID
    common::port_id get_dst_port(common::port_id src_port) const noexcept override;

private:
    /// @brief 端口对映射数组
    std::array<common::port_id, common::MAX_PORTS> dst_ports_;

    /// @brief 配置默认映射
    /// @param ports 端口列表
    void configure_default_mapping(const std::vector<common::port_id>& ports);
};


// ============================================================================
// L2fwdMainLoop 类
// ============================================================================

/// @brief L2 转发主循环类
///
/// 功能：
/// - 封装完整的转发主循环
/// - TX buffer 定时刷新（~100us）
/// - RX burst 并转发
/// - 主 lcore 负责统计打印
/// - 数据面路径 noexcept
///
/// 使用示例：
/// @code
/// // 创建主循环
/// l2fwd::forwarding::L2fwdMainLoop main_loop(mapper, qconf);
///
/// // 设置 TX 缓冲区
/// main_loop.set_tx_buffer(0, &tx_buffer0);
/// main_loop.set_tx_buffer(1, &tx_buffer1);
///
/// // 设置统计打印回调
/// main_loop.set_stats_print_callback([]() {
///     print_stats();
/// });
///
/// // 运行主循环
/// main_loop.run();
/// @endcode
class L2fwdMainLoop {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 构造函数
    /// @param port_mapper 端口对映射器引用
    /// @param lcore_conf lcore 队列配置引用
    L2fwdMainLoop(IPortPairMapper& port_mapper,
                  const core::LcoreQueueConf& lcore_conf);

    /// @brief 禁止拷贝
    L2fwdMainLoop(const L2fwdMainLoop&) = delete;

    /// @brief 禁止拷贝赋值
    L2fwdMainLoop& operator=(const L2fwdMainLoop&) = delete;

    /// @brief 禁止移动
    L2fwdMainLoop(L2fwdMainLoop&&) = delete;

    /// @brief 禁止移动赋值
    L2fwdMainLoop& operator=(L2fwdMainLoop&&) = delete;

    /// @brief 析构函数
    ~L2fwdMainLoop() = default;


    // ========================================================================
    // 配置方法
    // ========================================================================

    /// @brief 设置 TX 缓冲区
    /// @param port_id 端口 ID
    /// @param tx_buffer TX 缓冲区指针
    void set_tx_buffer(common::port_id port_id, core::TxBuffer* tx_buffer);

    /// @brief 设置 TX 刷新间隔
    /// @param interval_us 刷新间隔（微秒）
    void set_tx_drain_interval_us(uint32_t interval_us);

    /// @brief 设置统计打印回调
    /// @param callback 回调函数
    void set_stats_print_callback(StatsPrintCallback callback);

    /// @brief 设置是否启用 MAC 地址更新
    /// @param enable true 启用，false 禁用
    void set_mac_updating_enabled(bool enable);

    /// @brief 设置退出标志
    /// @param quit true 退出，false 继续
    static void set_force_quit(bool quit);

    /// @brief 检查是否应该退出
    /// @return true 应该退出，false 继续
    static bool should_quit();


    // ========================================================================
    // 主循环
    // ========================================================================

    /// @brief 运行主循环
    /// @note 阻塞调用，直到 set_force_quit(true) 被调用
    void run() noexcept;


    // ========================================================================
    // 静态工具函数
    // ========================================================================

    /// @brief 验证刷新间隔
    /// @param interval_us 刷新间隔（微秒）
    /// @return true 有效，false 无效
    static bool is_valid_drain_interval(uint32_t interval_us);


private:
    // ========================================================================
    // 内部辅助方法
    // ========================================================================

    /// @brief 刷新 TX 缓冲区
    void flush_tx_buffers() noexcept;

    /// @brief 处理 RX 端口
    void process_rx_ports() noexcept;

    /// @brief 简单转发单个数据包
    /// @param mbuf 数据包 mbuf
    /// @param rx_port 接收端口 ID
    void simple_forward(struct rte_mbuf* mbuf, common::port_id rx_port) noexcept;

    /// @brief 更新 MAC 地址（可选）
    /// @param mbuf 数据包 mbuf
    /// @param dst_port 目标端口 ID
    void update_mac_addr(struct rte_mbuf* mbuf, common::port_id dst_port) noexcept;

    /// @brief 打印统计信息（仅主 lcore）
    void print_stats_if_needed();

    /// @brief 检查是否为主 lcore
    /// @return true 是主 lcore，false 不是
    bool is_main_lcore() const noexcept;

    /// @brief 获取当前 lcore ID
    /// @return 当前 lcore ID
    common::lcore_id get_current_lcore() const noexcept;


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief 端口对映射器引用
    IPortPairMapper& port_mapper_;

    /// @brief lcore 队列配置引用
    const core::LcoreQueueConf& lcore_conf_;

    /// @brief TX 缓冲区数组（按端口索引）
    std::array<core::TxBuffer*, common::MAX_PORTS> tx_buffers_;

    /// @brief TX 刷新间隔（TSC 周期）
    uint64_t drain_tsc_;

    /// @brief 统计打印回调
    StatsPrintCallback stats_callback_;

    /// @brief 是否启用 MAC 地址更新
    bool mac_updating_enabled_;

    /// @brief RX mbuf 缓冲区
    struct rte_mbuf** rx_pkts_;

    /// @brief 退出标志（原子变量）
    static std::atomic<bool> force_quit_;
};


} // namespace forwarding
} // namespace l2fwd


#endif // L2FWD_FORWARDING_L2FWD_MAIN_LOOP_HPP
