#include <app/app_context.hpp>
#include <gtest/gtest.h>


namespace l2fwd {
namespace app {
namespace test {


// ============================================================================
// AppContext 基础测试
// ============================================================================

/// @brief 测试默认配置
TEST(AppContextTest, GetDefault) {
    AppContext ctx = AppContext::get_default();

    EXPECT_EQ(ctx.port_mask, 0x1);
    EXPECT_EQ(ctx.queues_per_lcore, 1);
    EXPECT_EQ(ctx.stats_period_ms, 10000);
    EXPECT_TRUE(ctx.mac_updating);
}


/// @brief 测试配置验证 - 有效配置
TEST(AppContextTest, ValidateValidConfig) {
    AppContext ctx{0x3, 2, 5000, true};

    EXPECT_NO_THROW({ ctx.validate(); });
}


/// @brief 测试配置验证 - 无效端口掩码
TEST(AppContextTest, ValidateInvalidPortMask) {
    AppContext ctx{0x0, 1, 1000, true};

    EXPECT_THROW({ ctx.validate(); }, ConfigValidationException);
}


/// @brief 测试配置验证 - 队列数量为零
TEST(AppContextTest, ValidateZeroQueues) {
    AppContext ctx{0x1, 0, 1000, true};

    EXPECT_THROW({ ctx.validate(); }, ConfigValidationException);
}


/// @brief 测试配置验证 - 队列数量过大
TEST(AppContextTest, ValidateTooManyQueues) {
    AppContext ctx{0x1, 17, 1000, true};  // MAX_QUEUES_PER_LCORE = 16

    EXPECT_THROW({ ctx.validate(); }, ConfigValidationException);
}


/// @brief 测试配置验证 - 统计周期过小
TEST(AppContextTest, ValidateStatsPeriodTooSmall) {
    AppContext ctx{0x1, 1, 50, true};  // MIN_STATS_PERIOD_MS = 100

    EXPECT_THROW({ ctx.validate(); }, ConfigValidationException);
}


/// @brief 测试配置验证 - 统计周期过大
TEST(AppContextTest, ValidateStatsPeriodTooLarge) {
    AppContext ctx{0x1, 1, 4000000, true};  // MAX_STATS_PERIOD_MS = 3600000

    EXPECT_THROW({ ctx.validate(); }, ConfigValidationException);
}


/// @brief 测试边界值 - 最小有效统计周期
TEST(AppContextTest, ValidateMinValidStatsPeriod) {
    AppContext ctx{0x1, 1, 100, true};  // MIN_STATS_PERIOD_MS = 100

    EXPECT_NO_THROW({ ctx.validate(); });
}


/// @brief 测试边界值 - 最大有效统计周期
TEST(AppContextTest, ValidateMaxValidStatsPeriod) {
    AppContext ctx{0x1, 1, 3600000, true};  // MAX_STATS_PERIOD_MS = 3600000

    EXPECT_NO_THROW({ ctx.validate(); });
}


/// @brief 测试边界值 - 最大有效队列数量
TEST(AppContextTest, ValidateMaxValidQueues) {
    AppContext ctx{0x1, 16, 1000, true};  // MAX_QUEUES_PER_LCORE = 16

    EXPECT_NO_THROW({ ctx.validate(); });
}


/// @brief 测试获取配置摘要
TEST(AppContextTest, GetSummary) {
    AppContext ctx{0x3, 2, 5000, false};  // 2 个端口

    std::string summary = ctx.get_summary();

    EXPECT_FALSE(summary.empty());
    // 验证摘要包含关键信息
    EXPECT_TRUE(summary.find("2") != std::string::npos);  // 端口数量
    EXPECT_TRUE(summary.find("禁用") != std::string::npos);  // MAC 更新
}


/// @brief 测试获取配置摘要 - MAC 更新启用
TEST(AppContextTest, GetSummaryWithMacUpdating) {
    AppContext ctx{0x1, 1, 10000, true};

    std::string summary = ctx.get_summary();

    EXPECT_TRUE(summary.find("启用") != std::string::npos);
}


/// @brief 测试多端口摘要
TEST(AppContextTest, GetSummaryMultiplePorts) {
    AppContext ctx{0xF, 1, 10000, true};  // 4 个端口

    std::string summary = ctx.get_summary();

    EXPECT_TRUE(summary.find("4") != std::string::npos);
}


/// @brief 测试异常消息内容
TEST(AppContextTest, ExceptionMessage) {
    AppContext ctx{0x0, 1, 1000, true};

    try {
        ctx.validate();
        FAIL() << "应该抛出 ConfigValidationException";
    } catch (const ConfigValidationException& ex) {
        std::string msg = ex.what();
        EXPECT_TRUE(msg.find("端口掩码") != std::string::npos ||
                    msg.find("0") != std::string::npos);
    }
}


/// @brief 测试聚合初始化
TEST(AppContextTest, AggregateInit) {
    AppContext ctx{
        0x5,        // port_mask: 端口 0 和 2
        4,          // queues_per_lcore
        60000,      // stats_period_ms: 60 秒
        false       // mac_updating
    };

    EXPECT_EQ(ctx.port_mask, 0x5);
    EXPECT_EQ(ctx.queues_per_lcore, 4);
    EXPECT_EQ(ctx.stats_period_ms, 60000);
    EXPECT_FALSE(ctx.mac_updating);
}


/// @brief 测试端口计数计算
TEST(AppContextTest, PortCountCalculation) {
    // 测试不同掩码值的端口计数
    struct TestCase {
        uint32_t mask;
        uint32_t expected_count;
    };

    TestCase test_cases[] = {
        {0x1, 1},   // 端口 0
        {0x3, 2},   // 端口 0, 1
        {0x7, 3},   // 端口 0, 1, 2
        {0xFF, 8},  // 端口 0-7
    };

    for (const TestCase& tc : test_cases) {
        AppContext ctx{tc.mask, 1, 1000, true};
        std::string summary = ctx.get_summary();

        // 验证摘要中包含正确的端口数量
        EXPECT_TRUE(summary.find(std::to_string(tc.expected_count)) != std::string::npos);
    }
}


} // namespace test
} // namespace app
} // namespace l2fwd
