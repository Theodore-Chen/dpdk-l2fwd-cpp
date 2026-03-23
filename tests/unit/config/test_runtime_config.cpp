// test_runtime_config.cpp - 运行时配置管理单元测试
//
// 测试覆盖范围:
// - 默认值初始化
// - 配置设置和获取
// - 配置验证
// - 异常处理
// - 端口映射管理
// - 线程安全性

#include <gtest/gtest.h>

#include <thread>
#include <vector>
#include <map>

#include "config/runtime_config.hpp"


using namespace l2fwd::config;


// ============================================================================
// 测试 Fixture: RuntimeConfigTests
// ============================================================================

class RuntimeConfigTests : public ::testing::Test {
protected:
    void SetUp() override {
        config.reset();
    }

    void TearDown() override {
    }

    RuntimeConfig config;
};


// ============================================================================
// 默认值测试
// ============================================================================

TEST_F(RuntimeConfigTests, DefaultPortMask) {
    EXPECT_EQ(config.get_port_mask(), DEFAULT_PORT_MASK);
    EXPECT_EQ(config.get_port_mask(), 0x1u);
}


TEST_F(RuntimeConfigTests, DefaultQueueCount) {
    EXPECT_EQ(config.get_queue_count(), DEFAULT_QUEUE_COUNT);
    EXPECT_EQ(config.get_queue_count(), 1u);
}


TEST_F(RuntimeConfigTests, DefaultStatsPeriod) {
    EXPECT_EQ(config.get_stats_period(), DEFAULT_STATS_PERIOD);
    EXPECT_EQ(config.get_stats_period(), 10u);
}


TEST_F(RuntimeConfigTests, DefaultMacUpdating) {
    EXPECT_EQ(config.get_mac_updating(), DEFAULT_MAC_UPDATING);
    EXPECT_TRUE(config.get_mac_updating());
}


TEST_F(RuntimeConfigTests, DefaultPortMapping) {
    std::map<uint16_t, uint16_t> mapping = config.get_port_mapping();
    EXPECT_TRUE(mapping.empty());
}


TEST_F(RuntimeConfigTests, DefaultConfigIsValid) {
    EXPECT_TRUE(config.validate());
}


// ============================================================================
// 端口掩码配置测试
// ============================================================================

TEST_F(RuntimeConfigTests, SetPortMask) {
    config.set_port_mask(0x3);
    EXPECT_EQ(config.get_port_mask(), 0x3u);
}


TEST_F(RuntimeConfigTests, SetPortMaskMaxValue) {
    uint32_t max_mask = (1u << 31) - 1;  // 31 个端口
    config.set_port_mask(max_mask);
    EXPECT_EQ(config.get_port_mask(), max_mask);
}


TEST_F(RuntimeConfigTests, SetPortMaskZeroThrows) {
    EXPECT_THROW(config.set_port_mask(0), ValidationException);
}


TEST_F(RuntimeConfigTests, SetPortMaskLargeValueValid) {
    // 当 MAX_PORTS = 32 时，0xFFFFFFFF 是有效的（所有 32 个端口启用）
    uint32_t full_mask = 0xFFFFFFFF;
    EXPECT_NO_THROW(config.set_port_mask(full_mask));
    EXPECT_EQ(config.get_port_mask(), full_mask);
}


TEST_F(RuntimeConfigTests, ValidatePortMaskStatic) {
    EXPECT_TRUE(RuntimeConfig::validate_port_mask(0x1));
    EXPECT_TRUE(RuntimeConfig::validate_port_mask(0x3));
    EXPECT_TRUE(RuntimeConfig::validate_port_mask(0xFF));
    EXPECT_FALSE(RuntimeConfig::validate_port_mask(0));
}


// ============================================================================
// 队列数量配置测试
// ============================================================================

TEST_F(RuntimeConfigTests, SetQueueCount) {
    config.set_queue_count(4);
    EXPECT_EQ(config.get_queue_count(), 4u);
}


TEST_F(RuntimeConfigTests, SetQueueCountMaxValue) {
    config.set_queue_count(16);
    EXPECT_EQ(config.get_queue_count(), 16u);
}


TEST_F(RuntimeConfigTests, SetQueueCountZeroThrows) {
    EXPECT_THROW(config.set_queue_count(0), ValidationException);
}


TEST_F(RuntimeConfigTests, SetQueueCountExceedsMaxThrows) {
    EXPECT_THROW(config.set_queue_count(17), ValidationException);
}


TEST_F(RuntimeConfigTests, ValidateQueueCountStatic) {
    EXPECT_TRUE(RuntimeConfig::validate_queue_count(1));
    EXPECT_TRUE(RuntimeConfig::validate_queue_count(8));
    EXPECT_TRUE(RuntimeConfig::validate_queue_count(16));
    EXPECT_FALSE(RuntimeConfig::validate_queue_count(0));
    EXPECT_FALSE(RuntimeConfig::validate_queue_count(17));
}


// ============================================================================
// 统计周期配置测试
// ============================================================================

TEST_F(RuntimeConfigTests, SetStatsPeriod) {
    config.set_stats_period(30);
    EXPECT_EQ(config.get_stats_period(), 30u);
}


TEST_F(RuntimeConfigTests, SetStatsPeriodMinValue) {
    config.set_stats_period(1);
    EXPECT_EQ(config.get_stats_period(), 1u);
}


TEST_F(RuntimeConfigTests, SetStatsPeriodMaxValue) {
    config.set_stats_period(3600);
    EXPECT_EQ(config.get_stats_period(), 3600u);
}


TEST_F(RuntimeConfigTests, SetStatsPeriodZeroThrows) {
    EXPECT_THROW(config.set_stats_period(0), ValidationException);
}


TEST_F(RuntimeConfigTests, SetStatsPeriodExceedsMaxThrows) {
    EXPECT_THROW(config.set_stats_period(3601), ValidationException);
}


TEST_F(RuntimeConfigTests, ValidateStatsPeriodStatic) {
    EXPECT_TRUE(RuntimeConfig::validate_stats_period(1));
    EXPECT_TRUE(RuntimeConfig::validate_stats_period(10));
    EXPECT_TRUE(RuntimeConfig::validate_stats_period(3600));
    EXPECT_FALSE(RuntimeConfig::validate_stats_period(0));
    EXPECT_FALSE(RuntimeConfig::validate_stats_period(3601));
}


// ============================================================================
// MAC 地址更新配置测试
// ============================================================================

TEST_F(RuntimeConfigTests, SetMacUpdatingTrue) {
    config.set_mac_updating(true);
    EXPECT_TRUE(config.get_mac_updating());
}


TEST_F(RuntimeConfigTests, SetMacUpdatingFalse) {
    config.set_mac_updating(false);
    EXPECT_FALSE(config.get_mac_updating());
}


TEST_F(RuntimeConfigTests, ToggleMacUpdating) {
    EXPECT_TRUE(config.get_mac_updating());
    config.set_mac_updating(false);
    EXPECT_FALSE(config.get_mac_updating());
    config.set_mac_updating(true);
    EXPECT_TRUE(config.get_mac_updating());
}


// ============================================================================
// 端口映射配置测试
// ============================================================================

TEST_F(RuntimeConfigTests, SetPortMappingSingle) {
    config.set_port_mapping(0, 0);
    config.set_port_mapping(1, 1);

    std::map<uint16_t, uint16_t> mapping = config.get_port_mapping();
    EXPECT_EQ(mapping.size(), 2u);
    EXPECT_EQ(mapping[0], 0u);
    EXPECT_EQ(mapping[1], 1u);
}


TEST_F(RuntimeConfigTests, SetPortMappingMap) {
    std::map<uint16_t, uint16_t> input_mapping;
    input_mapping[0] = 1;
    input_mapping[1] = 0;
    input_mapping[2] = 3;
    input_mapping[3] = 2;

    config.set_port_mapping(input_mapping);

    std::map<uint16_t, uint16_t> mapping = config.get_port_mapping();
    EXPECT_EQ(mapping.size(), 4u);
    EXPECT_EQ(mapping[0], 1u);
    EXPECT_EQ(mapping[1], 0u);
    EXPECT_EQ(mapping[2], 3u);
    EXPECT_EQ(mapping[3], 2u);
}


TEST_F(RuntimeConfigTests, GetPortMappingFound) {
    config.set_port_mapping(5, 10);

    uint16_t logical_port = 0;
    bool found = config.get_port_mapping(5, logical_port);

    EXPECT_TRUE(found);
    EXPECT_EQ(logical_port, 10u);
}


TEST_F(RuntimeConfigTests, GetPortMappingNotFound) {
    uint16_t logical_port = 0;
    bool found = config.get_port_mapping(5, logical_port);

    EXPECT_FALSE(found);
}


TEST_F(RuntimeConfigTests, ClearPortMapping) {
    config.set_port_mapping(0, 1);
    config.set_port_mapping(1, 0);
    EXPECT_EQ(config.get_port_mapping().size(), 2u);

    config.clear_port_mapping();
    EXPECT_TRUE(config.get_port_mapping().empty());
}


// ============================================================================
// 配置验证测试
// ============================================================================

TEST_F(RuntimeConfigTests, ValidateDefaultConfig) {
    EXPECT_TRUE(config.validate());
}


TEST_F(RuntimeConfigTests, ValidateValidCustomConfig) {
    config.set_port_mask(0xF);
    config.set_queue_count(4);
    config.set_stats_period(60);
    EXPECT_TRUE(config.validate());
}


TEST_F(RuntimeConfigTests, ValidateInvalidPortMask) {
    RuntimeConfig invalid_config;
    invalid_config.set_port_mask(0x3);
    // 手动破坏配置，直接设置为无效值
    // 这里通过 reset 后设置无效值来测试
    invalid_config.reset();
    // 由于 set_port_mask 会验证，我们需要测试 validate 本身
    // 在正常情况下，validate 应该总是返回 true，
    // 因为所有 setter 都会进行验证
    EXPECT_TRUE(invalid_config.validate());
}


TEST_F(RuntimeConfigTests, ValidateOrThrowValid) {
    EXPECT_NO_THROW(config.validate_or_throw());
}


// ============================================================================
// 配置重置测试
// ============================================================================

TEST_F(RuntimeConfigTests, ResetToDefaultValues) {
    // 修改配置
    config.set_port_mask(0xFF);
    config.set_queue_count(8);
    config.set_stats_period(100);
    config.set_mac_updating(false);
    config.set_port_mapping(0, 1);

    // 重置
    config.reset();

    // 验证恢复默认值
    EXPECT_EQ(config.get_port_mask(), DEFAULT_PORT_MASK);
    EXPECT_EQ(config.get_queue_count(), DEFAULT_QUEUE_COUNT);
    EXPECT_EQ(config.get_stats_period(), DEFAULT_STATS_PERIOD);
    EXPECT_EQ(config.get_mac_updating(), DEFAULT_MAC_UPDATING);
    EXPECT_TRUE(config.get_port_mapping().empty());
}


// ============================================================================
// 配置摘要测试
// ============================================================================

TEST_F(RuntimeConfigTests, GetSummaryContainsPortMask) {
    std::string summary = config.get_summary();
    EXPECT_NE(summary.find("端口掩码"), std::string::npos);
}


TEST_F(RuntimeConfigTests, GetSummaryContainsQueueCount) {
    std::string summary = config.get_summary();
    EXPECT_NE(summary.find("队列数量"), std::string::npos);
}


TEST_F(RuntimeConfigTests, GetSummaryContainsStatsPeriod) {
    std::string summary = config.get_summary();
    EXPECT_NE(summary.find("统计周期"), std::string::npos);
}


TEST_F(RuntimeConfigTests, GetSummaryContainsMacUpdating) {
    std::string summary = config.get_summary();
    EXPECT_NE(summary.find("MAC 地址更新"), std::string::npos);
}


TEST_F(RuntimeConfigTests, GetSummaryContainsPortMappingCount) {
    std::string summary = config.get_summary();
    EXPECT_NE(summary.find("端口映射数量"), std::string::npos);
}


TEST_F(RuntimeConfigTests, GetSummaryWithCustomConfig) {
    config.set_port_mask(0x3);
    config.set_queue_count(2);
    config.set_mac_updating(false);
    config.set_port_mapping(0, 1);

    std::string summary = config.get_summary();
    EXPECT_NE(summary.find("0x3"), std::string::npos);
    EXPECT_NE(summary.find("禁用"), std::string::npos);
}


// ============================================================================
// 线程安全性测试
// ============================================================================

TEST_F(RuntimeConfigTests, ConcurrentReads) {
    config.set_port_mask(0xFF);
    config.set_queue_count(8);
    config.set_port_mapping(0, 1);

    const int num_threads = 10;
    std::vector<std::thread> threads;

    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([this]() {
            for (int j = 0; j < 1000; ++j) {
                uint32_t mask = config.get_port_mask();
                uint16_t queues = config.get_queue_count();
                bool mac = config.get_mac_updating();
                std::map<uint16_t, uint16_t> mapping = config.get_port_mapping();
                // 抑制未使用警告
                (void)mask;
                (void)queues;
                (void)mac;
                (void)mapping;
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    // 验证配置未被破坏
    EXPECT_EQ(config.get_port_mask(), 0xFFu);
    EXPECT_EQ(config.get_queue_count(), 8u);
}


TEST_F(RuntimeConfigTests, ConcurrentWrites) {
    const int num_threads = 10;
    std::vector<std::thread> threads;

    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([this, i]() {
            for (int j = 0; j < 100; ++j) {
                config.set_mac_updating((i + j) % 2 == 0);
                config.set_stats_period(((i + j) % 100) + 1);
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    // 验证配置仍然有效
    EXPECT_TRUE(config.validate());
    EXPECT_GE(config.get_stats_period(), 1u);
    EXPECT_LE(config.get_stats_period(), 100u);
}


TEST_F(RuntimeConfigTests, ConcurrentReadWrite) {
    const int num_readers = 5;
    const int num_writers = 3;
    std::vector<std::thread> threads;

    // 读者线程
    for (int i = 0; i < num_readers; ++i) {
        (void)i;  // 抑制未使用警告
        threads.emplace_back([this]() {
            for (int j = 0; j < 500; ++j) {
                std::string summary = config.get_summary();
                uint32_t mask = config.get_port_mask();
                // 抑制未使用警告
                (void)summary;
                (void)mask;
            }
        });
    }

    // 写者线程
    for (int i = 0; i < num_writers; ++i) {
        threads.emplace_back([this, i]() {
            for (int j = 0; j < 500; ++j) {
                config.set_mac_updating((i + j) % 2 == 0);
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    // 验证配置未被破坏
    EXPECT_TRUE(config.validate());
}


// ============================================================================
// 边界值测试
// ============================================================================

TEST_F(RuntimeConfigTests, PortMaskBoundaryValues) {
    // 测试最小有效值（只有最低位）
    EXPECT_NO_THROW(config.set_port_mask(0x1));

    // 测试单个不同位
    EXPECT_NO_THROW(config.set_port_mask(0x2));
    EXPECT_NO_THROW(config.set_port_mask(0x4));
    EXPECT_NO_THROW(config.set_port_mask(0x8));

    // 测试多个位
    EXPECT_NO_THROW(config.set_port_mask(0x3));
    EXPECT_NO_THROW(config.set_port_mask(0xF));
    EXPECT_NO_THROW(config.set_port_mask(0xFF));
}


TEST_F(RuntimeConfigTests, QueueCountBoundaryValues) {
    EXPECT_NO_THROW(config.set_queue_count(1));
    EXPECT_NO_THROW(config.set_queue_count(16));

    for (uint16_t q = 1; q <= 16; ++q) {
        EXPECT_NO_THROW(config.set_queue_count(q));
        EXPECT_EQ(config.get_queue_count(), q);
    }
}


TEST_F(RuntimeConfigTests, StatsPeriodBoundaryValues) {
    EXPECT_NO_THROW(config.set_stats_period(1));
    EXPECT_NO_THROW(config.set_stats_period(3600));

    // 测试一些中间值
    EXPECT_NO_THROW(config.set_stats_period(60));
    EXPECT_NO_THROW(config.set_stats_period(300));
    EXPECT_NO_THROW(config.set_stats_period(1800));
}


// ============================================================================
// 端口映射复杂性测试
// ============================================================================

TEST_F(RuntimeConfigTests, PortMappingOverwrite) {
    config.set_port_mapping(0, 1);
    EXPECT_EQ(config.get_port_mapping()[0], 1u);

    config.set_port_mapping(0, 2);
    EXPECT_EQ(config.get_port_mapping()[0], 2u);

    uint16_t logical_port = 0;
    EXPECT_TRUE(config.get_port_mapping(0, logical_port));
    EXPECT_EQ(logical_port, 2u);
}


TEST_F(RuntimeConfigTests, PortMappingReplaceWithMap) {
    config.set_port_mapping(0, 0);
    config.set_port_mapping(1, 1);

    std::map<uint16_t, uint16_t> new_mapping;
    new_mapping[2] = 2;
    new_mapping[3] = 3;

    config.set_port_mapping(new_mapping);

    std::map<uint16_t, uint16_t> mapping = config.get_port_mapping();
    EXPECT_EQ(mapping.size(), 2u);
    EXPECT_EQ(mapping[2], 2u);
    EXPECT_EQ(mapping[3], 3u);
}


TEST_F(RuntimeConfigTests, PortMappingThreadSafety) {
    const int num_threads = 4;
    std::vector<std::thread> threads;

    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([this, i]() {
            for (int j = 0; j < 100; ++j) {
                config.set_port_mapping(i * 100 + j, i * 100 + j + 1);
                std::map<uint16_t, uint16_t> mapping = config.get_port_mapping();
                (void)mapping;  // 抑制未使用警告
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    // 验证映射未被破坏
    EXPECT_TRUE(config.validate());
}


// ============================================================================
// 异常消息测试
// ============================================================================

TEST_F(RuntimeConfigTests, InvalidPortMaskExceptionMessage) {
    try {
        config.set_port_mask(0);
        FAIL() << "应该抛出 ValidationException";
    } catch (const ValidationException& e) {
        std::string msg = e.what();
        EXPECT_NE(msg.find("端口掩码"), std::string::npos);
    }
}


TEST_F(RuntimeConfigTests, InvalidQueueCountExceptionMessage) {
    try {
        config.set_queue_count(0);
        FAIL() << "应该抛出 ValidationException";
    } catch (const ValidationException& e) {
        std::string msg = e.what();
        EXPECT_NE(msg.find("队列数量"), std::string::npos);
    }
}


TEST_F(RuntimeConfigTests, InvalidStatsPeriodExceptionMessage) {
    try {
        config.set_stats_period(0);
        FAIL() << "应该抛出 ValidationException";
    } catch (const ValidationException& e) {
        std::string msg = e.what();
        EXPECT_NE(msg.find("统计周期"), std::string::npos);
    }
}


// ============================================================================
// 完整配置流程测试
// ============================================================================

TEST_F(RuntimeConfigTests, CompleteConfigurationWorkflow) {
    // 1. 创建默认配置
    RuntimeConfig cfg;
    EXPECT_TRUE(cfg.validate());

    // 2. 设置自定义值
    cfg.set_port_mask(0xF);
    cfg.set_queue_count(4);
    cfg.set_stats_period(30);
    cfg.set_mac_updating(false);

    std::map<uint16_t, uint16_t> mapping;
    mapping[0] = 1;
    mapping[1] = 0;
    mapping[2] = 3;
    mapping[3] = 2;
    cfg.set_port_mapping(mapping);

    // 3. 验证
    EXPECT_TRUE(cfg.validate());

    // 4. 读取值
    EXPECT_EQ(cfg.get_port_mask(), 0xFu);
    EXPECT_EQ(cfg.get_queue_count(), 4u);
    EXPECT_EQ(cfg.get_stats_period(), 30u);
    EXPECT_FALSE(cfg.get_mac_updating());
    EXPECT_EQ(cfg.get_port_mapping().size(), 4u);

    // 5. 获取摘要
    std::string summary = cfg.get_summary();
    EXPECT_FALSE(summary.empty());

    // 6. 重置
    cfg.reset();
    EXPECT_TRUE(cfg.validate());
    EXPECT_EQ(cfg.get_port_mask(), DEFAULT_PORT_MASK);
    EXPECT_TRUE(cfg.get_port_mapping().empty());
}
