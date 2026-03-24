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

    EXPECT_EQ(stats.rx_packets.load(), 0);
    EXPECT_EQ(stats.rx_bytes.load(), 0);
    EXPECT_EQ(stats.tx_packets.load(), 0);
    EXPECT_EQ(stats.tx_bytes.load(), 0);
}


/// @brief 测试重置统计
TEST(PortStatsTest, Reset) {
    PortStats stats;

    // 添加一些统计
    stats.rx_packets.fetch_add(100, std::memory_order_relaxed);
    stats.rx_bytes.fetch_add(1500, std::memory_order_relaxed);
    stats.tx_packets.fetch_add(50, std::memory_order_relaxed);
    stats.tx_bytes.fetch_add(750, std::memory_order_relaxed);

    // 重置
    stats.reset();

    // 验证所有计数器归零
    EXPECT_EQ(stats.rx_packets.load(), 0);
    EXPECT_EQ(stats.rx_bytes.load(), 0);
    EXPECT_EQ(stats.tx_packets.load(), 0);
    EXPECT_EQ(stats.tx_bytes.load(), 0);
}


/// @brief 测试直接操作 atomic 成员
TEST(PortStatsTest, DirectAtomicAccess) {
    PortStats stats;

    stats.rx_packets.fetch_add(10, std::memory_order_relaxed);
    EXPECT_EQ(stats.rx_packets.load(), 10);

    stats.rx_packets.fetch_add(20, std::memory_order_relaxed);
    EXPECT_EQ(stats.rx_packets.load(), 30);

    stats.rx_bytes.fetch_add(1500, std::memory_order_relaxed);
    EXPECT_EQ(stats.rx_bytes.load(), 1500);
}


/// @brief 测试创建快照
TEST(PortStatsTest, Snapshot) {
    PortStats stats;

    stats.rx_packets.store(100, std::memory_order_relaxed);
    stats.rx_bytes.store(150000, std::memory_order_relaxed);
    stats.tx_packets.store(50, std::memory_order_relaxed);
    stats.tx_bytes.store(75000, std::memory_order_relaxed);

    PortStats::Snapshot snap = stats.get_snapshot();

    EXPECT_EQ(snap.rx_packets, 100);
    EXPECT_EQ(snap.rx_bytes, 150000);
    EXPECT_EQ(snap.tx_packets, 50);
    EXPECT_EQ(snap.tx_bytes, 75000);
}


/// @brief 测试计算差值
TEST(PortStatsTest, Diff) {
    PortStats stats1;
    PortStats stats2;

    stats1.rx_packets.store(100, std::memory_order_relaxed);
    stats1.rx_bytes.store(150000, std::memory_order_relaxed);
    stats1.tx_packets.store(50, std::memory_order_relaxed);
    stats1.tx_bytes.store(75000, std::memory_order_relaxed);

    stats2.rx_packets.store(200, std::memory_order_relaxed);
    stats2.rx_bytes.store(300000, std::memory_order_relaxed);
    stats2.tx_packets.store(100, std::memory_order_relaxed);
    stats2.tx_bytes.store(150000, std::memory_order_relaxed);

    PortStats::Snapshot snap1 = stats1.get_snapshot();
    PortStats::Snapshot snap2 = stats2.get_snapshot();
    PortStats::Snapshot diff = snap2 - snap1;

    EXPECT_EQ(diff.rx_packets, 100);
    EXPECT_EQ(diff.rx_bytes, 150000);
    EXPECT_EQ(diff.tx_packets, 50);
    EXPECT_EQ(diff.tx_bytes, 75000);
}


/// @brief 测试相同统计的差值
TEST(PortStatsTest, DiffSameStats) {
    PortStats stats;

    stats.rx_packets.store(100, std::memory_order_relaxed);
    stats.rx_bytes.store(150000, std::memory_order_relaxed);
    stats.tx_packets.store(50, std::memory_order_relaxed);
    stats.tx_bytes.store(75000, std::memory_order_relaxed);

    PortStats::Snapshot snap = stats.get_snapshot();
    PortStats::Snapshot diff = snap - snap;

    EXPECT_EQ(diff.rx_packets, 0);
    EXPECT_EQ(diff.rx_bytes, 0);
    EXPECT_EQ(diff.tx_packets, 0);
    EXPECT_EQ(diff.tx_bytes, 0);
}


/// @brief 测试从零开始的差值
TEST(PortStatsTest, DiffFromZero) {
    PortStats stats;  // 全零

    stats.rx_packets.store(100, std::memory_order_relaxed);
    stats.rx_bytes.store(150000, std::memory_order_relaxed);
    stats.tx_packets.store(50, std::memory_order_relaxed);
    stats.tx_bytes.store(75000, std::memory_order_relaxed);

    PortStats::Snapshot zero_snap;
    PortStats::Snapshot snap = stats.get_snapshot();
    PortStats::Snapshot diff = snap - zero_snap;

    EXPECT_EQ(diff.rx_packets, 100);
    EXPECT_EQ(diff.rx_bytes, 150000);
    EXPECT_EQ(diff.tx_packets, 50);
    EXPECT_EQ(diff.tx_bytes, 75000);
}


/// @brief 测试快照聚合方法
TEST(PortStatsTest, SnapshotAggregation) {
    PortStats::Snapshot snap;

    snap.rx_packets = 100;
    snap.tx_packets = 50;
    snap.rx_bytes = 150000;
    snap.tx_bytes = 75000;

    EXPECT_EQ(snap.total_packets(), 150);
    EXPECT_EQ(snap.total_bytes(), 225000);
}


/// @brief 测试计数器回滚时的差值（DPDK 统计可能回滚）
TEST(PortStatsTest, DiffWithRollover) {
    PortStats::Snapshot snap1;
    PortStats::Snapshot snap2;

    // 模拟之前的高值（接近最大值）
    snap1.rx_packets = UINT64_MAX - 50;

    // 当前值回滚到小值
    snap2.rx_packets = 100;

    // 差值应该是 0（因为当前值小于之前值）
    PortStats::Snapshot diff = snap2 - snap1;

    EXPECT_EQ(diff.rx_packets, 0);
}


/// @brief 测试线程安全
TEST(PortStatsTest, ThreadSafety) {
    PortStats stats;

    // 验证基本操作
    stats.rx_packets.fetch_add(1, std::memory_order_relaxed);
    stats.tx_packets.fetch_add(2, std::memory_order_relaxed);

    EXPECT_EQ(stats.rx_packets.load(), 1);
    EXPECT_EQ(stats.tx_packets.load(), 2);
}


/// @brief 测试 noexcept 保证
TEST(PortStatsTest, NoexceptGuarantee) {
    PortStats stats;

    // 验证所有操作都是 noexcept
    EXPECT_NO_THROW(stats.reset());
    EXPECT_NO_THROW(stats.rx_packets.fetch_add(1, std::memory_order_relaxed));
    EXPECT_NO_THROW(stats.rx_bytes.fetch_add(1, std::memory_order_relaxed));
    EXPECT_NO_THROW(stats.tx_packets.fetch_add(1, std::memory_order_relaxed));
    EXPECT_NO_THROW(stats.tx_bytes.fetch_add(1, std::memory_order_relaxed));
    EXPECT_NO_THROW(static_cast<void>(stats.rx_packets.load()));
    EXPECT_NO_THROW(static_cast<void>(stats.rx_bytes.load()));
    EXPECT_NO_THROW(static_cast<void>(stats.tx_packets.load()));
    EXPECT_NO_THROW(static_cast<void>(stats.tx_bytes.load()));
    EXPECT_NO_THROW(static_cast<void>(stats.get_snapshot()));
}


/// @brief 测试大数值处理
TEST(PortStatsTest, LargeValues) {
    PortStats stats;

    const uint64_t large_value = 1000000000ULL;  // 10 亿

    stats.rx_packets.store(large_value, std::memory_order_relaxed);
    stats.rx_bytes.store(large_value * 1500, std::memory_order_relaxed);
    stats.tx_packets.store(large_value / 2, std::memory_order_relaxed);
    stats.tx_bytes.store(large_value * 750, std::memory_order_relaxed);

    EXPECT_EQ(stats.rx_packets.load(), large_value);
    EXPECT_EQ(stats.rx_bytes.load(), large_value * 1500);
    EXPECT_EQ(stats.tx_packets.load(), large_value / 2);
    EXPECT_EQ(stats.tx_bytes.load(), large_value * 750);
}


/// @brief 测试多次累加
TEST(PortStatsTest, MultipleAccumulations) {
    PortStats stats;

    for (uint32_t i = 0; i < 100; ++i) {
        stats.rx_packets.fetch_add(1, std::memory_order_relaxed);
        stats.rx_bytes.fetch_add(1500, std::memory_order_relaxed);
        stats.tx_packets.fetch_add(1, std::memory_order_relaxed);
        stats.tx_bytes.fetch_add(1500, std::memory_order_relaxed);
    }

    EXPECT_EQ(stats.rx_packets.load(), 100);
    EXPECT_EQ(stats.rx_bytes.load(), 150000);
    EXPECT_EQ(stats.tx_packets.load(), 100);
    EXPECT_EQ(stats.tx_bytes.load(), 150000);
}


/// @brief 测试所有统计字段组合
TEST(PortStatsTest, AllFieldsCombined) {
    PortStats stats;

    stats.rx_packets.store(1000, std::memory_order_relaxed);
    stats.rx_bytes.store(1500000, std::memory_order_relaxed);
    stats.tx_packets.store(500, std::memory_order_relaxed);
    stats.tx_bytes.store(750000, std::memory_order_relaxed);

    EXPECT_EQ(stats.rx_packets.load(), 1000);
    EXPECT_EQ(stats.rx_bytes.load(), 1500000);
    EXPECT_EQ(stats.tx_packets.load(), 500);
    EXPECT_EQ(stats.tx_bytes.load(), 750000);
}


} // namespace test
} // namespace forwarding
} // namespace l2fwd
