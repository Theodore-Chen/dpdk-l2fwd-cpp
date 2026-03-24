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

    /// @brief 默认统计打印间隔（微秒）
    constexpr uint64_t DEFAULT_STATS_PERIOD_US = 10000000;  // 10秒
}


// ============================================================================
// 端口统计结构
// ============================================================================

/// @brief 端口统计信息
///
/// 存储单个端口的所有统计信息，包括：
/// - RX/TX 包数和字节数
/// - 丢弃和错误计数
///
/// 线程安全：所有成员使用 std::atomic 保证原子操作
struct PortStats {
    // ========================================================================
    // RX 统计
    // ========================================================================

    /// @brief 接收的包数量
    std::atomic<uint64_t> rx_packets;

    /// @brief 接收的字节数
    std::atomic<uint64_t> rx_bytes;

    /// @brief 接收时丢弃的包数量
    std::atomic<uint64_t> rx_missed;

    /// @brief 接收时的错误计数
    std::atomic<uint64_t> rx_errors;


    // ========================================================================
    // TX 统计
    // ========================================================================

    /// @brief 发送的包数量
    std::atomic<uint64_t> tx_packets;

    /// @brief 发送的字节数
    std::atomic<uint64_t> tx_bytes;

    /// @brief 发送时丢弃的包数量
    std::atomic<uint64_t> tx_dropped;

    /// @brief 发送时的错误计数
    std::atomic<uint64_t> tx_errors;


    // ========================================================================
    // 构造函数
    // ========================================================================

    /// @brief 默认构造函数
    /// 所有计数器初始化为 0
    PortStats()
        : rx_packets(0),
          rx_bytes(0),
          rx_missed(0),
          rx_errors(0),
          tx_packets(0),
          tx_bytes(0),
          tx_dropped(0),
          tx_errors(0) {}


    // ========================================================================
    // 统计操作（noexcept 保证）
    // ========================================================================

    /// @brief 重置所有统计计数器
    /// 线程安全，使用原子操作
    void reset() noexcept {
        rx_packets.store(0, std::memory_order_relaxed);
        rx_bytes.store(0, std::memory_order_relaxed);
        rx_missed.store(0, std::memory_order_relaxed);
        rx_errors.store(0, std::memory_order_relaxed);
        tx_packets.store(0, std::memory_order_relaxed);
        tx_bytes.store(0, std::memory_order_relaxed);
        tx_dropped.store(0, std::memory_order_relaxed);
        tx_errors.store(0, std::memory_order_relaxed);
    }


    /// @brief 增加接收包数
    /// @param count 增加的包数量
    void add_rx_packets(uint64_t count) noexcept {
        rx_packets.fetch_add(count, std::memory_order_relaxed);
    }


    /// @brief 增加接收字节数
    /// @param count 增加的字节数
    void add_rx_bytes(uint64_t count) noexcept {
        rx_bytes.fetch_add(count, std::memory_order_relaxed);
    }


    /// @brief 增加发送包数
    /// @param count 增加的包数量
    void add_tx_packets(uint64_t count) noexcept {
        tx_packets.fetch_add(count, std::memory_order_relaxed);
    }


    /// @brief 增加发送字节数
    /// @param count 增加的字节数
    void add_tx_bytes(uint64_t count) noexcept {
        tx_bytes.fetch_add(count, std::memory_order_relaxed);
    }


    /// @brief 增加接收丢弃计数
    /// @param count 增加的丢弃数量
    void add_rx_missed(uint64_t count) noexcept {
        rx_missed.fetch_add(count, std::memory_order_relaxed);
    }


    /// @brief 增加接收错误计数
    /// @param count 增加的错误数量
    void add_rx_errors(uint64_t count) noexcept {
        rx_errors.fetch_add(count, std::memory_order_relaxed);
    }


    /// @brief 增加发送丢弃计数
    /// @param count 增加的丢弃数量
    void add_tx_dropped(uint64_t count) noexcept {
        tx_dropped.fetch_add(count, std::memory_order_relaxed);
    }


    /// @brief 增加发送错误计数
    /// @param count 增加的错误数量
    void add_tx_errors(uint64_t count) noexcept {
        tx_errors.fetch_add(count, std::memory_order_relaxed);
    }


    // ========================================================================
    // 统计查询
    // ========================================================================

    /// @brief 获取接收包数
    /// @return 接收的包数量
    uint64_t get_rx_packets() const noexcept {
        return rx_packets.load(std::memory_order_relaxed);
    }


    /// @brief 获取接收字节数
    /// @return 接收的字节数
    uint64_t get_rx_bytes() const noexcept {
        return rx_bytes.load(std::memory_order_relaxed);
    }


    /// @brief 获取发送包数
    /// @return 发送的包数量
    uint64_t get_tx_packets() const noexcept {
        return tx_packets.load(std::memory_order_relaxed);
    }


    /// @brief 获取发送字节数
    /// @return 发送的字节数
    uint64_t get_tx_bytes() const noexcept {
        return tx_bytes.load(std::memory_order_relaxed);
    }


    /// @brief 获取接收丢弃计数
    /// @return 接收时丢弃的包数量
    uint64_t get_rx_missed() const noexcept {
        return rx_missed.load(std::memory_order_relaxed);
    }


    /// @brief 获取接收错误计数
    /// @return 接收时的错误数量
    uint64_t get_rx_errors() const noexcept {
        return rx_errors.load(std::memory_order_relaxed);
    }


    /// @brief 获取发送丢弃计数
    /// @return 发送时丢弃的包数量
    uint64_t get_tx_dropped() const noexcept {
        return tx_dropped.load(std::memory_order_relaxed);
    }


    /// @brief 获取发送错误计数
    /// @return 发送时的错误数量
    uint64_t get_tx_errors() const noexcept {
        return tx_errors.load(std::memory_order_relaxed);
    }


    /// @brief 获取总包数（接收 + 发送）
    /// @return 总包数量
    uint64_t get_total_packets() const noexcept {
        return get_rx_packets() + get_tx_packets();
    }


    /// @brief 获取总字节数（接收 + 发送）
    /// @return 总字节数
    uint64_t get_total_bytes() const noexcept {
        return get_rx_bytes() + get_tx_bytes();
    }


    /// @brief 获取总错误数（接收错误 + 发送错误）
    /// @return 总错误数量
    uint64_t get_total_errors() const noexcept {
        return get_rx_errors() + get_tx_errors();
    }
};


// ============================================================================
// 统计差值结构
// ============================================================================

/// @brief 端口统计差值
///
/// 用于计算两个时间点之间的统计差值
struct PortStatsDiff {
    /// @brief RX 包数差值
    uint64_t rx_packets_delta;

    /// @brief RX 字节数差值
    uint64_t rx_bytes_delta;

    /// @brief RX 丢弃差值
    uint64_t rx_missed_delta;

    /// @brief RX 错误差值
    uint64_t rx_errors_delta;

    /// @brief TX 包数差值
    uint64_t tx_packets_delta;

    /// @brief TX 字节数差值
    uint64_t tx_bytes_delta;

    /// @brief TX 丢弃差值
    uint64_t tx_dropped_delta;

    /// @brief TX 错误差值
    uint64_t tx_errors_delta;


    /// @brief 默认构造函数
    /// 所有差值初始化为 0
    PortStatsDiff()
        : rx_packets_delta(0),
          rx_bytes_delta(0),
          rx_missed_delta(0),
          rx_errors_delta(0),
          tx_packets_delta(0),
          tx_bytes_delta(0),
          tx_dropped_delta(0),
          tx_errors_delta(0) {}


    /// @brief 从两个 PortStats 计算差值
    /// @param current 当前统计
    /// @param previous 之前的统计
    /// @return 统计差值
    static PortStatsDiff calculate(const PortStats& current,
                                    const PortStats& previous) noexcept {
        PortStatsDiff diff;

        const uint64_t cur_rx_pkts = current.get_rx_packets();
        const uint64_t prev_rx_pkts = previous.get_rx_packets();
        diff.rx_packets_delta = (cur_rx_pkts >= prev_rx_pkts) ?
            (cur_rx_pkts - prev_rx_pkts) : 0;

        const uint64_t cur_rx_bytes = current.get_rx_bytes();
        const uint64_t prev_rx_bytes = previous.get_rx_bytes();
        diff.rx_bytes_delta = (cur_rx_bytes >= prev_rx_bytes) ?
            (cur_rx_bytes - prev_rx_bytes) : 0;

        const uint64_t cur_rx_missed = current.get_rx_missed();
        const uint64_t prev_rx_missed = previous.get_rx_missed();
        diff.rx_missed_delta = (cur_rx_missed >= prev_rx_missed) ?
            (cur_rx_missed - prev_rx_missed) : 0;

        const uint64_t cur_rx_errors = current.get_rx_errors();
        const uint64_t prev_rx_errors = previous.get_rx_errors();
        diff.rx_errors_delta = (cur_rx_errors >= prev_rx_errors) ?
            (cur_rx_errors - prev_rx_errors) : 0;

        const uint64_t cur_tx_pkts = current.get_tx_packets();
        const uint64_t prev_tx_pkts = previous.get_tx_packets();
        diff.tx_packets_delta = (cur_tx_pkts >= prev_tx_pkts) ?
            (cur_tx_pkts - prev_tx_pkts) : 0;

        const uint64_t cur_tx_bytes = current.get_tx_bytes();
        const uint64_t prev_tx_bytes = previous.get_tx_bytes();
        diff.tx_bytes_delta = (cur_tx_bytes >= prev_tx_bytes) ?
            (cur_tx_bytes - prev_tx_bytes) : 0;

        const uint64_t cur_tx_dropped = current.get_tx_dropped();
        const uint64_t prev_tx_dropped = previous.get_tx_dropped();
        diff.tx_dropped_delta = (cur_tx_dropped >= prev_tx_dropped) ?
            (cur_tx_dropped - prev_tx_dropped) : 0;

        const uint64_t cur_tx_errors = current.get_tx_errors();
        const uint64_t prev_tx_errors = previous.get_tx_errors();
        diff.tx_errors_delta = (cur_tx_errors >= prev_tx_errors) ?
            (cur_tx_errors - prev_tx_errors) : 0;

        return diff;
    }


    /// @brief 获取总包数差值
    /// @return 总包数差值
    uint64_t get_total_packets_delta() const noexcept {
        return rx_packets_delta + tx_packets_delta;
    }


    /// @brief 获取总字节数差值
    /// @return 总字节数差值
    uint64_t get_total_bytes_delta() const noexcept {
        return rx_bytes_delta + tx_bytes_delta;
    }


    /// @brief 获取总错误数差值
    /// @return 总错误数差值
    uint64_t get_total_errors_delta() const noexcept {
        return rx_errors_delta + tx_errors_delta;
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

    /// @brief 设置统计打印间隔
    /// @param interval_us 打印间隔（微秒），0 表示禁用
    void set_stats_period_us(uint64_t interval_us);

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

    /// @brief 统计打印间隔（TSC 周期）
    uint64_t timer_period_tsc_;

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
