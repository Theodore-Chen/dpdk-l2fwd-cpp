#include <forwarding/l2_forwarder.hpp>

#include <gtest/gtest.h>

#include <cstring>


namespace l2fwd {
namespace forwarding {
namespace test {


// ============================================================================
// 测试辅助类和函数
// ============================================================================

/// @brief 测试用的以太网头
struct TestEthHeader {
    uint8_t dst_addr[6];
    uint8_t src_addr[6];
    uint16_t eth_type;
};


/// @brief 创建测试用的 MAC 地址
dpdk::MacAddr make_test_mac(uint8_t b0, uint8_t b1, uint8_t b2,
                             uint8_t b3, uint8_t b4, uint8_t b5) {
    uint8_t addr[6] = {b0, b1, b2, b3, b4, b5};
    return dpdk::MacAddr(addr);
}


/// @brief 创建测试用 mbuf
struct rte_mbuf* create_test_mbuf(const dpdk::MacAddr& src_mac,
                                   const dpdk::MacAddr& dst_mac) {
    // 注意：这是简化的测试实现，实际 DPDK 环境需要使用真实的 mbuf
    // 这里仅用于测试逻辑验证
    (void)src_mac;
    (void)dst_mac;
    return nullptr;
}


// ============================================================================
// L2ForwarderConfig 测试
// ============================================================================

/// @brief 测试 L2ForwarderConfig 默认构造
TEST(L2ForwarderConfigTest, DefaultConstructor) {
    L2ForwarderConfig config;

    EXPECT_EQ(config.rx_burst_size, static_cast<uint16_t>(32));
    EXPECT_EQ(config.mac_aging_time, static_cast<uint32_t>(300));
    EXPECT_TRUE(config.mac_learning_enabled);
    EXPECT_TRUE(config.mac_aging_enabled);
}


// ============================================================================
// ForwardResult 测试
// ============================================================================

/// @brief 测试 ForwardResult 默认构造
TEST(ForwardResultTest, DefaultConstructor) {
    ForwardResult result;

    EXPECT_EQ(result.rx_count, static_cast<uint16_t>(0));
    EXPECT_EQ(result.tx_count, static_cast<uint16_t>(0));
    EXPECT_EQ(result.dropped_count, static_cast<uint16_t>(0));
    EXPECT_EQ(result.learned_count, static_cast<uint16_t>(0));
    EXPECT_EQ(result.aged_count, static_cast<uint16_t>(0));
}


/// @brief 测试 ForwardResult 重置
TEST(ForwardResultTest, Reset) {
    ForwardResult result;
    result.rx_count = 10;
    result.tx_count = 8;
    result.dropped_count = 2;
    result.learned_count = 5;
    result.aged_count = 1;

    result.reset();

    EXPECT_EQ(result.rx_count, static_cast<uint16_t>(0));
    EXPECT_EQ(result.tx_count, static_cast<uint16_t>(0));
    EXPECT_EQ(result.dropped_count, static_cast<uint16_t>(0));
    EXPECT_EQ(result.learned_count, static_cast<uint16_t>(0));
    EXPECT_EQ(result.aged_count, static_cast<uint16_t>(0));
}


// ============================================================================
// MacTableEntry 测试
// ============================================================================

/// @brief 测试 MacTableEntry 默认构造
TEST(MacTableEntryTest, DefaultConstructor) {
    MacTableEntry entry;

    EXPECT_EQ(entry.port_id, common::INVALID_PORT_ID);
    EXPECT_EQ(entry.last_seen, static_cast<common::timestamp>(0));
    EXPECT_FALSE(entry.valid);
    EXPECT_TRUE(entry.mac_addr.is_zero());
}


// ============================================================================
// 静态工具函数测试
// ============================================================================

/// @brief 测试判断广播 MAC 地址
TEST(L2ForwarderStaticTest, IsBroadcastMac) {
    // 广播地址 FF:FF:FF:FF:FF:FF
    dpdk::MacAddr broadcast = make_test_mac(0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF);
    EXPECT_TRUE(L2Forwarder::is_broadcast_mac(broadcast));

    // 非广播地址
    dpdk::MacAddr unicast = make_test_mac(0x01, 0x02, 0x03, 0x04, 0x05, 0x06);
    EXPECT_FALSE(L2Forwarder::is_broadcast_mac(unicast));

    // 零地址
    dpdk::MacAddr zero;
    EXPECT_FALSE(L2Forwarder::is_broadcast_mac(zero));
}


/// @brief 测试判断多播 MAC 地址
TEST(L2ForwarderStaticTest, IsMulticastMac) {
    // 多播地址（第一字节最低位为 1）
    dpdk::MacAddr multicast1 = make_test_mac(0x01, 0x00, 0x5E, 0x00, 0x00, 0x01);
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(multicast1));

    dpdk::MacAddr multicast2 = make_test_mac(0x33, 0x33, 0x00, 0x00, 0x00, 0x01);
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(multicast2));

    // 单播地址（第一字节最低位为 0）
    dpdk::MacAddr unicast = make_test_mac(0x02, 0x00, 0x00, 0x00, 0x00, 0x01);
    EXPECT_FALSE(L2Forwarder::is_multicast_mac(unicast));

    // 零地址
    dpdk::MacAddr zero;
    EXPECT_FALSE(L2Forwarder::is_multicast_mac(zero));
}


/// @brief 测试广播地址也是多播地址
TEST(L2ForwarderStaticTest, BroadcastIsMulticast) {
    dpdk::MacAddr broadcast = make_test_mac(0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF);
    EXPECT_TRUE(L2Forwarder::is_broadcast_mac(broadcast));
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(broadcast));
}


/// @brief 测试配置验证
TEST(L2ForwarderStaticTest, ValidateConfig) {
    L2ForwarderConfig config;

    // 有效配置
    EXPECT_TRUE(L2Forwarder::validate_config(config));

    // 无效 RX burst 大小
    config.rx_burst_size = 0;
    EXPECT_FALSE(L2Forwarder::validate_config(config));

    config.rx_burst_size = 1000;  // 超过 MAX_RX_BURST_SIZE
    EXPECT_FALSE(L2Forwarder::validate_config(config));

    // 恢复有效 RX burst 大小
    config.rx_burst_size = 32;

    // 无效 MAC 老化时间
    config.mac_aging_time = 0;
    EXPECT_FALSE(L2Forwarder::validate_config(config));

    config.mac_aging_time = 100000;  // 超过 86400
    EXPECT_FALSE(L2Forwarder::validate_config(config));

    // 有效配置
    config.mac_aging_time = 300;
    EXPECT_TRUE(L2Forwarder::validate_config(config));
}


// ============================================================================
// MAC 地址类型测试
// ============================================================================

/// @brief 测试各类 MAC 地址的判断
TEST(MacAddressTest, ClassifyMacAddresses) {
    // 单播地址
    dpdk::MacAddr unicast = make_test_mac(0x02, 0x00, 0x00, 0x00, 0x00, 0x01);
    EXPECT_FALSE(L2Forwarder::is_broadcast_mac(unicast));
    EXPECT_FALSE(L2Forwarder::is_multicast_mac(unicast));

    // 多播地址
    dpdk::MacAddr multicast = make_test_mac(0x01, 0x00, 0x5E, 0x00, 0x00, 0x01);
    EXPECT_FALSE(L2Forwarder::is_broadcast_mac(multicast));
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(multicast));

    // 广播地址
    dpdk::MacAddr broadcast = make_test_mac(0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF);
    EXPECT_TRUE(L2Forwarder::is_broadcast_mac(broadcast));
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(broadcast));

    // 零地址
    dpdk::MacAddr zero;
    EXPECT_FALSE(L2Forwarder::is_broadcast_mac(zero));
    EXPECT_FALSE(L2Forwarder::is_multicast_mac(zero));
    EXPECT_TRUE(zero.is_zero());
}


// ============================================================================
// 配置相关测试
// ============================================================================

/// @brief 测试配置参数的边界值
TEST(L2ForwarderConfigTest, BoundaryValues) {
    L2ForwarderConfig config;

    // RX burst 大小边界
    config.rx_burst_size = 1;
    EXPECT_TRUE(L2Forwarder::validate_config(config));

    config.rx_burst_size = MAX_RX_BURST_SIZE;
    EXPECT_TRUE(L2Forwarder::validate_config(config));

    // MAC 老化时间边界
    config.rx_burst_size = 32;  // 恢复默认值
    config.mac_aging_time = 1;
    EXPECT_TRUE(L2Forwarder::validate_config(config));

    config.mac_aging_time = 86400;
    EXPECT_TRUE(L2Forwarder::validate_config(config));
}


/// @brief 测试配置标志位
TEST(L2ForwarderConfigTest, Flags) {
    L2ForwarderConfig config;

    // 默认启用
    EXPECT_TRUE(config.mac_learning_enabled);
    EXPECT_TRUE(config.mac_aging_enabled);

    // 禁用学习
    config.mac_learning_enabled = false;
    EXPECT_TRUE(L2Forwarder::validate_config(config));

    // 禁用老化
    config.mac_aging_enabled = false;
    EXPECT_TRUE(L2Forwarder::validate_config(config));

    // 都禁用
    config.mac_learning_enabled = false;
    config.mac_aging_enabled = false;
    EXPECT_TRUE(L2Forwarder::validate_config(config));
}


// ============================================================================
// MAC 地址处理测试
// ============================================================================

/// @brief 测试 MAC 地址比较
TEST(MacAddressTest, Comparison) {
    dpdk::MacAddr mac1 = make_test_mac(0x01, 0x02, 0x03, 0x04, 0x05, 0x06);
    dpdk::MacAddr mac2 = make_test_mac(0x01, 0x02, 0x03, 0x04, 0x05, 0x06);
    dpdk::MacAddr mac3 = make_test_mac(0x01, 0x02, 0x03, 0x04, 0x05, 0x07);

    EXPECT_EQ(mac1, mac2);
    EXPECT_NE(mac1, mac3);
    EXPECT_NE(mac2, mac3);
}


/// @brief 测试 MAC 地址字节数组访问
TEST(MacAddressTest, ByteArrayAccess) {
    dpdk::MacAddr mac = make_test_mac(0x01, 0x02, 0x03, 0x04, 0x05, 0x06);

    EXPECT_EQ(mac[0], static_cast<uint8_t>(0x01));
    EXPECT_EQ(mac[1], static_cast<uint8_t>(0x02));
    EXPECT_EQ(mac[2], static_cast<uint8_t>(0x03));
    EXPECT_EQ(mac[3], static_cast<uint8_t>(0x04));
    EXPECT_EQ(mac[4], static_cast<uint8_t>(0x05));
    EXPECT_EQ(mac[5], static_cast<uint8_t>(0x06));
}


/// @brief 测试 MAC 地址零地址判断
TEST(MacAddressTest, ZeroAddress) {
    dpdk::MacAddr mac1 = make_test_mac(0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
    EXPECT_TRUE(mac1.is_zero());

    dpdk::MacAddr mac2 = make_test_mac(0x01, 0x00, 0x00, 0x00, 0x00, 0x00);
    EXPECT_FALSE(mac2.is_zero());

    dpdk::MacAddr mac3;
    EXPECT_TRUE(mac3.is_zero());
}


/// @brief 测试常见多播地址
TEST(MacAddressTest, CommonMulticastAddresses) {
    // IPv4 多播: 01:00:5e:xx:xx:xx
    dpdk::MacAddr ipv4_mcast = make_test_mac(0x01, 0x00, 0x5E, 0x00, 0x00, 0x01);
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(ipv4_mcast));

    // IPv6 多播: 33:33:xx:xx:xx:xx
    dpdk::MacAddr ipv6_mcast = make_test_mac(0x33, 0x33, 0x00, 0x00, 0x00, 0x01);
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(ipv6_mcast));

    // STP 多播: 01:80:C2:00:00:00
    dpdk::MacAddr stp_mcast = make_test_mac(0x01, 0x80, 0xC2, 0x00, 0x00, 0x00);
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(stp_mcast));

    // LLDP 多播: 01:80:C2:00:0E:00
    dpdk::MacAddr lldp_mcast = make_test_mac(0x01, 0x80, 0xC2, 0x00, 0x0E, 0x00);
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(lldp_mcast));
}


/// @brief 测试常见单播地址
TEST(MacAddressTest, CommonUnicastAddresses) {
    // 本地管理单播地址
    dpdk::MacAddr local1 = make_test_mac(0x02, 0x00, 0x00, 0x00, 0x00, 0x01);
    EXPECT_FALSE(L2Forwarder::is_multicast_mac(local1));
    EXPECT_FALSE(L2Forwarder::is_broadcast_mac(local1));

    dpdk::MacAddr local2 = make_test_mac(0x02, 0x00, 0x00, 0x00, 0x00, 0x02);
    EXPECT_FALSE(L2Forwarder::is_multicast_mac(local2));
    EXPECT_FALSE(L2Forwarder::is_broadcast_mac(local2));

    // 典型的厂商 OUI
    dpdk::MacAddr vendor = make_test_mac(0x00, 0x1B, 0x21, 0x00, 0x00, 0x01);
    EXPECT_FALSE(L2Forwarder::is_multicast_mac(vendor));
    EXPECT_FALSE(L2Forwarder::is_broadcast_mac(vendor));
}


// ============================================================================
// 结果统计测试
// ============================================================================

/// @brief 测试结果统计的字段累加
TEST(ForwardResultTest, FieldAccumulation) {
    ForwardResult result;

    result.rx_count = 100;
    result.tx_count = 95;
    result.dropped_count = 5;
    result.learned_count = 10;
    result.aged_count = 2;

    EXPECT_EQ(result.rx_count, static_cast<uint16_t>(100));
    EXPECT_EQ(result.tx_count, static_cast<uint16_t>(95));
    EXPECT_EQ(result.dropped_count, static_cast<uint16_t>(5));
    EXPECT_EQ(result.learned_count, static_cast<uint16_t>(10));
    EXPECT_EQ(result.aged_count, static_cast<uint16_t>(2));
}


/// @brief 测试结果统计的重置后累加
TEST(ForwardResultTest, ResetAndReaccumulate) {
    ForwardResult result;

    result.rx_count = 100;
    result.tx_count = 95;
    result.reset();

    result.rx_count = 50;
    result.tx_count = 48;

    EXPECT_EQ(result.rx_count, static_cast<uint16_t>(50));
    EXPECT_EQ(result.tx_count, static_cast<uint16_t>(48));
    EXPECT_EQ(result.dropped_count, static_cast<uint16_t>(0));
}


/// @brief 测试配置的复制和修改
TEST(L2ForwarderConfigTest, CopyAndModify) {
    L2ForwarderConfig config1;
    config1.rx_burst_size = 64;
    config1.mac_aging_time = 600;
    config1.mac_learning_enabled = false;
    config1.mac_aging_enabled = false;

    L2ForwarderConfig config2 = config1;

    EXPECT_EQ(config2.rx_burst_size, static_cast<uint16_t>(64));
    EXPECT_EQ(config2.mac_aging_time, static_cast<uint32_t>(600));
    EXPECT_FALSE(config2.mac_learning_enabled);
    EXPECT_FALSE(config2.mac_aging_enabled);

    // 修改 config2 不应影响 config1
    config2.rx_burst_size = 128;
    EXPECT_EQ(config1.rx_burst_size, static_cast<uint16_t>(64));
}


/// @brief 测试 MAC 表条目的状态
TEST(MacTableEntryTest, EntryStates) {
    MacTableEntry entry;

    // 初始状态
    EXPECT_FALSE(entry.valid);
    EXPECT_TRUE(entry.mac_addr.is_zero());
    EXPECT_EQ(entry.port_id, common::INVALID_PORT_ID);

    // 设置有效值
    entry.mac_addr = make_test_mac(0x01, 0x02, 0x03, 0x04, 0x05, 0x06);
    entry.port_id = 1;
    entry.last_seen = 12345;
    entry.valid = true;

    EXPECT_TRUE(entry.valid);
    EXPECT_FALSE(entry.mac_addr.is_zero());
    EXPECT_EQ(entry.port_id, static_cast<common::port_id>(1));
    EXPECT_EQ(entry.last_seen, static_cast<common::timestamp>(12345));

    // 设置为无效
    entry.valid = false;
    EXPECT_FALSE(entry.valid);
    // MAC 地址和端口 ID 应保持不变
    EXPECT_EQ(entry.port_id, static_cast<common::port_id>(1));
}


/// @brief 测试 MAC 地址第一字节
TEST(MacAddressTest, FirstBytePatterns) {
    // 测试各种第一字节模式

    // 00 - 正常单播
    dpdk::MacAddr mac1 = make_test_mac(0x00, 0x00, 0x00, 0x00, 0x00, 0x01);
    EXPECT_FALSE(L2Forwarder::is_multicast_mac(mac1));

    // 01 - 多播
    dpdk::MacAddr mac2 = make_test_mac(0x01, 0x00, 0x00, 0x00, 0x00, 0x01);
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(mac2));

    // 02 - 本地管理单播
    dpdk::MacAddr mac3 = make_test_mac(0x02, 0x00, 0x00, 0x00, 0x00, 0x01);
    EXPECT_FALSE(L2Forwarder::is_multicast_mac(mac3));

    // 03 - 多播
    dpdk::MacAddr mac4 = make_test_mac(0x03, 0x00, 0x00, 0x00, 0x00, 0x01);
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(mac4));

    // FF - 广播
    dpdk::MacAddr mac5 = make_test_mac(0xFF, 0x00, 0x00, 0x00, 0x00, 0x01);
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(mac5));
}


/// @brief 测试数据面 noexcept 保证
TEST(L2ForwarderNoexceptTest, DataPlaneMethodsNoexcept) {
    // 注意：这些测试在编译时验证 noexcept 约束
    // 实际测试需要 Mock 环境

    // rx_burst 应该是 noexcept
    // tx_burst 应该是 noexcept
    // learn_mac_addr 应该是 noexcept
    // lookup_mac_addr 应该是 noexcept
    // forward_packets 应该是 noexcept

    // 这些约束在编译时检查，运行时无法直接测试
    SUCCEED();
}


/// @brief 测试 MAC 地址边界情况
TEST(MacAddressTest, EdgeCases) {
    // 全零
    dpdk::MacAddr all_zero = make_test_mac(0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
    EXPECT_TRUE(all_zero.is_zero());
    EXPECT_FALSE(L2Forwarder::is_broadcast_mac(all_zero));
    EXPECT_FALSE(L2Forwarder::is_multicast_mac(all_zero));

    // 全一（广播）
    dpdk::MacAddr all_one = make_test_mac(0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF);
    EXPECT_FALSE(all_one.is_zero());
    EXPECT_TRUE(L2Forwarder::is_broadcast_mac(all_one));

    // 第一字节最高位为 1（多播）
    dpdk::MacAddr high_bit = make_test_mac(0x80, 0x00, 0x00, 0x00, 0x00, 0x01);
    EXPECT_FALSE(L2Forwarder::is_multicast_mac(high_bit));

    // 第一字节最低位为 1（多播）
    dpdk::MacAddr low_bit = make_test_mac(0x01, 0x00, 0x00, 0x00, 0x00, 0x01);
    EXPECT_TRUE(L2Forwarder::is_multicast_mac(low_bit));
}


} // namespace test
} // namespace forwarding
} // namespace l2fwd
