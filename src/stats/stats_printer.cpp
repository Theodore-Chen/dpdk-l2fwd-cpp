/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include "stats/stats_printer.hpp"

#include <cstdio>
#include <ctime>
#include <cstring>
#include <inttypes.h>


namespace l2fwd {
namespace stats {


// ============================================================================
// 构造与析构
// ============================================================================

StatsPrinter::StatsPrinter(bool enabled, uint32_t period)
    : period_(DEFAULT_PERIOD)
    , enabled_(enabled)
    , last_print_time_(0)
    , first_print_(true) {
    validate_period(period);
    period_ = period;
}


StatsPrinter::~StatsPrinter() {
    // 析构函数：无需特殊处理
}


// ============================================================================
// 配置接口实现
// ============================================================================

void StatsPrinter::set_period(uint32_t seconds) {
    validate_period(seconds);
    period_ = seconds;
}


// ============================================================================
// 统计打印接口实现
// ============================================================================

void StatsPrinter::print_stats(const PortStats& stats) {
    if (!enabled_) {
        return;
    }

    // 打印表头（首次或需要时）
    if (first_print_) {
        std::printf("%s\n", format_header().c_str());
        std::printf("%s\n", format_separator().c_str());
        first_print_ = false;
    }

    // 打印统计信息
    std::printf("%s\n", format_stats(stats).c_str());
}


void StatsPrinter::print_stats(const PortStats* stats_array, size_t count) {
    if (!enabled_ || stats_array == nullptr || count == 0) {
        return;
    }

    // 打印表头
    std::printf("%s\n", format_header().c_str());
    std::printf("%s\n", format_separator().c_str());

    // 打印每个端口的统计信息
    for (size_t i = 0; i < count; ++i) {
        std::printf("%s\n", format_stats(stats_array[i]).c_str());
    }

    std::printf("\n");
}


std::string StatsPrinter::format_stats(const PortStats& stats) const {
    char buffer[BUFFER_SIZE];
    format_stats(buffer, BUFFER_SIZE, stats);
    return std::string(buffer);
}


size_t StatsPrinter::format_stats(
    char* buffer,
    size_t buffer_size,
    const PortStats& stats
) const {
    if (buffer == nullptr || buffer_size == 0) {
        return 0;
    }

    // 格式化统计信息
    // 格式：端口 | RX包数 | TX包数 | RX字节数 | TX字节数 | 丢弃 | 错误
    int written = std::snprintf(
        buffer,
        buffer_size,
        "%-6u | %-12" PRIu64 " | %-12" PRIu64 " | %-14" PRIu64 " | %-14" PRIu64 " | %-8" PRIu64 " | %-8" PRIu64,
        static_cast<uint32_t>(stats.port_id),
        static_cast<uint64_t>(stats.rx_packets),
        static_cast<uint64_t>(stats.tx_packets),
        static_cast<uint64_t>(stats.rx_bytes),
        static_cast<uint64_t>(stats.tx_bytes),
        static_cast<uint64_t>(stats.dropped_packets),
        static_cast<uint64_t>(stats.missed_packets)
    );

    return (written > 0) ? static_cast<size_t>(written) : 0;
}


std::string StatsPrinter::format_header() const {
    return "Port   | RX-Packets   | TX-Packets   | RX-Bytes       | TX-Bytes       | Dropped  | Missed  ";
}


std::string StatsPrinter::format_separator() const {
    return "-------|--------------|--------------|----------------|----------------|----------|---------";
}


// ============================================================================
// 时间控制接口实现
// ============================================================================

bool StatsPrinter::should_print() {
    if (!enabled_) {
        return false;
    }

    uint64_t current_time = get_current_time();

    // 首次调用或时间间隔到达时打印
    if (first_print_ || (current_time - last_print_time_) >= period_) {
        last_print_time_ = current_time;
        first_print_ = false;
        return true;
    }

    return false;
}


void StatsPrinter::reset_timer() noexcept {
    last_print_time_ = get_current_time();
    first_print_ = true;
}


// ============================================================================
// 内部辅助方法实现
// ============================================================================

uint64_t StatsPrinter::get_current_time() const noexcept {
    // 使用标准 C 时间函数获取当前时间（秒）
    std::time_t current_time = std::time(nullptr);
    return static_cast<uint64_t>(current_time);
}


void StatsPrinter::validate_period(uint32_t period) const {
    if (period < MIN_PERIOD || period > MAX_PERIOD) {
        throw InvalidConfigException(
            "打印周期必须在 " +
            std::to_string(MIN_PERIOD) +
            " 到 " +
            std::to_string(MAX_PERIOD) +
            " 秒之间"
        );
    }
}


} // namespace stats
} // namespace l2fwd
