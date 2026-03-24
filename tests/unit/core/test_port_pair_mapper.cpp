/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include <core/port_pair_mapper.hpp>

#include <gtest/gtest.h>


namespace l2fwd {
namespace core {
namespace test {


// ============================================================================
// 构造和析构测试
// ============================================================================

/// @brief 测试默认构造函数
TEST(PortPairMapperTest, DefaultConstructor) {
    PortPairMapper mapper;

    EXPECT_EQ(mapper.get_port_count(), 0);
    EXPECT_FALSE(mapper.has_mapping(0));
    EXPECT_EQ(mapper.get_dst_port(0), common::INVALID_PORT_ID);
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试析构函数
TEST(PortPairMapperTest, Destructor) {
    // 测试析构不抛出异常
    PortPairMapper* mapper = new PortPairMapper();
    delete mapper;

    // 测试作用域析构
    {
        PortPairMapper scoped_mapper;
        scoped_mapper.configure_default({0, 1});
    }
}


// ============================================================================
// 默认配置测试
// ============================================================================

/// @brief 测试两个端口的默认映射（偶数）
TEST(PortPairMapperTest, ConfigureDefaultTwoPorts) {
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0, 1};
    mapper.configure_default(ports);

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
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0, 1, 2, 3};
    mapper.configure_default(ports);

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
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0, 1, 2, 3, 4, 5};
    mapper.configure_default(ports);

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
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0, 1, 2};
    mapper.configure_default(ports);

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
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0};
    mapper.configure_default(ports);

    EXPECT_EQ(mapper.get_port_count(), 1);

    // 单个端口映射到自身
    EXPECT_EQ(mapper.get_dst_port(0), 0);
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试非连续端口 ID 的默认映射
TEST(PortPairMapperTest, ConfigureDefaultNonContiguousPorts) {
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0, 2, 4, 6};
    mapper.configure_default(ports);

    EXPECT_EQ(mapper.get_port_count(), 4);

    // 验证映射: port0 ↔ port2, port4 ↔ port6
    EXPECT_EQ(mapper.get_dst_port(0), 2);
    EXPECT_EQ(mapper.get_dst_port(2), 0);
    EXPECT_EQ(mapper.get_dst_port(4), 6);
    EXPECT_EQ(mapper.get_dst_port(6), 4);
    EXPECT_TRUE(mapper.validate());
}


// ============================================================================
// 异常测试
// ============================================================================

/// @brief 测试空端口列表抛出异常
TEST(PortPairMapperTest, ConfigureDefaultEmptyPorts) {
    PortPairMapper mapper;

    std::vector<common::port_id> ports;
    EXPECT_THROW(
        mapper.configure_default(ports),
        l2fwd::core::PortPairMapperException
    );
}


/// @brief 测试无效端口 ID 抛出异常
TEST(PortPairMapperTest, ConfigureDefaultInvalidPortId) {
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0, 1, common::MAX_PORTS};
    EXPECT_THROW(
        mapper.configure_default(ports),
        l2fwd::core::PortPairMapperException
    );
}


/// @brief 测试端口 ID 超出范围抛出异常
TEST(PortPairMapperTest, ConfigureDefaultPortIdExceedsMax) {
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0, 1, 100};
    EXPECT_THROW(
        mapper.configure_default(ports),
        l2fwd::core::PortPairMapperException
    );
}


/// @brief 测试 INVALID_PORT_ID 抛出异常
TEST(PortPairMapperTest, ConfigureDefaultInvalidPortIdConstant) {
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0, 1, common::INVALID_PORT_ID};
    EXPECT_THROW(
        mapper.configure_default(ports),
        l2fwd::core::PortPairMapperException
    );
}


// ============================================================================
// 查询方法测试
// ============================================================================

/// @brief 测试未配置端口的查询
TEST(PortPairMapperTest, GetDstPortUnconfigured) {
    PortPairMapper mapper;

    // 未配置任何端口
    EXPECT_EQ(mapper.get_dst_port(0), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(1), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(2), common::INVALID_PORT_ID);
}


/// @brief 测试配置后未配置端口的查询
TEST(PortPairMapperTest, GetDstPortPartiallyConfigured) {
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0, 1};
    mapper.configure_default(ports);

    // 配置的端口
    EXPECT_EQ(mapper.get_dst_port(0), 1);
    EXPECT_EQ(mapper.get_dst_port(1), 0);

    // 未配置的端口
    EXPECT_EQ(mapper.get_dst_port(2), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(3), common::INVALID_PORT_ID);
}


/// @brief 测试超出范围端口 ID 的查询
TEST(PortPairMapperTest, GetDstPortOutOfRange) {
    PortPairMapper mapper;

    mapper.configure_default({0, 1});

    // 超出范围的端口 ID
    EXPECT_EQ(mapper.get_dst_port(common::MAX_PORTS), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(common::MAX_PORTS + 1), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(common::INVALID_PORT_ID), common::INVALID_PORT_ID);
}


/// @brief 测试 has_mapping 方法
TEST(PortPairMapperTest, HasMapping) {
    PortPairMapper mapper;

    // 未配置时
    EXPECT_FALSE(mapper.has_mapping(0));
    EXPECT_FALSE(mapper.has_mapping(1));

    // 配置后
    mapper.configure_default({0, 1, 2, 3});

    EXPECT_TRUE(mapper.has_mapping(0));
    EXPECT_TRUE(mapper.has_mapping(1));
    EXPECT_TRUE(mapper.has_mapping(2));
    EXPECT_TRUE(mapper.has_mapping(3));
    EXPECT_FALSE(mapper.has_mapping(4));
    EXPECT_FALSE(mapper.has_mapping(5));
}


/// @brief 测试 has_mapping 超出范围
TEST(PortPairMapperTest, HasMappingOutOfRange) {
    PortPairMapper mapper;

    mapper.configure_default({0, 1});

    EXPECT_FALSE(mapper.has_mapping(common::MAX_PORTS));
    EXPECT_FALSE(mapper.has_mapping(common::INVALID_PORT_ID));
}


/// @brief 测试 get_port_count 方法
TEST(PortPairMapperTest, GetPortCount) {
    PortPairMapper mapper;

    EXPECT_EQ(mapper.get_port_count(), 0);

    mapper.configure_default({0, 1});
    EXPECT_EQ(mapper.get_port_count(), 2);

    mapper.configure_default({0, 1, 2, 3});
    EXPECT_EQ(mapper.get_port_count(), 4);

    mapper.clear();
    EXPECT_EQ(mapper.get_port_count(), 0);
}


// ============================================================================
// 清除方法测试
// ============================================================================

/// @brief 测试 clear 方法
TEST(PortPairMapperTest, Clear) {
    PortPairMapper mapper;

    mapper.configure_default({0, 1, 2, 3});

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
    PortPairMapper mapper;

    EXPECT_EQ(mapper.get_port_count(), 0);

    mapper.clear();

    EXPECT_EQ(mapper.get_port_count(), 0);
}


// ============================================================================
// 验证方法测试
// ============================================================================

/// @brief 测试有效配置的验证
TEST(PortPairMapperTest, ValidateValidConfig) {
    PortPairMapper mapper;

    mapper.configure_default({0, 1});
    EXPECT_TRUE(mapper.validate());

    mapper.configure_default({0, 1, 2, 3});
    EXPECT_TRUE(mapper.validate());

    mapper.configure_default({0, 1, 2});
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试空配置的验证
TEST(PortPairMapperTest, ValidateEmptyConfig) {
    PortPairMapper mapper;

    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试清除后配置的验证
TEST(PortPairMapperTest, ValidateAfterClear) {
    PortPairMapper mapper;

    mapper.configure_default({0, 1});
    mapper.clear();

    EXPECT_TRUE(mapper.validate());
}


// ============================================================================
// 性能测试（O(1) 查找验证）
// ============================================================================

/// @brief 测试 O(1) 查找性能
TEST(PortPairMapperTest, O1LookupPerformance) {
    PortPairMapper mapper;

    // 配置所有可能的端口
    std::vector<common::port_id> ports;
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        ports.push_back(i);
    }
    mapper.configure_default(ports);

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
    PortPairMapper mapper;

    std::vector<common::port_id> ports;
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        ports.push_back(i);
    }

    EXPECT_NO_THROW(mapper.configure_default(ports));
    EXPECT_EQ(mapper.get_port_count(), common::MAX_PORTS);
    EXPECT_TRUE(mapper.validate());
}


/// @brief 测试端口 ID 为 0 的配置
TEST(PortPairMapperTest, ZeroPortIdConfiguration) {
    PortPairMapper mapper;

    mapper.configure_default({0});

    EXPECT_EQ(mapper.get_dst_port(0), 0);
}


/// @brief 测试连续重新配置
TEST(PortPairMapperTest, RepeatedReconfiguration) {
    PortPairMapper mapper;

    mapper.configure_default({0, 1});
    EXPECT_EQ(mapper.get_dst_port(0), 1);
    EXPECT_EQ(mapper.get_dst_port(1), 0);

    mapper.configure_default({2, 3});
    EXPECT_EQ(mapper.get_dst_port(0), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(1), common::INVALID_PORT_ID);
    EXPECT_EQ(mapper.get_dst_port(2), 3);
    EXPECT_EQ(mapper.get_dst_port(3), 2);

    mapper.configure_default({0, 1, 2, 3, 4});
    EXPECT_EQ(mapper.get_port_count(), 5);
    EXPECT_TRUE(mapper.validate());
}


// ============================================================================
// 双向映射一致性测试
// ============================================================================

/// @brief 测试双向映射一致性
TEST(PortPairMapperTest, BidirectionalMappingConsistency) {
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0, 1, 2, 3};
    mapper.configure_default(ports);

    // 验证双向映射
    for (const auto& port : ports) {
        common::port_id dst = mapper.get_dst_port(port);
        common::port_id reverse_dst = mapper.get_dst_port(dst);
        EXPECT_EQ(reverse_dst, port);
    }
}


/// @brief 测试奇数端口的双向映射一致性
TEST(PortPairMapperTest, BidirectionalMappingOddPorts) {
    PortPairMapper mapper;

    std::vector<common::port_id> ports = {0, 1, 2};
    mapper.configure_default(ports);

    // port0 ↔ port1 是双向的
    EXPECT_EQ(mapper.get_dst_port(0), 1);
    EXPECT_EQ(mapper.get_dst_port(1), 0);

    // port2 → port2 自映射（保证双向一致性的设计）
    EXPECT_EQ(mapper.get_dst_port(2), 2);
}


} // namespace test
} // namespace core
} // namespace l2fwd
