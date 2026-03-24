/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include <core/lcore_queue_conf.hpp>

#include <gtest/gtest.h>


namespace l2fwd {
namespace core {
namespace test {


// ============================================================================
// LcoreQueueConf 测试
// ============================================================================

/// @brief 测试 LcoreQueueConf 默认构造
TEST(LcoreQueueConfTest, DefaultConstructor) {
    LcoreQueueConf conf;

    EXPECT_EQ(conf.get_port_count(), static_cast<uint16_t>(0));
    EXPECT_TRUE(conf.rx_port_list.empty());
    EXPECT_FALSE(conf.is_full());
}


/// @brief 测试添加端口
TEST(LcoreQueueConfTest, AddPort) {
    LcoreQueueConf conf;

    auto result1 = conf.add_port(0);
    ASSERT_TRUE(result1.is_ok());
    EXPECT_EQ(conf.get_port_count(), static_cast<uint16_t>(1));
    EXPECT_EQ(conf.get_port(0), static_cast<common::port_id>(0));

    auto result2 = conf.add_port(1);
    ASSERT_TRUE(result2.is_ok());
    EXPECT_EQ(conf.get_port_count(), static_cast<uint16_t>(2));
    EXPECT_EQ(conf.get_port(0), static_cast<common::port_id>(0));
    EXPECT_EQ(conf.get_port(1), static_cast<common::port_id>(1));
}


/// @brief 测试添加端口超出限制
TEST(LcoreQueueConfTest, AddPortOverflow) {
    LcoreQueueConf conf;

    // 添加 MAX_RX_QUEUE_PER_LCORE 个端口
    for (uint16_t i = 0; i < MAX_RX_QUEUE_PER_LCORE; ++i) {
        auto result = conf.add_port(i);
        ASSERT_TRUE(result.is_ok());
    }

    EXPECT_TRUE(conf.is_full());

    // 尝试添加第 MAX_RX_QUEUE_PER_LCORE + 1 个端口
    auto result = conf.add_port(MAX_RX_QUEUE_PER_LCORE);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), LcoreQueueConfError::queue_full);
}


/// @brief 测试获取端口
TEST(LcoreQueueConfTest, GetPort) {
    LcoreQueueConf conf;

    conf.add_port(5);
    conf.add_port(10);

    EXPECT_EQ(conf.get_port(0), static_cast<common::port_id>(5));
    EXPECT_EQ(conf.get_port(1), static_cast<common::port_id>(10));
}


/// @brief 测试获取端口越界
TEST(LcoreQueueConfTest, GetPortOutOfRange) {
    LcoreQueueConf conf;

    conf.add_port(0);

    // get_port 现在返回 INVALID_PORT_ID 而不是抛出异常
    EXPECT_EQ(conf.get_port(1), common::INVALID_PORT_ID);
    EXPECT_EQ(conf.get_port(100), common::INVALID_PORT_ID);
}


/// @brief 测试清空端口列表
TEST(LcoreQueueConfTest, Clear) {
    LcoreQueueConf conf;

    conf.add_port(0);
    conf.add_port(1);
    conf.add_port(2);

    EXPECT_EQ(conf.get_port_count(), static_cast<uint16_t>(3));

    conf.clear();

    EXPECT_EQ(conf.get_port_count(), static_cast<uint16_t>(0));
    EXPECT_TRUE(conf.rx_port_list.empty());
    EXPECT_FALSE(conf.is_full());
}


/// @brief 测试队列是否已满
TEST(LcoreQueueConfTest, IsFull) {
    LcoreQueueConf conf;

    EXPECT_FALSE(conf.is_full());

    for (uint16_t i = 0; i < MAX_RX_QUEUE_PER_LCORE - 1; ++i) {
        conf.add_port(i);
        EXPECT_FALSE(conf.is_full());
    }

    conf.add_port(MAX_RX_QUEUE_PER_LCORE - 1);
    EXPECT_TRUE(conf.is_full());
}


/// @brief 测试是否包含指定端口
TEST(LcoreQueueConfTest, ContainsPort) {
    LcoreQueueConf conf;

    EXPECT_FALSE(conf.contains_port(0));
    EXPECT_FALSE(conf.contains_port(5));

    conf.add_port(0);
    conf.add_port(5);
    conf.add_port(10);

    EXPECT_TRUE(conf.contains_port(0));
    EXPECT_TRUE(conf.contains_port(5));
    EXPECT_TRUE(conf.contains_port(10));
    EXPECT_FALSE(conf.contains_port(3));
}


// ============================================================================
// LcoreQueueManager 测试
// ============================================================================

/// @brief 辅助宏：创建 LcoreQueueManager 实例
#define CREATE_LCORE_QUEUE_MANAGER(var_name) \
    alignas(l2fwd::core::LcoreQueueManager) unsigned char var_name##_storage[sizeof(l2fwd::core::LcoreQueueManager)]; \
    l2fwd::core::LcoreQueueManager& var_name = *reinterpret_cast<l2fwd::core::LcoreQueueManager*>(var_name##_storage); \
    { auto _create_result = l2fwd::core::LcoreQueueManager::create(var_name); ASSERT_TRUE(_create_result.is_ok()); }


/// @brief 测试 LcoreQueueManager 构造
TEST(LcoreQueueManagerTest, Constructor) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    EXPECT_EQ(manager.get_queues_per_lcore(),
              static_cast<uint16_t>(DEFAULT_RX_QUEUE_PER_LCORE));
    EXPECT_EQ(manager.get_configured_lcore_count(),
              static_cast<uint16_t>(0));
}


/// @brief 测试设置每 lcore 队列数
TEST(LcoreQueueManagerTest, SetQueuesPerLcore) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    auto result1 = manager.set_queues_per_lcore(2);
    ASSERT_TRUE(result1.is_ok());
    EXPECT_EQ(manager.get_queues_per_lcore(), static_cast<uint16_t>(2));

    auto result2 = manager.set_queues_per_lcore(8);
    ASSERT_TRUE(result2.is_ok());
    EXPECT_EQ(manager.get_queues_per_lcore(), static_cast<uint16_t>(8));
}


/// @brief 测试设置无效队列数
TEST(LcoreQueueManagerTest, SetQueuesPerLcoreInvalid) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    auto result1 = manager.set_queues_per_lcore(0);
    EXPECT_TRUE(result1.is_err());
    EXPECT_EQ(result1.unwrap_err(), LcoreQueueConfError::invalid_queues_per_lcore);

    auto result2 = manager.set_queues_per_lcore(MAX_RX_QUEUE_PER_LCORE + 1);
    EXPECT_TRUE(result2.is_err());
    EXPECT_EQ(result2.unwrap_err(), LcoreQueueConfError::invalid_queues_per_lcore);
}


/// @brief 测试分配端口到 lcore（轮询方式）
TEST(LcoreQueueManagerTest, AssignPortsRoundRobin) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    auto set_result = manager.set_queues_per_lcore(1);
    ASSERT_TRUE(set_result.is_ok());

    std::vector<common::port_id> ports = {0, 1, 2, 3};
    uint16_t assigned = manager.assign_ports(ports);

    EXPECT_EQ(assigned, static_cast<uint16_t>(4));

    // 验证每个 lcore 分配一个端口
    EXPECT_TRUE(manager.is_lcore_configured(0));
    EXPECT_TRUE(manager.is_lcore_configured(1));
    EXPECT_TRUE(manager.is_lcore_configured(2));
    EXPECT_TRUE(manager.is_lcore_configured(3));

    const LcoreQueueConf* conf0 = manager.get_lcore_conf(0);
    ASSERT_NE(conf0, nullptr);
    EXPECT_EQ(conf0->get_port_count(), static_cast<uint16_t>(1));
    EXPECT_EQ(conf0->get_port(0), static_cast<common::port_id>(0));

    const LcoreQueueConf* conf1 = manager.get_lcore_conf(1);
    ASSERT_NE(conf1, nullptr);
    EXPECT_EQ(conf1->get_port_count(), static_cast<uint16_t>(1));
    EXPECT_EQ(conf1->get_port(0), static_cast<common::port_id>(1));

    const LcoreQueueConf* conf2 = manager.get_lcore_conf(2);
    ASSERT_NE(conf2, nullptr);
    EXPECT_EQ(conf2->get_port_count(), static_cast<uint16_t>(1));
    EXPECT_EQ(conf2->get_port(0), static_cast<common::port_id>(2));

    const LcoreQueueConf* conf3 = manager.get_lcore_conf(3);
    ASSERT_NE(conf3, nullptr);
    EXPECT_EQ(conf3->get_port_count(), static_cast<uint16_t>(1));
    EXPECT_EQ(conf3->get_port(0), static_cast<common::port_id>(3));
}


/// @brief 测试分配端口（每个 lcore 多个队列）
TEST(LcoreQueueManagerTest, AssignPortsMultipleQueues) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    auto set_result = manager.set_queues_per_lcore(2);
    ASSERT_TRUE(set_result.is_ok());

    std::vector<common::port_id> ports = {0, 1, 2, 3, 4};
    uint16_t assigned = manager.assign_ports(ports);

    EXPECT_EQ(assigned, static_cast<uint16_t>(5));

    // lcore 0 应该有端口 0 和 1
    const LcoreQueueConf* conf0 = manager.get_lcore_conf(0);
    ASSERT_NE(conf0, nullptr);
    EXPECT_EQ(conf0->get_port_count(), static_cast<uint16_t>(2));
    EXPECT_EQ(conf0->get_port(0), static_cast<common::port_id>(0));
    EXPECT_EQ(conf0->get_port(1), static_cast<common::port_id>(1));

    // lcore 1 应该有端口 2 和 3
    const LcoreQueueConf* conf1 = manager.get_lcore_conf(1);
    ASSERT_NE(conf1, nullptr);
    EXPECT_EQ(conf1->get_port_count(), static_cast<uint16_t>(2));
    EXPECT_EQ(conf1->get_port(0), static_cast<common::port_id>(2));
    EXPECT_EQ(conf1->get_port(1), static_cast<common::port_id>(3));

    // lcore 2 应该有端口 4
    const LcoreQueueConf* conf2 = manager.get_lcore_conf(2);
    ASSERT_NE(conf2, nullptr);
    EXPECT_EQ(conf2->get_port_count(), static_cast<uint16_t>(1));
    EXPECT_EQ(conf2->get_port(0), static_cast<common::port_id>(4));
}


/// @brief 测试分配空端口列表
TEST(LcoreQueueManagerTest, AssignEmptyPorts) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    std::vector<common::port_id> ports;
    uint16_t assigned = manager.assign_ports(ports);

    EXPECT_EQ(assigned, static_cast<uint16_t>(0));
    EXPECT_EQ(manager.get_configured_lcore_count(),
              static_cast<uint16_t>(0));
}


/// @brief 测试清空配置
TEST(LcoreQueueManagerTest, Clear) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    auto set_result = manager.set_queues_per_lcore(1);
    ASSERT_TRUE(set_result.is_ok());

    std::vector<common::port_id> ports = {0, 1, 2};
    manager.assign_ports(ports);

    EXPECT_EQ(manager.get_configured_lcore_count(),
              static_cast<uint16_t>(3));

    manager.clear();

    EXPECT_EQ(manager.get_configured_lcore_count(),
              static_cast<uint16_t>(0));
    EXPECT_FALSE(manager.is_lcore_configured(0));
    EXPECT_FALSE(manager.is_lcore_configured(1));
    EXPECT_FALSE(manager.is_lcore_configured(2));
}


/// @brief 测试获取 lcore 配置
TEST(LcoreQueueManagerTest, GetLcoreConf) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    std::vector<common::port_id> ports = {0};
    manager.assign_ports(ports);

    const LcoreQueueConf* conf = manager.get_lcore_conf(0);
    ASSERT_NE(conf, nullptr);
    EXPECT_EQ(conf->get_port_count(), static_cast<uint16_t>(1));
    EXPECT_EQ(conf->get_port(0), static_cast<common::port_id>(0));
}


/// @brief 测试获取无效 lcore 配置
TEST(LcoreQueueManagerTest, GetInvalidLcoreConf) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    // 现在返回 nullptr 而不是抛出异常
    const LcoreQueueConf* conf = manager.get_lcore_conf(1000);
    EXPECT_EQ(conf, nullptr);
}


/// @brief 测试获取已配置的 lcore 列表
TEST(LcoreQueueManagerTest, GetConfiguredLcores) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    auto set_result = manager.set_queues_per_lcore(1);
    ASSERT_TRUE(set_result.is_ok());

    std::vector<common::port_id> ports = {0, 1, 2};
    manager.assign_ports(ports);

    std::vector<common::lcore_id> lcores = manager.get_configured_lcores();

    EXPECT_EQ(lcores.size(), static_cast<std::size_t>(3));
    EXPECT_EQ(lcores[0], static_cast<common::lcore_id>(0));
    EXPECT_EQ(lcores[1], static_cast<common::lcore_id>(1));
    EXPECT_EQ(lcores[2], static_cast<common::lcore_id>(2));
}


/// @brief 测试检查 lcore 是否已配置
TEST(LcoreQueueManagerTest, IsLcoreConfigured) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    EXPECT_FALSE(manager.is_lcore_configured(0));
    EXPECT_FALSE(manager.is_lcore_configured(1));

    std::vector<common::port_id> ports = {0, 1};
    manager.assign_ports(ports);

    EXPECT_TRUE(manager.is_lcore_configured(0));
    EXPECT_TRUE(manager.is_lcore_configured(1));
    EXPECT_FALSE(manager.is_lcore_configured(2));
}


/// @brief 测试检查无效 lcore
TEST(LcoreQueueManagerTest, IsInvalidLcoreConfigured) {
    CREATE_LCORE_QUEUE_MANAGER(manager);

    EXPECT_FALSE(manager.is_lcore_configured(1000));
}


/// @brief 测试 lcore ID 有效性检查
TEST(LcoreQueueManagerTest, IsValidLcoreId) {
    EXPECT_TRUE(LcoreQueueManager::is_valid_lcore_id(0));
    EXPECT_TRUE(LcoreQueueManager::is_valid_lcore_id(1));
    EXPECT_TRUE(LcoreQueueManager::is_valid_lcore_id(255));
    EXPECT_FALSE(LcoreQueueManager::is_valid_lcore_id(256));
    EXPECT_FALSE(LcoreQueueManager::is_valid_lcore_id(1000));
}


} // namespace test
} // namespace core
} // namespace l2fwd
