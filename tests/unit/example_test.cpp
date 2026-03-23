// example_test.cpp - 示例单元测试
//
// 这是一个示例测试文件，用于验证 GTest 框架正确配置
// 可以作为编写其他测试的参考

#include <gtest/gtest.h>

// 示例测试组：ExampleTests
class ExampleTests : public ::testing::Test {
protected:
    void SetUp() override {
        // 每个测试前执行
        test_value = 42;
    }

    void TearDown() override {
        // 每个测试后执行
    }

    int test_value;
};

// 基础断言示例
TEST_F(ExampleTests, BasicAssertions) {
    EXPECT_EQ(test_value, 42);
    EXPECT_EQ(6 * 7, 42);
    EXPECT_TRUE(test_value > 0);
}

// 字符串断言示例
TEST_F(ExampleTests, StringAssertions) {
    const char* str = "l2fwd";
    EXPECT_STREQ(str, "l2fwd");
    EXPECT_STRNE(str, "L2FWD");
}

// 浮点数断言示例
TEST_F(ExampleTests, FloatingPointAssertions) {
    EXPECT_FLOAT_EQ(1.0 + 1.0, 2.0);
    EXPECT_NEAR(1.0 / 3.0, 0.333333, 0.0001);
}

// 简单测试（不需要 fixture）
TEST(ExampleTestsSimple, Success) {
    EXPECT_TRUE(true);
    EXPECT_FALSE(false);
}

// 参数化测试示例
class ParameterizedTest : public ::testing::TestWithParam<int> {
};

TEST_P(ParameterizedTest, PositiveNumbers) {
    int n = GetParam();
    EXPECT_GT(n, 0);
    EXPECT_LE(n, 100);
}

INSTANTIATE_TEST_SUITE_P(
    ExampleParameterized,
    ParameterizedTest,
    ::testing::Values(1, 10, 50, 100)
);
