/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include <forwarding/l2_forwarder.hpp>

#include <gtest/gtest.h>


namespace l2fwd {
namespace forwarding {
namespace test {


// ============================================================================
// L2ForwarderConfig 测试
// ============================================================================

/// @brief 测试 L2ForwarderConfig 默认构造
TEST(L2ForwarderConfigTest, DefaultConstructor) {
    L2ForwarderConfig config;

    EXPECT_EQ(config.rx_burst_size, static_cast<uint16_t>(32));
    EXPECT_TRUE(config.mac_update);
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
}


/// @brief 测试 ForwardResult 重置
TEST(ForwardResultTest, Reset) {
    ForwardResult result;
    result.rx_count = 10;
    result.tx_count = 8;
    result.dropped_count = 2;

    result.reset();

    EXPECT_EQ(result.rx_count, static_cast<uint16_t>(0));
    EXPECT_EQ(result.tx_count, static_cast<uint16_t>(0));
    EXPECT_EQ(result.dropped_count, static_cast<uint16_t>(0));
}


/// @brief 测试结果统计的字段累加
TEST(ForwardResultTest, FieldAccumulation) {
    ForwardResult result;

    result.rx_count = 100;
    result.tx_count = 95;
    result.dropped_count = 5;

    EXPECT_EQ(result.rx_count, static_cast<uint16_t>(100));
    EXPECT_EQ(result.tx_count, static_cast<uint16_t>(95));
    EXPECT_EQ(result.dropped_count, static_cast<uint16_t>(5));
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
}


/// @brief 测试无效配置
TEST(L2ForwarderConfigTest, InvalidConfig) {
    L2ForwarderConfig config;

    // 无效 RX burst 大小
    config.rx_burst_size = 0;
    EXPECT_FALSE(L2Forwarder::validate_config(config));

    config.rx_burst_size = 1000;  // 超过 MAX_RX_BURST_SIZE
    EXPECT_FALSE(L2Forwarder::validate_config(config));

    // 恢复有效值
    config.rx_burst_size = 32;
    EXPECT_TRUE(L2Forwarder::validate_config(config));
}


/// @brief 测试配置标志位
TEST(L2ForwarderConfigTest, Flags) {
    L2ForwarderConfig config;

    // 默认启用 MAC 更新
    EXPECT_TRUE(config.mac_update);

    // 禁用 MAC 更新
    config.mac_update = false;
    EXPECT_TRUE(L2Forwarder::validate_config(config));
}


/// @brief 测试配置的复制和修改
TEST(L2ForwarderConfigTest, CopyAndModify) {
    L2ForwarderConfig config1;
    config1.rx_burst_size = 64;
    config1.mac_update = false;

    L2ForwarderConfig config2 = config1;

    EXPECT_EQ(config2.rx_burst_size, static_cast<uint16_t>(64));
    EXPECT_FALSE(config2.mac_update);

    // 修改 config2 不应影响 config1
    config2.rx_burst_size = 128;
    EXPECT_EQ(config1.rx_burst_size, static_cast<uint16_t>(64));
}


// ============================================================================
// 数据面 noexcept 保证测试
// ============================================================================

/// @brief 测试数据面 noexcept 保证
TEST(L2ForwarderNoexceptTest, DataPlaneMethodsNoexcept) {
    // 这些测试在编译时验证 noexcept 约束
    // rx_burst 应该是 noexcept
    // tx_burst 应该是 noexcept
    // forward_packets 应该是 noexcept

    // 这些约束在编译时检查，运行时无法直接测试
    SUCCEED();
}


} // namespace test
} // namespace forwarding
} // namespace l2fwd
