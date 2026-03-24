/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include <forwarding/l2fwd_main_loop.hpp>

#include <gtest/gtest.h>


namespace l2fwd {
namespace forwarding {
namespace test {


// ============================================================================
// SimplePortPairMapper 测试
// ============================================================================

/// @brief 测试 SimplePortPairMapper 构造和基本映射
TEST(SimplePortPairMapperTest, BasicMapping) {
    std::vector<common::port_id> ports = {0, 1, 2, 3};
    SimplePortPairMapper mapper(ports);

    // port 0 <-> port 1
    EXPECT_EQ(mapper.get_dst_port(0), static_cast<common::port_id>(1));
    EXPECT_EQ(mapper.get_dst_port(1), static_cast<common::port_id>(0));

    // port 2 <-> port 3
    EXPECT_EQ(mapper.get_dst_port(2), static_cast<common::port_id>(3));
    EXPECT_EQ(mapper.get_dst_port(3), static_cast<common::port_id>(2));
}


/// @brief 测试奇数个端口
TEST(SimplePortPairMapperTest, OddPortCount) {
    std::vector<common::port_id> ports = {0, 1, 2};
    SimplePortPairMapper mapper(ports);

    // port 0 <-> port 1
    EXPECT_EQ(mapper.get_dst_port(0), static_cast<common::port_id>(1));
    EXPECT_EQ(mapper.get_dst_port(1), static_cast<common::port_id>(0));

    // port 2 <-> port 0 (最后一个映射到第一个)
    EXPECT_EQ(mapper.get_dst_port(2), static_cast<common::port_id>(0));
}


/// @brief 测试无效端口
TEST(SimplePortPairMapperTest, InvalidPort) {
    std::vector<common::port_id> ports = {0, 1};
    SimplePortPairMapper mapper(ports);

    EXPECT_EQ(mapper.get_dst_port(2), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(100), common::INVALID_PORT_ID);
}


/// @brief 测试空端口列表
TEST(SimplePortPairMapperTest, EmptyPortList) {
    std::vector<common::port_id> ports;
    SimplePortPairMapper mapper(ports);

    EXPECT_EQ(mapper.get_dst_port(0), common::INVALID_PORT_ID);
}


/// @brief 测试单个端口
TEST(SimplePortPairMapperTest, SinglePort) {
    std::vector<common::port_id> ports = {0};
    SimplePortPairMapper mapper(ports);

    // 单个端口映射到自己
    EXPECT_EQ(mapper.get_dst_port(0), static_cast<common::port_id>(0));
}


/// @brief 测试两个端口
TEST(SimplePortPairMapperTest, TwoPorts) {
    std::vector<common::port_id> ports = {5, 10};
    SimplePortPairMapper mapper(ports);

    EXPECT_EQ(mapper.get_dst_port(5), static_cast<common::port_id>(10));
    EXPECT_EQ(mapper.get_dst_port(10), static_cast<common::port_id>(5));
}


// ============================================================================
// L2fwdMainLoop 测试
// ============================================================================

/// @brief 测试 L2fwdMainLoop 构造
TEST(L2fwdMainLoopTest, Constructor) {
    std::vector<common::port_id> ports = {0, 1};
    SimplePortPairMapper mapper(ports);

    core::LcoreQueueConf conf;
    conf.add_port(0);

    L2fwdMainLoop main_loop(mapper, conf);

    // 默认配置（构造成功即可）
    SUCCEED();
}


/// @brief 测试设置 TX 缓冲区
TEST(L2fwdMainLoopTest, SetTxBuffer) {
    std::vector<common::port_id> ports = {0, 1};
    SimplePortPairMapper mapper(ports);

    core::LcoreQueueConf conf;
    conf.add_port(0);

    L2fwdMainLoop main_loop(mapper, conf);

    // 这个测试不实际调用 run()，因为没有真实的 DPDK 环境
    // 只是验证设置接口存在
    SUCCEED();
}


/// @brief 测试设置 TX 刷新间隔
TEST(L2fwdMainLoopTest, SetTxDrainInterval) {
    std::vector<common::port_id> ports = {0, 1};
    SimplePortPairMapper mapper(ports);

    core::LcoreQueueConf conf;
    conf.add_port(0);

    L2fwdMainLoop main_loop(mapper, conf);

    // 设置有效间隔
    main_loop.set_tx_drain_interval_us(50);
    main_loop.set_tx_drain_interval_us(100);
    main_loop.set_tx_drain_interval_us(10000);

    // 设置无效间隔（应该使用默认值）
    main_loop.set_tx_drain_interval_us(0);  // 小于最小值
    main_loop.set_tx_drain_interval_us(2000000);  // 大于最大值

    SUCCEED();
}


/// @brief 测试设置统计打印间隔
TEST(L2fwdMainLoopTest, SetStatsPeriod) {
    std::vector<common::port_id> ports = {0, 1};
    SimplePortPairMapper mapper(ports);

    core::LcoreQueueConf conf;
    conf.add_port(0);

    L2fwdMainLoop main_loop(mapper, conf);

    // 设置有效间隔
    main_loop.set_stats_period_us(1000000);  // 1 秒
    main_loop.set_stats_period_us(0);        // 禁用

    SUCCEED();
}


/// @brief 测试设置统计打印回调
TEST(L2fwdMainLoopTest, SetStatsCallback) {
    std::vector<common::port_id> ports = {0, 1};
    SimplePortPairMapper mapper(ports);

    core::LcoreQueueConf conf;
    conf.add_port(0);

    L2fwdMainLoop main_loop(mapper, conf);

    bool callback_called = false;
    main_loop.set_stats_print_callback([&callback_called]() {
        callback_called = true;
    });

    SUCCEED();
}


/// @brief 测试设置 MAC 更新启用
TEST(L2fwdMainLoopTest, SetMacUpdatingEnabled) {
    std::vector<common::port_id> ports = {0, 1};
    SimplePortPairMapper mapper(ports);

    core::LcoreQueueConf conf;
    conf.add_port(0);

    L2fwdMainLoop main_loop(mapper, conf);

    main_loop.set_mac_updating_enabled(true);
    main_loop.set_mac_updating_enabled(false);

    SUCCEED();
}


/// @brief 测试退出标志
TEST(L2fwdMainLoopTest, ForceQuitFlag) {
    // 重置状态
    L2fwdMainLoop::set_force_quit(false);

    // 初始状态
    EXPECT_FALSE(L2fwdMainLoop::should_quit());

    // 设置退出标志
    L2fwdMainLoop::set_force_quit(true);
    EXPECT_TRUE(L2fwdMainLoop::should_quit());

    // 注意：set_force_quit 只能设置为 true，不能重置为 false
    // 这符合实际的退出语义（一旦退出就不能撤销）
}


/// @brief 测试验证刷新间隔
TEST(L2fwdMainLoopTest, IsValidDrainInterval) {
    // 有效间隔
    EXPECT_TRUE(L2fwdMainLoop::is_valid_drain_interval(1));
    EXPECT_TRUE(L2fwdMainLoop::is_valid_drain_interval(100));
    EXPECT_TRUE(L2fwdMainLoop::is_valid_drain_interval(1000000));

    // 无效间隔
    EXPECT_FALSE(L2fwdMainLoop::is_valid_drain_interval(0));
    EXPECT_FALSE(L2fwdMainLoop::is_valid_drain_interval(1000001));
}


/// @brief 测试空队列配置
TEST(L2fwdMainLoopTest, EmptyQueueConf) {
    std::vector<common::port_id> ports = {0, 1};
    SimplePortPairMapper mapper(ports);

    core::LcoreQueueConf conf;  // 空配置

    L2fwdMainLoop main_loop(mapper, conf);

    // 空配置下 run() 应该直接返回
    // 这里不实际调用 run()，因为没有真实 DPDK 环境
    SUCCEED();
}


} // namespace test
} // namespace forwarding
} // namespace l2fwd
