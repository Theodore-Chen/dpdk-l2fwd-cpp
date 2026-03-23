/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#ifndef L2FWD_STATS_STATS_PRINTER_HPP
#define L2FWD_STATS_STATS_PRINTER_HPP


#include <cstdint>
#include <string>
#include <stdexcept>

#include "common/types.hpp"


namespace l2fwd {
namespace stats {


// ============================================================================
// 端口统计信息结构体
// ============================================================================

/// @brief 端口统计信息
/// 用于记录单个端口的数据包和字节统计
struct PortStats {
    /// 端口标识符
    common::port_id port_id;

    /// 接收数据包数量
    common::packet_count rx_packets;

    /// 发送数据包数量
    common::packet_count tx_packets;

    /// 接收字节数
    common::byte_count rx_bytes;

    /// 发送字节数
    common::byte_count tx_bytes;

    /// 丢弃数据包数量
    common::packet_count dropped_packets;

    /// 错误数据包数量
    common::packet_count missed_packets;

    /// 默认构造函数：初始化所有计数器为零
    PortStats() noexcept
        : port_id(0)
        , rx_packets(0)
        , tx_packets(0)
        , rx_bytes(0)
        , tx_bytes(0)
        , dropped_packets(0)
        , missed_packets(0) {}

    /// 带参数的构造函数
    PortStats(
        common::port_id pid,
        common::packet_count rx_pkts = 0,
        common::packet_count tx_pkts = 0,
        common::byte_count rx_b = 0,
        common::byte_count tx_b = 0,
        common::packet_count dropped = 0,
        common::packet_count missed = 0
    ) noexcept
        : port_id(pid)
        , rx_packets(rx_pkts)
        , tx_packets(tx_pkts)
        , rx_bytes(rx_b)
        , tx_bytes(tx_b)
        , dropped_packets(dropped)
        , missed_packets(missed) {}
};


// ============================================================================
// 统计打印异常类型
// ============================================================================

/// @brief 统计打印模块基础异常类
class StatsPrinterException : public std::runtime_error {
public:
    explicit StatsPrinterException(const std::string& message)
        : std::runtime_error(message) {}
};


/// @brief 无效配置异常
class InvalidConfigException : public StatsPrinterException {
public:
    explicit InvalidConfigException(const std::string& message)
        : StatsPrinterException(message) {}
};


// ============================================================================
// 统计打印器类
// ============================================================================

/// @brief 统计信息打印器
/// 负责周期性打印端口统计信息
class StatsPrinter {
public:
    /// @brief 默认打印周期（秒）
    static constexpr uint32_t DEFAULT_PERIOD = 10;

    /// @brief 最小打印周期（秒）
    static constexpr uint32_t MIN_PERIOD = 1;

    /// @brief 最大打印周期（秒）
    static constexpr uint32_t MAX_PERIOD = 3600;

    /// @brief 默认格式化缓冲区大小
    static constexpr size_t BUFFER_SIZE = 1024;

    /// @brief 默认启用状态
    static constexpr bool DEFAULT_ENABLED = true;


    // ------------------------------------------------------------------------
    // 构造与析构
    // ------------------------------------------------------------------------

    /// @brief 构造统计打印器
    /// @param enabled 是否启用统计打印
    /// @param period 打印周期（秒）
    /// @throw InvalidConfigException 如果周期超出有效范围
    StatsPrinter(bool enabled = DEFAULT_ENABLED, uint32_t period = DEFAULT_PERIOD);


    /// @brief 析构统计打印器
    ~StatsPrinter();


    // 禁止拷贝和移动
    StatsPrinter(const StatsPrinter&) = delete;
    StatsPrinter& operator=(const StatsPrinter&) = delete;
    StatsPrinter(StatsPrinter&&) = delete;
    StatsPrinter& operator=(StatsPrinter&&) = delete;


    // ------------------------------------------------------------------------
    // 配置接口
    // ------------------------------------------------------------------------

    /// @brief 设置打印周期
    /// @param seconds 打印周期（秒）
    /// @throw InvalidConfigException 如果周期超出有效范围
    void set_period(uint32_t seconds);


    /// @brief 获取当前打印周期
    /// @return 打印周期（秒）
    uint32_t get_period() const noexcept {
        return period_;
    }


    /// @brief 启用统计打印
    void enable() noexcept {
        enabled_ = true;
    }


    /// @brief 禁用统计打印
    void disable() noexcept {
        enabled_ = false;
    }


    /// @brief 设置启用状态
    /// @param enabled 是否启用
    void set_enabled(bool enabled) noexcept {
        enabled_ = enabled;
    }


    /// @brief 检查是否启用
    /// @return 启用状态
    bool is_enabled() const noexcept {
        return enabled_;
    }


    // ------------------------------------------------------------------------
    // 统计打印接口
    // ------------------------------------------------------------------------

    /// @brief 打印单个端口统计
    /// @param stats 端口统计信息
    void print_stats(const PortStats& stats);


    /// @brief 打印多个端口统计
    /// @param stats_array 端口统计数组
    /// @param count 端口数量
    void print_stats(const PortStats* stats_array, size_t count);


    /// @brief 格式化统计信息为字符串
    /// @param stats 端口统计信息
    /// @return 格式化后的字符串
    std::string format_stats(const PortStats& stats) const;


    /// @brief 格式化统计信息到缓冲区
    /// @param buffer 输出缓冲区
    /// @param buffer_size 缓冲区大小
    /// @param stats 端口统计信息
    /// @return 实际写入的字符数
    size_t format_stats(
        char* buffer,
        size_t buffer_size,
        const PortStats& stats
    ) const;


    /// @brief 格式化表头
    /// @return 表头字符串
    std::string format_header() const;


    /// @brief 格式化分隔线
    /// @return 分隔线字符串
    std::string format_separator() const;


    // ------------------------------------------------------------------------
    // 时间控制接口
    // ------------------------------------------------------------------------

    /// @brief 检查是否应该打印统计（基于时间间隔）
    /// @return 如果应该打印返回 true
    bool should_print();


    /// @brief 重置打印计时器
    void reset_timer() noexcept;

private:
    /// 打印周期（秒）
    uint32_t period_;

    /// 启用状态
    bool enabled_;

    /// 上次打印时间戳
    uint64_t last_print_time_;

    /// 首次打印标志
    bool first_print_;


    // ------------------------------------------------------------------------
    // 内部辅助方法
    // ------------------------------------------------------------------------

    /// @brief 获取当前时间戳（秒）
    /// @return 当前时间戳
    uint64_t get_current_time() const noexcept;


    /// @brief 验证周期参数
    /// @param period 要验证的周期
    /// @throw InvalidConfigException 如果周期无效
    void validate_period(uint32_t period) const;
};


} // namespace stats
} // namespace l2fwd


#endif // L2FWD_STATS_STATS_PRINTER_HPP
