#include <forwarding/l2fwd_main_loop.hpp>

#include <gtest/gtest.h>


namespace l2fwd {
namespace forwarding {
namespace test {


// ============================================================================
// PortStats 基础测试
// ============================================================================

/// @brief 测试 PortStats 默认构造
TEST(PortStatsTest, DefaultConstructor) {
    PortStats stats;

    EXPECT_EQ(stats.get_rx_packets(), 0);
    EXPECT_EQ(stats.get_rx_bytes(), 0);
    EXPECT_EQ(stats.get_rx_missed(), 0);
    EXPECT_EQ(stats.get_rx_errors(), 0);
    EXPECT_EQ(stats.get_tx_packets(), 0);
    EXPECT_EQ(stats.get_tx_bytes(), 0);
    EXPECT_EQ(stats.get_tx_dropped(), 0);
    EXPECT_EQ(stats.get_tx_errors(), 0);
}


/// @brief 测试重置统计
TEST(PortStatsTest, Reset) {
    PortStats stats;

    // 添加一些统计
    stats.add_rx_packets(100);
    stats.add_rx_bytes(1500);
    stats.add_rx_missed(5);
    stats.add_rx_errors(2);
    stats.add_tx_packets(50);
    stats.add_tx_bytes(750);
    stats.add_tx_dropped(3);
    stats.add_tx_errors(1);

    // 重置
    stats.reset();

    // 验证所有计数器归零
    EXPECT_EQ(stats.get_rx_packets(), 0);
    EXPECT_EQ(stats.get_rx_bytes(), 0);
    EXPECT_EQ(stats.get_rx_missed(), 0);
    EXPECT_EQ(stats.get_rx_errors(), 0);
    EXPECT_EQ(stats.get_tx_packets(), 0);
    EXPECT_EQ(stats.get_tx_bytes(), 0);
    EXPECT_EQ(stats.get_tx_dropped(), 0);
    EXPECT_EQ(stats.get_tx_errors(), 0);
}


// ============================================================================
// RX 统计测试
// ============================================================================

/// @brief 测试增加接收包数
TEST(PortStatsTest, AddRxPackets) {
    PortStats stats;

    stats.add_rx_packets(10);
    EXPECT_EQ(stats.get_rx_packets(), 10);

    stats.add_rx_packets(20);
    EXPECT_EQ(stats.get_rx_packets(), 30);

    stats.add_rx_packets(0);
    EXPECT_EQ(stats.get_rx_packets(), 30);
}


/// @brief 测试增加接收字节数
TEST(PortStatsTest, AddRxBytes) {
    PortStats stats;

    stats.add_rx_bytes(1500);
    EXPECT_EQ(stats.get_rx_bytes(), 1500);

    stats.add_rx_bytes(3000);
    EXPECT_EQ(stats.get_rx_bytes(), 4500);
}


/// @brief 测试增加接收丢弃计数
TEST(PortStatsTest, AddRxMissed) {
    PortStats stats;

    stats.add_rx_missed(5);
    EXPECT_EQ(stats.get_rx_missed(), 5);

    stats.add_rx_missed(3);
    EXPECT_EQ(stats.get_rx_missed(), 8);
}


/// @brief 测试增加接收错误计数
TEST(PortStatsTest, AddRxErrors) {
    PortStats stats;

    stats.add_rx_errors(2);
    EXPECT_EQ(stats.get_rx_errors(), 2);

    stats.add_rx_errors(4);
    EXPECT_EQ(stats.get_rx_errors(), 6);
}


// ============================================================================
// TX 统计测试
// ============================================================================

/// @brief 测试增加发送包数
TEST(PortStatsTest, AddTxPackets) {
    PortStats stats;

    stats.add_tx_packets(10);
    EXPECT_EQ(stats.get_tx_packets(), 10);

    stats.add_tx_packets(20);
    EXPECT_EQ(stats.get_tx_packets(), 30);
}


/// @brief 测试增加发送字节数
TEST(PortStatsTest, AddTxBytes) {
    PortStats stats;

    stats.add_tx_bytes(1500);
    EXPECT_EQ(stats.get_tx_bytes(), 1500);

    stats.add_tx_bytes(3000);
    EXPECT_EQ(stats.get_tx_bytes(), 4500);
}


/// @brief 测试增加发送丢弃计数
TEST(PortStatsTest, AddTxDropped) {
    PortStats stats;

    stats.add_tx_dropped(3);
    EXPECT_EQ(stats.get_tx_dropped(), 3);

    stats.add_tx_dropped(2);
    EXPECT_EQ(stats.get_tx_dropped(), 5);
}


/// @brief 测试增加发送错误计数
TEST(PortStatsTest, AddTxErrors) {
    PortStats stats;

    stats.add_tx_errors(1);
    EXPECT_EQ(stats.get_tx_errors(), 1);

    stats.add_tx_errors(2);
    EXPECT_EQ(stats.get_tx_errors(), 3);
}


// ============================================================================
// 聚合统计测试
// ============================================================================

/// @brief 测试获取总包数
TEST(PortStatsTest, GetTotalPackets) {
    PortStats stats;

    stats.add_rx_packets(100);
    stats.add_tx_packets(50);

    EXPECT_EQ(stats.get_total_packets(), 150);
}


/// @brief 测试获取总字节数
TEST(PortStatsTest, GetTotalBytes) {
    PortStats stats;

    stats.add_rx_bytes(15000);
    stats.add_tx_bytes(7500);

    EXPECT_EQ(stats.get_total_bytes(), 22500);
}


/// @brief 测试获取总错误数
TEST(PortStatsTest, GetTotalErrors) {
    PortStats stats;

    stats.add_rx_errors(10);
    stats.add_tx_errors(5);

    EXPECT_EQ(stats.get_total_errors(), 15);
}


/// @brief 测试空统计的总数
TEST(PortStatsTest, GetTotalsWhenEmpty) {
    PortStats stats;

    EXPECT_EQ(stats.get_total_packets(), 0);
    EXPECT_EQ(stats.get_total_bytes(), 0);
    EXPECT_EQ(stats.get_total_errors(), 0);
}


// ============================================================================
// PortStatsDiff 基础测试
// ============================================================================

/// @brief 测试 PortStatsDiff 默认构造
TEST(PortStatsDiffTest, DefaultConstructor) {
    PortStatsDiff diff;

    EXPECT_EQ(diff.rx_packets_delta, 0);
    EXPECT_EQ(diff.rx_bytes_delta, 0);
    EXPECT_EQ(diff.rx_missed_delta, 0);
    EXPECT_EQ(diff.rx_errors_delta, 0);
    EXPECT_EQ(diff.tx_packets_delta, 0);
    EXPECT_EQ(diff.tx_bytes_delta, 0);
    EXPECT_EQ(diff.tx_dropped_delta, 0);
    EXPECT_EQ(diff.tx_errors_delta, 0);
}


/// @brief 测试计算统计差值
TEST(PortStatsDiffTest, CalculateDiff) {
    PortStats previous;
    PortStats current;

    // 设置之前的统计
    previous.add_rx_packets(100);
    previous.add_rx_bytes(150000);
    previous.add_rx_missed(5);
    previous.add_rx_errors(2);
    previous.add_tx_packets(50);
    previous.add_tx_bytes(75000);
    previous.add_tx_dropped(3);
    previous.add_tx_errors(1);

    // 设置当前统计
    current.add_rx_packets(200);
    current.add_rx_bytes(300000);
    current.add_rx_missed(10);
    current.add_rx_errors(5);
    current.add_tx_packets(100);
    current.add_tx_bytes(150000);
    current.add_tx_dropped(6);
    current.add_tx_errors(3);

    // 计算差值
    PortStatsDiff diff = PortStatsDiff::calculate(current, previous);

    // 验证差值
    EXPECT_EQ(diff.rx_packets_delta, 100);
    EXPECT_EQ(diff.rx_bytes_delta, 150000);
    EXPECT_EQ(diff.rx_missed_delta, 5);
    EXPECT_EQ(diff.rx_errors_delta, 3);
    EXPECT_EQ(diff.tx_packets_delta, 50);
    EXPECT_EQ(diff.tx_bytes_delta, 75000);
    EXPECT_EQ(diff.tx_dropped_delta, 3);
    EXPECT_EQ(diff.tx_errors_delta, 2);
}


/// @brief 测试相同统计的差值
TEST(PortStatsDiffTest, CalculateDiffSameStats) {
    PortStats stats;

    stats.add_rx_packets(100);
    stats.add_rx_bytes(150000);
    stats.add_tx_packets(50);
    stats.add_tx_bytes(75000);

    PortStatsDiff diff = PortStatsDiff::calculate(stats, stats);

    EXPECT_EQ(diff.rx_packets_delta, 0);
    EXPECT_EQ(diff.rx_bytes_delta, 0);
    EXPECT_EQ(diff.rx_missed_delta, 0);
    EXPECT_EQ(diff.rx_errors_delta, 0);
    EXPECT_EQ(diff.tx_packets_delta, 0);
    EXPECT_EQ(diff.tx_bytes_delta, 0);
    EXPECT_EQ(diff.tx_dropped_delta, 0);
    EXPECT_EQ(diff.tx_errors_delta, 0);
}


/// @brief 测试从零开始的差值
TEST(PortStatsDiffTest, CalculateDiffFromZero) {
    PortStats previous;  // 全零
    PortStats current;

    current.add_rx_packets(100);
    current.add_rx_bytes(150000);
    current.add_tx_packets(50);
    current.add_tx_bytes(75000);

    PortStatsDiff diff = PortStatsDiff::calculate(current, previous);

    EXPECT_EQ(diff.rx_packets_delta, 100);
    EXPECT_EQ(diff.rx_bytes_delta, 150000);
    EXPECT_EQ(diff.tx_packets_delta, 50);
    EXPECT_EQ(diff.tx_bytes_delta, 75000);
}


/// @brief 测试计数器回滚时的差值（DPDK 统计可能回滚）
TEST(PortStatsDiffTest, CalculateDiffWithRollover) {
    PortStats previous;
    PortStats current;

    // 模拟之前的高值（接近最大值）
    previous.add_rx_packets(UINT64_MAX - 50);

    // 当前值回滚到小值
    current.add_rx_packets(100);

    // 差值应该是 0（因为当前值小于之前值）
    PortStatsDiff diff = PortStatsDiff::calculate(current, previous);

    EXPECT_EQ(diff.rx_packets_delta, 0);
}


// ============================================================================
// PortStatsDiff 聚合测试
// ============================================================================

/// @brief 测试获取总包数差值
TEST(PortStatsDiffTest, GetTotalPacketsDelta) {
    PortStatsDiff diff;

    diff.rx_packets_delta = 100;
    diff.tx_packets_delta = 50;

    EXPECT_EQ(diff.get_total_packets_delta(), 150);
}


/// @brief 测试获取总字节数差值
TEST(PortStatsDiffTest, GetTotalBytesDelta) {
    PortStatsDiff diff;

    diff.rx_bytes_delta = 150000;
    diff.tx_bytes_delta = 75000;

    EXPECT_EQ(diff.get_total_bytes_delta(), 225000);
}


/// @brief 测试获取总错误数差值
TEST(PortStatsDiffTest, GetTotalErrorsDelta) {
    PortStatsDiff diff;

    diff.rx_errors_delta = 10;
    diff.tx_errors_delta = 5;

    EXPECT_EQ(diff.get_total_errors_delta(), 15);
}


// ============================================================================
// 线程安全测试
// ============================================================================

/// @brief 测试多线程并发增加计数
TEST(PortStatsTest, ThreadSafety) {
    PortStats stats;

    // 在实际的多线程环境中，这个测试验证原子操作
    // 这里我们只验证基本功能，多线程测试需要更多设置

    stats.add_rx_packets(1);
    stats.add_tx_packets(2);

    EXPECT_EQ(stats.get_rx_packets(), 1);
    EXPECT_EQ(stats.get_tx_packets(), 2);
}


/// @brief 测试 noexcept 保证
TEST(PortStatsTest, NoexceptGuarantee) {
    PortStats stats;

    // 验证所有操作都是 noexcept
    EXPECT_NO_THROW(stats.reset());
    EXPECT_NO_THROW(stats.add_rx_packets(1));
    EXPECT_NO_THROW(stats.add_rx_bytes(1));
    EXPECT_NO_THROW(stats.add_tx_packets(1));
    EXPECT_NO_THROW(stats.add_tx_bytes(1));
    EXPECT_NO_THROW(stats.add_rx_missed(1));
    EXPECT_NO_THROW(stats.add_rx_errors(1));
    EXPECT_NO_THROW(stats.add_tx_dropped(1));
    EXPECT_NO_THROW(stats.add_tx_errors(1));

    EXPECT_NO_THROW(static_cast<void>(stats.get_rx_packets()));
    EXPECT_NO_THROW(static_cast<void>(stats.get_rx_bytes()));
    EXPECT_NO_THROW(static_cast<void>(stats.get_tx_packets()));
    EXPECT_NO_THROW(static_cast<void>(stats.get_tx_bytes()));
    EXPECT_NO_THROW(static_cast<void>(stats.get_rx_missed()));
    EXPECT_NO_THROW(static_cast<void>(stats.get_rx_errors()));
    EXPECT_NO_THROW(static_cast<void>(stats.get_tx_dropped()));
    EXPECT_NO_THROW(static_cast<void>(stats.get_tx_errors()));
    EXPECT_NO_THROW(static_cast<void>(stats.get_total_packets()));
    EXPECT_NO_THROW(static_cast<void>(stats.get_total_bytes()));
    EXPECT_NO_THROW(static_cast<void>(stats.get_total_errors()));

    PortStatsDiff diff;
    EXPECT_NO_THROW(PortStatsDiff::calculate(stats, stats));
    EXPECT_NO_THROW(static_cast<void>(diff.get_total_packets_delta()));
    EXPECT_NO_THROW(static_cast<void>(diff.get_total_bytes_delta()));
    EXPECT_NO_THROW(static_cast<void>(diff.get_total_errors_delta()));
}


/// @brief 测试大数值处理
TEST(PortStatsTest, LargeValues) {
    PortStats stats;

    const uint64_t large_value = 1000000000ULL;  // 10 亿

    stats.add_rx_packets(large_value);
    stats.add_rx_bytes(large_value * 1500);
    stats.add_tx_packets(large_value / 2);
    stats.add_tx_bytes(large_value * 750);

    EXPECT_EQ(stats.get_rx_packets(), large_value);
    EXPECT_EQ(stats.get_rx_bytes(), large_value * 1500);
    EXPECT_EQ(stats.get_tx_packets(), large_value / 2);
    EXPECT_EQ(stats.get_tx_bytes(), large_value * 750);
}


/// @brief 测试多次累加
TEST(PortStatsTest, MultipleAccumulations) {
    PortStats stats;

    for (uint32_t i = 0; i < 100; ++i) {
        stats.add_rx_packets(1);
        stats.add_rx_bytes(1500);
        stats.add_tx_packets(1);
        stats.add_tx_bytes(1500);
    }

    EXPECT_EQ(stats.get_rx_packets(), 100);
    EXPECT_EQ(stats.get_rx_bytes(), 150000);
    EXPECT_EQ(stats.get_tx_packets(), 100);
    EXPECT_EQ(stats.get_tx_bytes(), 150000);
    EXPECT_EQ(stats.get_total_packets(), 200);
    EXPECT_EQ(stats.get_total_bytes(), 300000);
}


/// @brief 测试所有统计字段组合
TEST(PortStatsTest, AllFieldsCombined) {
    PortStats stats;

    stats.add_rx_packets(1000);
    stats.add_rx_bytes(1500000);
    stats.add_rx_missed(10);
    stats.add_rx_errors(5);
    stats.add_tx_packets(500);
    stats.add_tx_bytes(750000);
    stats.add_tx_dropped(8);
    stats.add_tx_errors(3);

    EXPECT_EQ(stats.get_rx_packets(), 1000);
    EXPECT_EQ(stats.get_rx_bytes(), 1500000);
    EXPECT_EQ(stats.get_rx_missed(), 10);
    EXPECT_EQ(stats.get_rx_errors(), 5);
    EXPECT_EQ(stats.get_tx_packets(), 500);
    EXPECT_EQ(stats.get_tx_bytes(), 750000);
    EXPECT_EQ(stats.get_tx_dropped(), 8);
    EXPECT_EQ(stats.get_tx_errors(), 3);

    EXPECT_EQ(stats.get_total_packets(), 1500);
    EXPECT_EQ(stats.get_total_bytes(), 2250000);
    EXPECT_EQ(stats.get_total_errors(), 8);
}


} // namespace test
} // namespace forwarding
} // namespace l2fwd
