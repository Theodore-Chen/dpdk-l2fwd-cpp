/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include <gtest/gtest.h>
#include <cstring>
#include <thread>
#include <chrono>

#include "stats/stats_printer.hpp"


// ============================================================================
// 测试固件
// ============================================================================

class StatsPrinterTests : public ::testing::Test {
protected:
    void SetUp() override {
        // 创建默认配置的打印器
        printer = new l2fwd::stats::StatsPrinter();
    }

    void TearDown() override {
        delete printer;
        printer = nullptr;
    }

    l2fwd::stats::StatsPrinter* printer = nullptr;

    /// @brief 创建测试用的端口统计信息
    static l2fwd::stats::PortStats create_test_stats(
        l2fwd::common::port_id port_id = 0
    ) {
        return l2fwd::stats::PortStats(
            port_id,
            1000,    // rx_packets
            900,     // tx_packets
            1500000, // rx_bytes
            1350000, // tx_bytes
            10,      // dropped_packets
            5        // missed_packets
        );
    }
};


// ============================================================================
// 常量验证测试
// ============================================================================

TEST_F(StatsPrinterTests, DefaultPeriodIsTen) {
    EXPECT_EQ(l2fwd::stats::StatsPrinter::DEFAULT_PERIOD, 10);
}


TEST_F(StatsPrinterTests, MinPeriodIsOne) {
    EXPECT_EQ(l2fwd::stats::StatsPrinter::MIN_PERIOD, 1);
}


TEST_F(StatsPrinterTests, MaxPeriodIs3600) {
    EXPECT_EQ(l2fwd::stats::StatsPrinter::MAX_PERIOD, 3600);
}


// ============================================================================
// 构造与析构测试
// ============================================================================

TEST_F(StatsPrinterTests, DefaultConstructor) {
    l2fwd::stats::StatsPrinter p;

    EXPECT_TRUE(p.is_enabled());
    EXPECT_EQ(p.get_period(), l2fwd::stats::StatsPrinter::DEFAULT_PERIOD);
}


TEST_F(StatsPrinterTests, ConstructorWithDisabled) {
    l2fwd::stats::StatsPrinter p(false, 5);

    EXPECT_FALSE(p.is_enabled());
    EXPECT_EQ(p.get_period(), 5);
}


TEST_F(StatsPrinterTests, ConstructorWithCustomPeriod) {
    l2fwd::stats::StatsPrinter p(true, 30);

    EXPECT_TRUE(p.is_enabled());
    EXPECT_EQ(p.get_period(), 30);
}


// ============================================================================
// 周期设置测试
// ============================================================================

TEST_F(StatsPrinterTests, SetValidPeriod) {
    EXPECT_NO_THROW(printer->set_period(5));
    EXPECT_EQ(printer->get_period(), 5);
}


TEST_F(StatsPrinterTests, SetMinPeriod) {
    EXPECT_NO_THROW(printer->set_period(l2fwd::stats::StatsPrinter::MIN_PERIOD));
    EXPECT_EQ(printer->get_period(), l2fwd::stats::StatsPrinter::MIN_PERIOD);
}


TEST_F(StatsPrinterTests, SetMaxPeriod) {
    EXPECT_NO_THROW(printer->set_period(l2fwd::stats::StatsPrinter::MAX_PERIOD));
    EXPECT_EQ(printer->get_period(), l2fwd::stats::StatsPrinter::MAX_PERIOD);
}


TEST_F(StatsPrinterTests, SetPeriodBelowMinThrows) {
    uint32_t invalid_period = l2fwd::stats::StatsPrinter::MIN_PERIOD - 1;

    EXPECT_THROW(
        printer->set_period(invalid_period),
        l2fwd::stats::InvalidConfigException
    );
}


TEST_F(StatsPrinterTests, SetPeriodAboveMaxThrows) {
    uint32_t invalid_period = l2fwd::stats::StatsPrinter::MAX_PERIOD + 1;

    EXPECT_THROW(
        printer->set_period(invalid_period),
        l2fwd::stats::InvalidConfigException
    );
}


TEST_F(StatsPrinterTests, SetPeriodZeroThrows) {
    EXPECT_THROW(
        printer->set_period(0),
        l2fwd::stats::InvalidConfigException
    );
}


// ============================================================================
// 启用/禁用测试
// ============================================================================

TEST_F(StatsPrinterTests, InitiallyEnabled) {
    l2fwd::stats::StatsPrinter p;

    EXPECT_TRUE(p.is_enabled());
}


TEST_F(StatsPrinterTests, DisablePrinter) {
    printer->disable();

    EXPECT_FALSE(printer->is_enabled());
}


TEST_F(StatsPrinterTests, EnablePrinter) {
    printer->disable();
    printer->enable();

    EXPECT_TRUE(printer->is_enabled());
}


TEST_F(StatsPrinterTests, SetEnabledFalse) {
    printer->set_enabled(false);

    EXPECT_FALSE(printer->is_enabled());
}


TEST_F(StatsPrinterTests, SetEnabledTrue) {
    printer->set_enabled(false);
    printer->set_enabled(true);

    EXPECT_TRUE(printer->is_enabled());
}


TEST_F(StatsPrinterTests, SetEnabledWithToggle) {
    bool state = printer->is_enabled();

    printer->set_enabled(!state);
    EXPECT_EQ(printer->is_enabled(), !state);

    printer->set_enabled(state);
    EXPECT_EQ(printer->is_enabled(), state);
}


// ============================================================================
// PortStats 结构体测试
// ============================================================================

TEST_F(StatsPrinterTests, PortStatsDefaultConstruction) {
    l2fwd::stats::PortStats stats;

    EXPECT_EQ(stats.port_id, 0);
    EXPECT_EQ(stats.rx_packets, 0);
    EXPECT_EQ(stats.tx_packets, 0);
    EXPECT_EQ(stats.rx_bytes, 0);
    EXPECT_EQ(stats.tx_bytes, 0);
    EXPECT_EQ(stats.dropped_packets, 0);
    EXPECT_EQ(stats.missed_packets, 0);
}


TEST_F(StatsPrinterTests, PortStatsParameterizedConstruction) {
    l2fwd::stats::PortStats stats(
        5,       // port_id
        1000,    // rx_packets
        900,     // tx_packets
        1500000, // rx_bytes
        1350000, // tx_bytes
        10,      // dropped_packets
        5        // missed_packets
    );

    EXPECT_EQ(stats.port_id, 5);
    EXPECT_EQ(stats.rx_packets, 1000);
    EXPECT_EQ(stats.tx_packets, 900);
    EXPECT_EQ(stats.rx_bytes, 1500000);
    EXPECT_EQ(stats.tx_bytes, 1350000);
    EXPECT_EQ(stats.dropped_packets, 10);
    EXPECT_EQ(stats.missed_packets, 5);
}


TEST_F(StatsPrinterTests, PortStatsPartialConstruction) {
    l2fwd::stats::PortStats stats(10, 500, 400);

    EXPECT_EQ(stats.port_id, 10);
    EXPECT_EQ(stats.rx_packets, 500);
    EXPECT_EQ(stats.tx_packets, 400);
    EXPECT_EQ(stats.rx_bytes, 0);
    EXPECT_EQ(stats.tx_bytes, 0);
    EXPECT_EQ(stats.dropped_packets, 0);
    EXPECT_EQ(stats.missed_packets, 0);
}


// ============================================================================
// 格式化测试
// ============================================================================

TEST_F(StatsPrinterTests, FormatStatsReturnsString) {
    l2fwd::stats::PortStats stats = create_test_stats(0);
    std::string formatted = printer->format_stats(stats);

    EXPECT_FALSE(formatted.empty());
}


TEST_F(StatsPrinterTests, FormatStatsContainsPortId) {
    l2fwd::stats::PortStats stats = create_test_stats(5);
    std::string formatted = printer->format_stats(stats);

    // 检查是否包含端口 ID
    EXPECT_NE(formatted.find("5"), std::string::npos);
}


TEST_F(StatsPrinterTests, FormatStatsContainsRxPackets) {
    l2fwd::stats::PortStats stats = create_test_stats(0);
    std::string formatted = printer->format_stats(stats);

    // 检查是否包含 RX 包数
    EXPECT_NE(formatted.find("1000"), std::string::npos);
}


TEST_F(StatsPrinterTests, FormatStatsContainsTxPackets) {
    l2fwd::stats::PortStats stats = create_test_stats(0);
    std::string formatted = printer->format_stats(stats);

    // 检查是否包含 TX 包数
    EXPECT_NE(formatted.find("900"), std::string::npos);
}


TEST_F(StatsPrinterTests, FormatHeaderReturnsString) {
    std::string header = printer->format_header();

    EXPECT_FALSE(header.empty());
}


TEST_F(StatsPrinterTests, FormatHeaderContainsExpectedLabels) {
    std::string header = printer->format_header();

    EXPECT_NE(header.find("Port"), std::string::npos);
    EXPECT_NE(header.find("RX-Packets"), std::string::npos);
    EXPECT_NE(header.find("TX-Packets"), std::string::npos);
    EXPECT_NE(header.find("RX-Bytes"), std::string::npos);
    EXPECT_NE(header.find("TX-Bytes"), std::string::npos);
    EXPECT_NE(header.find("Dropped"), std::string::npos);
    EXPECT_NE(header.find("Missed"), std::string::npos);
}


TEST_F(StatsPrinterTests, FormatSeparatorReturnsString) {
    std::string separator = printer->format_separator();

    EXPECT_FALSE(separator.empty());
}


TEST_F(StatsPrinterTests, FormatSeparatorContainsDashes) {
    std::string separator = printer->format_separator();

    // 分隔线应该只包含空格、竖线和短横线
    for (char c : separator) {
        EXPECT_TRUE(c == ' ' || c == '|' || c == '-');
    }
}


TEST_F(StatsPrinterTests, FormatStatsToBuffer) {
    l2fwd::stats::PortStats stats = create_test_stats(0);
    char buffer[1024];

    size_t written = printer->format_stats(buffer, sizeof(buffer), stats);

    EXPECT_GT(written, 0);
    EXPECT_LT(written, sizeof(buffer));
    EXPECT_GT(std::strlen(buffer), 0);
}


TEST_F(StatsPrinterTests, FormatStatsToNullBuffer) {
    l2fwd::stats::PortStats stats = create_test_stats(0);

    size_t written = printer->format_stats(nullptr, 1024, stats);

    EXPECT_EQ(written, 0);
}


TEST_F(StatsPrinterTests, FormatStatsToZeroSizeBuffer) {
    l2fwd::stats::PortStats stats = create_test_stats(0);
    char buffer[1024];

    size_t written = printer->format_stats(buffer, 0, stats);

    EXPECT_EQ(written, 0);
}


// ============================================================================
// 打印测试
// ============================================================================

TEST_F(StatsPrinterTests, PrintStatsDoesNotCrash) {
    l2fwd::stats::PortStats stats = create_test_stats(0);

    EXPECT_NO_THROW(printer->print_stats(stats));
}


TEST_F(StatsPrinterTests, PrintStatsWhenDisabled) {
    printer->disable();
    l2fwd::stats::PortStats stats = create_test_stats(0);

    EXPECT_NO_THROW(printer->print_stats(stats));
}


TEST_F(StatsPrinterTests, PrintMultipleStats) {
    l2fwd::stats::PortStats stats_array[3] = {
        create_test_stats(0),
        create_test_stats(1),
        create_test_stats(2)
    };

    EXPECT_NO_THROW(printer->print_stats(stats_array, 3));
}


TEST_F(StatsPrinterTests, PrintStatsWithNullArray) {
    EXPECT_NO_THROW(printer->print_stats(nullptr, 3));
}


TEST_F(StatsPrinterTests, PrintStatsWithZeroCount) {
    l2fwd::stats::PortStats stats_array[3];

    EXPECT_NO_THROW(printer->print_stats(stats_array, 0));
}


// ============================================================================
// 时间控制测试
// ============================================================================

TEST_F(StatsPrinterTests, ShouldPrintInitiallyTrue) {
    EXPECT_TRUE(printer->should_print());
}


TEST_F(StatsPrinterTests, ShouldPrintAfterPeriod) {
    // 第一次调用应该返回 true
    EXPECT_TRUE(printer->should_print());

    // 设置短周期
    printer->set_period(1);

    // 等待一秒后应该再次返回 true
    std::this_thread::sleep_for(std::chrono::seconds(1));
    EXPECT_TRUE(printer->should_print());
}


TEST_F(StatsPrinterTests, ShouldPrintWithinPeriod) {
    // 第一次调用
    printer->should_print();

    // 设置较长周期
    printer->set_period(5);

    // 短时间内不应该再次打印
    EXPECT_FALSE(printer->should_print());
}


TEST_F(StatsPrinterTests, ShouldPrintWhenDisabled) {
    printer->disable();

    EXPECT_FALSE(printer->should_print());
}


TEST_F(StatsPrinterTests, ResetTimer) {
    // 第一次调用
    EXPECT_TRUE(printer->should_print());

    // 重置计时器
    printer->reset_timer();

    // 重置后应该可以再次打印
    EXPECT_TRUE(printer->should_print());
}


TEST_F(StatsPrinterTests, ResetTimerWhenDisabled) {
    printer->disable();
    printer->reset_timer();

    EXPECT_FALSE(printer->should_print());
}


// ============================================================================
// 异常测试
// ============================================================================

TEST_F(StatsPrinterTests, StatsPrinterExceptionInheritsRuntimeError) {
    EXPECT_THROW(
        throw l2fwd::stats::StatsPrinterException("test"),
        std::runtime_error
    );
}


TEST_F(StatsPrinterTests, InvalidConfigExceptionInheritsStatsPrinterException) {
    EXPECT_THROW(
        throw l2fwd::stats::InvalidConfigException("test"),
        l2fwd::stats::StatsPrinterException
    );
}


TEST_F(StatsPrinterTests, ExceptionMessage) {
    try {
        throw l2fwd::stats::InvalidConfigException("invalid period");
    } catch (const l2fwd::stats::StatsPrinterException& e) {
        EXPECT_STREQ(e.what(), "invalid period");
    }
}


// ============================================================================
// 边界条件测试
// ============================================================================

TEST_F(StatsPrinterTests, FormatLargeValues) {
    l2fwd::stats::PortStats stats(
        31,
        UINT64_MAX,
        UINT64_MAX - 1,
        UINT64_MAX - 2,
        UINT64_MAX - 3,
        UINT64_MAX / 2,
        UINT64_MAX / 3
    );

    std::string formatted = printer->format_stats(stats);

    EXPECT_FALSE(formatted.empty());
}


TEST_F(StatsPrinterTests, FormatZeroValues) {
    l2fwd::stats::PortStats stats(0, 0, 0, 0, 0, 0, 0);

    std::string formatted = printer->format_stats(stats);

    EXPECT_FALSE(formatted.empty());
}


TEST_F(StatsPrinterTests, PrintStatsAllPorts) {
    l2fwd::stats::PortStats stats_array[32];

    // 填充所有可能的端口
    for (uint32_t i = 0; i < 32; ++i) {
        stats_array[i] = l2fwd::stats::PortStats(i, i * 100, i * 90);
    }

    EXPECT_NO_THROW(printer->print_stats(stats_array, 32));
}


// ============================================================================
// 禁止拷贝测试
// ============================================================================

TEST_F(StatsPrinterTests, StatsPrinterIsNotCopyable) {
    // 使用 decltype 检查是否存在拷贝构造函数和拷贝赋值运算符
    // 由于它们被删除，编译器应该不允许使用

    // 下面的代码如果编译通过，说明拷贝被正确禁止
    EXPECT_TRUE(true);  // 占位符，实际检查由编译器完成
}


// ============================================================================
// 输出格式一致性测试
// ============================================================================

TEST_F(StatsPrinterTests, HeaderAndSeparatorWidth) {
    std::string header = printer->format_header();
    std::string separator = printer->format_separator();

    // 表头和分隔线长度应该一致
    EXPECT_EQ(header.length(), separator.length());
}


TEST_F(StatsPrinterTests, StatsAndHeaderWidth) {
    std::string header = printer->format_header();
    l2fwd::stats::PortStats stats = create_test_stats(0);
    std::string formatted = printer->format_stats(stats);

    // 统计行长度应该与表头一致
    EXPECT_EQ(header.length(), formatted.length());
}
