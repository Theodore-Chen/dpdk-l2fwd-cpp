/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include <core/port_pair_mapper.hpp>

#include <gtest/gtest.h>


namespace l2fwd {
namespace core {
namespace test {


// ============================================================================
// 测试辅助宏
// ============================================================================

/// @brief 辅助宏：创建 PortPairMapper 实例
#define CREATE_PORT_PAIR_MAPPER(var_name) \
    alignas(l2fwd::core::PortPairMapper) unsigned char var_name##_storage[sizeof(l2fwd::core::PortPairMapper)]; \
    l2fwd::core::PortPairMapper& var_name = *reinterpret_cast<l2fwd::core::PortPairMapper*>(var_name##_storage); \
    { auto _create_result = l2fwd::core::PortPairMapper::create(var_name); ASSERT_TRUE(_create_result.is_ok()); }


// ============================================================================
// 构造和析构测试
// ============================================================================

/// @brief 测试默认构造函数
TEST(PortPairMapperTest, DefaultConstructor) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    EXPECT_EQ(mapper.get_port_count(), 0);
    EXPECT_FALSE(mapper.has_mapping(0));
    EXPECT_EQ(mapper.get_dst_port(0), common::INVALID_PORT_ID);
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试工厂方法创建
TEST(PortPairMapperTest, FactoryCreate) {
    alignas(PortPairMapper) unsigned char storage[sizeof(PortPairMapper)];
    PortPairMapper& mapper = *reinterpret_cast<PortPairMapper*>(storage);

    auto result = PortPairMapper::create(mapper);
    EXPECT_TRUE(result.is_ok());

    EXPECT_EQ(mapper.get_port_count(), 0);
    EXPECT_FALSE(mapper.has_mapping(0));
}


// ============================================================================
// 默认配置测试
// ============================================================================

/// @brief 测试两个端口的默认映射（偶数）
TEST(PortPairMapperTest, ConfigureDefaultTwoPorts) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0, 1};
    auto result = mapper.configure_default(ports);
    ASSERT_TRUE(result.is_ok());

    EXPECT_EQ(mapper.get_port_count(), 2);
    EXPECT_TRUE(mapper.has_mapping(0));
    EXPECT_TRUE(mapper.has_mapping(1));

    // 验证映射: port0 ↔ port1
    EXPECT_EQ(mapper.get_dst_port(0), 1);
    EXPECT_EQ(mapper.get_dst_port(1), 0);
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试四个端口的默认映射
TEST(PortPairMapperTest, ConfigureDefaultFourPorts) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0, 1, 2, 3};
    auto result = mapper.configure_default(ports);
    ASSERT_TRUE(result.is_ok());

    EXPECT_EQ(mapper.get_port_count(), 4);

    // 验证映射: port0 ↔ port1, port2 ↔ port3
    EXPECT_EQ(mapper.get_dst_port(0), 1);
    EXPECT_EQ(mapper.get_dst_port(1), 0);
    EXPECT_EQ(mapper.get_dst_port(2), 3);
    EXPECT_EQ(mapper.get_dst_port(3), 2);
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试六个端口的默认映射
TEST(PortPairMapperTest, ConfigureDefaultSixPorts) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0, 1, 2, 3, 4, 5};
    auto result = mapper.configure_default(ports);
    ASSERT_TRUE(result.is_ok());

    EXPECT_EQ(mapper.get_port_count(), 6);

    // 验证映射: port0 ↔ port1, port2 ↔ port3, port4 ↔ port5
    EXPECT_EQ(mapper.get_dst_port(0), 1);
    EXPECT_EQ(mapper.get_dst_port(1), 0);
    EXPECT_EQ(mapper.get_dst_port(2), 3);
    EXPECT_EQ(mapper.get_dst_port(3), 2);
    EXPECT_EQ(mapper.get_dst_port(4), 5);
    EXPECT_EQ(mapper.get_dst_port(5), 4);
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试奇数个端口的默认映射
TEST(PortPairMapperTest, ConfigureDefaultOddPorts) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0, 1, 2};
    auto result = mapper.configure_default(ports);
    ASSERT_TRUE(result.is_ok());

    EXPECT_EQ(mapper.get_port_count(), 3);

    // 验证映射: port0 ↔ port1, port2 ↔ port2（最后一个奇数端口自映射）
    // 使用自映射来保证双向映射一致性（比原始 l2fwd 更好的设计）
    EXPECT_EQ(mapper.get_dst_port(0), 1);
    EXPECT_EQ(mapper.get_dst_port(1), 0);
    EXPECT_EQ(mapper.get_dst_port(2), 2);
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试单个端口的默认映射
TEST(PortPairMapperTest, ConfigureDefaultSinglePort) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0};
    auto result = mapper.configure_default(ports);
    ASSERT_TRUE(result.is_ok());

    EXPECT_EQ(mapper.get_port_count(), 1);

    // 单个端口映射到自身
    EXPECT_EQ(mapper.get_dst_port(0), 0);
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试非连续端口 ID 的默认映射
TEST(PortPairMapperTest, ConfigureDefaultNonContiguousPorts) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0, 2, 4, 6};
    auto result = mapper.configure_default(ports);
    ASSERT_TRUE(result.is_ok());

    EXPECT_EQ(mapper.get_port_count(), 4);

    // 验证映射: port0 ↔ port2, port4 ↔ port6
    EXPECT_EQ(mapper.get_dst_port(0), 2);
    EXPECT_EQ(mapper.get_dst_port(2), 0);
    EXPECT_EQ(mapper.get_dst_port(4), 6);
    EXPECT_EQ(mapper.get_dst_port(6), 4);
    EXPECT_TRUE(mapper.validate());
}


// ============================================================================
// 错误测试
// ============================================================================

/// @brief 测试空端口列表返回错误
TEST(PortPairMapperTest, ConfigureDefaultEmptyPorts) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports;
    auto result = mapper.configure_default(ports);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), PortPairMapperError::empty_port_list);
}


/// @brief 测试无效端口 ID 返回错误
TEST(PortPairMapperTest, ConfigureDefaultInvalidPortId) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0, 1, common::MAX_PORTS};
    auto result = mapper.configure_default(ports);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), PortPairMapperError::port_id_exceeds_max);
}


/// @brief 测试端口 ID 超出范围返回错误
TEST(PortPairMapperTest, ConfigureDefaultPortIdExceedsMax) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0, 1, 100};
    auto result = mapper.configure_default(ports);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), PortPairMapperError::port_id_exceeds_max);
}


/// @brief 测试 INVALID_PORT_ID 返回错误
TEST(PortPairMapperTest, ConfigureDefaultInvalidPortIdConstant) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0, 1, common::INVALID_PORT_ID};
    // INVALID_PORT_ID 等于 MAX_PORTS，应该返回 port_id_exceeds_max
    auto result = mapper.configure_default(ports);
    EXPECT_TRUE(result.is_err());
}


// ============================================================================
// 查询方法测试
// ============================================================================

/// @brief 测试未配置端口的查询
TEST(PortPairMapperTest, GetDstPortUnconfigured) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    // 未配置任何端口
    EXPECT_EQ(mapper.get_dst_port(0), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(1), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(2), common::INVALID_PORT_ID);
}


/// @brief 测试配置后未配置端口的查询
TEST(PortPairMapperTest, GetDstPortPartiallyConfigured) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0, 1};
    auto result = mapper.configure_default(ports);
    ASSERT_TRUE(result.is_ok());

    // 配置的端口
    EXPECT_EQ(mapper.get_dst_port(0), 1);
    EXPECT_EQ(mapper.get_dst_port(1), 0);

    // 未配置的端口
    EXPECT_EQ(mapper.get_dst_port(2), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(3), common::INVALID_PORT_ID);
}


/// @brief 测试超出范围端口 ID 的查询
TEST(PortPairMapperTest, GetDstPortOutOfRange) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    auto result = mapper.configure_default({0, 1});
    ASSERT_TRUE(result.is_ok());

    // 超出范围的端口 ID
    EXPECT_EQ(mapper.get_dst_port(common::MAX_PORTS), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(common::MAX_PORTS + 1), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(common::INVALID_PORT_ID), common::INVALID_PORT_ID);
}


/// @brief 测试 has_mapping 方法
TEST(PortPairMapperTest, HasMapping) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    // 未配置时
    EXPECT_FALSE(mapper.has_mapping(0));
    EXPECT_FALSE(mapper.has_mapping(1));

    // 配置后
    auto result = mapper.configure_default({0, 1, 2, 3});
    ASSERT_TRUE(result.is_ok());

    EXPECT_TRUE(mapper.has_mapping(0));
    EXPECT_TRUE(mapper.has_mapping(1));
    EXPECT_TRUE(mapper.has_mapping(2));
    EXPECT_TRUE(mapper.has_mapping(3));
    EXPECT_FALSE(mapper.has_mapping(4));
    EXPECT_FALSE(mapper.has_mapping(5));
}


/// @brief 测试 has_mapping 超出范围
TEST(PortPairMapperTest, HasMappingOutOfRange) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    auto result = mapper.configure_default({0, 1});
    ASSERT_TRUE(result.is_ok());

    EXPECT_FALSE(mapper.has_mapping(common::MAX_PORTS));
    EXPECT_FALSE(mapper.has_mapping(common::INVALID_PORT_ID));
}


/// @brief 测试 get_port_count 方法
TEST(PortPairMapperTest, GetPortCount) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    EXPECT_EQ(mapper.get_port_count(), 0);

    auto result1 = mapper.configure_default({0, 1});
    ASSERT_TRUE(result1.is_ok());
    EXPECT_EQ(mapper.get_port_count(), 2);

    auto result2 = mapper.configure_default({0, 1, 2, 3});
    ASSERT_TRUE(result2.is_ok());
    EXPECT_EQ(mapper.get_port_count(), 4);

    mapper.clear();
    EXPECT_EQ(mapper.get_port_count(), 0);
}


// ============================================================================
// 清除方法测试
// ============================================================================

/// @brief 测试 clear 方法
TEST(PortPairMapperTest, Clear) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    auto result = mapper.configure_default({0, 1, 2, 3});
    ASSERT_TRUE(result.is_ok());

    EXPECT_EQ(mapper.get_port_count(), 4);
    EXPECT_TRUE(mapper.has_mapping(0));
    EXPECT_EQ(mapper.get_dst_port(0), 1);

    mapper.clear();

    EXPECT_EQ(mapper.get_port_count(), 0);
    EXPECT_FALSE(mapper.has_mapping(0));
    EXPECT_EQ(mapper.get_dst_port(0), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(1), common::INVALID_PORT_ID);
}


/// @brief 测试清除空映射器
TEST(PortPairMapperTest, ClearEmpty) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    EXPECT_EQ(mapper.get_port_count(), 0);

    mapper.clear();

    EXPECT_EQ(mapper.get_port_count(), 0);
}


// ============================================================================
// 验证方法测试
// ============================================================================

/// @brief 测试有效配置的验证
TEST(PortPairMapperTest, ValidateValidConfig) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    auto result1 = mapper.configure_default({0, 1});
    ASSERT_TRUE(result1.is_ok());
    EXPECT_TRUE(mapper.validate());

    auto result2 = mapper.configure_default({0, 1, 2, 3});
    ASSERT_TRUE(result2.is_ok());
    EXPECT_TRUE(mapper.validate());

    auto result3 = mapper.configure_default({0, 1, 2});
    ASSERT_TRUE(result3.is_ok());
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试空配置的验证
TEST(PortPairMapperTest, ValidateEmptyConfig) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试清除后配置的验证
TEST(PortPairMapperTest, ValidateAfterClear) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    auto result = mapper.configure_default({0, 1});
    ASSERT_TRUE(result.is_ok());
    mapper.clear();

    EXPECT_TRUE(mapper.validate());
}


// ============================================================================
// 性能测试（O(1) 查找验证）
// ============================================================================

/// @brief 测试 O(1) 查找性能
TEST(PortPairMapperTest, O1LookupPerformance) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    // 配置所有可能的端口
    std::vector<common::port_id> ports;
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        ports.push_back(i);
    }
    auto result = mapper.configure_default(ports);
    ASSERT_TRUE(result.is_ok());

    // 快速查找验证（不应有明显延迟）
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        common::port_id dst = mapper.get_dst_port(i);
        EXPECT_NE(dst, common::INVALID_PORT_ID);
    }
}


// ============================================================================
// 边界条件测试
// ============================================================================

/// @brief 测试最大端口数量配置
TEST(PortPairMapperTest, MaxPortsConfiguration) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports;
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        ports.push_back(i);
    }

    auto result = mapper.configure_default(ports);
    EXPECT_TRUE(result.is_ok());
    EXPECT_EQ(mapper.get_port_count(), common::MAX_PORTS);
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试端口 ID 为 0 的配置
TEST(PortPairMapperTest, ZeroPortIdConfiguration) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    auto result = mapper.configure_default({0});
    ASSERT_TRUE(result.is_ok());

    EXPECT_EQ(mapper.get_dst_port(0), 0);
}


/// @brief 测试连续重新配置
TEST(PortPairMapperTest, RepeatedReconfiguration) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    auto result1 = mapper.configure_default({0, 1});
    ASSERT_TRUE(result1.is_ok());
    EXPECT_EQ(mapper.get_dst_port(0), 1);
    EXPECT_EQ(mapper.get_dst_port(1), 0);

    auto result2 = mapper.configure_default({2, 3});
    ASSERT_TRUE(result2.is_ok());
    EXPECT_EQ(mapper.get_dst_port(0), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(1), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(2), 3);
    EXPECT_EQ(mapper.get_dst_port(3), 2);

    auto result3 = mapper.configure_default({0, 1, 2, 3, 4});
    ASSERT_TRUE(result3.is_ok());
    EXPECT_EQ(mapper.get_port_count(), 5);
    EXPECT_TRUE(mapper.validate());
}


// ============================================================================
// 双向映射一致性测试
// ============================================================================

/// @brief 测试双向映射一致性
TEST(PortPairMapperTest, BidirectionalMappingConsistency) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0, 1, 2, 3};
    auto result = mapper.configure_default(ports);
    ASSERT_TRUE(result.is_ok());

    // 验证双向映射
    for (const auto& port : ports) {
        common::port_id dst = mapper.get_dst_port(port);
        common::port_id reverse_dst = mapper.get_dst_port(dst);
        EXPECT_EQ(reverse_dst, port);
    }
}


/// @brief 测试奇数端口的双向映射一致性
TEST(PortPairMapperTest, BidirectionalMappingOddPorts) {
    CREATE_PORT_PAIR_MAPPER(mapper);

    std::vector<common::port_id> ports = {0, 1, 2};
    auto result = mapper.configure_default(ports);
    ASSERT_TRUE(result.is_ok());

    // port0 ↔ port1 是双向的
    EXPECT_EQ(mapper.get_dst_port(0), 1);
    EXPECT_EQ(mapper.get_dst_port(1), 0);

    // port2 → port2 自映射（保证双向一致性的设计）
    EXPECT_EQ(mapper.get_dst_port(2), 2);
}


} // namespace test
} // namespace core
} // namespace l2fwd
