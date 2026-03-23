#ifndef L2FWD_FORWARDING_PORT_STATS_HPP
#define L2FWD_FORWARDING_PORT_STATS_HPP


#include <atomic>
#include <cstdint>

#include "common/types.hpp"


namespace l2fwd {
namespace forwarding {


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


} // namespace forwarding
} // namespace l2fwd


#endif // L2FWD_FORWARDING_PORT_STATS_HPP
