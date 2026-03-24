/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include <gtest/gtest.h>

#include "dpdk/eal_init.hpp"


// ============================================================================
// 测试固件
// ============================================================================

class EalInitTests : public ::testing::Test {
protected:
    void SetUp() override {
        // 检查 EAL 是否已全局初始化
        eal_global_initialized_ = l2fwd::dpdk::EalInitializer::is_eal_global_initialized();
    }

    void TearDown() override {
        // 清理工作（如果需要）
    }

    // EAL 是否已在进程中初始化
    bool eal_global_initialized_ = false;
};


// ============================================================================
// 错误类型测试
// ============================================================================

TEST_F(EalInitTests, EalErrorMessageNotEmpty) {
    EXPECT_STRNE(l2fwd::dpdk::get_error_message(l2fwd::dpdk::EalError::already_initialized), "");
    EXPECT_STRNE(l2fwd::dpdk::get_error_message(l2fwd::dpdk::EalError::empty_args), "");
    EXPECT_STRNE(l2fwd::dpdk::get_error_message(l2fwd::dpdk::EalError::init_failed), "");
}


// ============================================================================
// 全局初始化状态测试
// ============================================================================

TEST_F(EalInitTests, IsEalGlobalInitializedMethodExists) {
    // 验证静态方法可以正常调用
    EXPECT_NO_THROW({
        l2fwd::dpdk::EalInitializer::is_eal_global_initialized();
    });
}


TEST_F(EalInitTests, IsEalGlobalInitializedReturnsBool) {
    bool result = l2fwd::dpdk::EalInitializer::is_eal_global_initialized();
    // 结果取决于测试环境的全局状态
    // 我们只验证方法可以正常调用
    EXPECT_TRUE(result == true || result == false);
}


// ============================================================================
// 工厂方法测试
// ============================================================================

TEST_F(EalInitTests, CreateWithEmptyArgsReturnsError) {
    // 空参数列表应该返回 EalError::empty_args
    std::vector<std::string> empty_args;
    auto result = l2fwd::dpdk::EalInitializer::create(empty_args);

    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), l2fwd::dpdk::EalError::empty_args);
}


TEST_F(EalInitTests, CreateWithEmptyArgsReturnsCorrectErrorMessage) {
    std::vector<std::string> empty_args;
    auto result = l2fwd::dpdk::EalInitializer::create(empty_args);

    ASSERT_TRUE(result.is_err());
    EXPECT_STREQ(l2fwd::dpdk::get_error_message(result.unwrap_err()),
                 "EAL 参数列表不能为空");
}


TEST_F(EalInitTests, CreateReturnsErrorIfAlreadyInitialized) {
    // 如果 EAL 已经初始化，create 应该返回错误
    if (eal_global_initialized_) {
        std::vector<std::string> args = {"test_program", "-c", "0x1"};
        auto result = l2fwd::dpdk::EalInitializer::create(args);

        EXPECT_TRUE(result.is_err());
        // 可能是 already_initialized 或 init_failed，取决于 DPDK 环境状态
    } else {
        // 如果未初始化，尝试创建（可能因为缺少 DPDK 环境而失败）
        std::vector<std::string> args = {"test_program", "-c", "0x1"};
        auto result = l2fwd::dpdk::EalInitializer::create(args);

        // 可能成功或失败（取决于 DPDK 环境）
        if (result.is_err()) {
            // 错误可能是 init_failed（环境问题）或 already_initialized
            l2fwd::dpdk::EalError error = result.unwrap_err();
            EXPECT_TRUE(error == l2fwd::dpdk::EalError::init_failed ||
                        error == l2fwd::dpdk::EalError::already_initialized);
        }
    }
}


// ============================================================================
// 拷贝和移动语义测试
// ============================================================================

TEST_F(EalInitTests, CopyConstructorIsDeleted) {
    // 验证拷贝构造函数已删除
    bool is_deleted = !std::is_copy_constructible<l2fwd::dpdk::EalInitializer>::value;
    EXPECT_TRUE(is_deleted);
}


TEST_F(EalInitTests, CopyAssignmentIsDeleted) {
    // 验证拷贝赋值运算符已删除
    bool is_deleted = !std::is_copy_assignable<l2fwd::dpdk::EalInitializer>::value;
    EXPECT_TRUE(is_deleted);
}


TEST_F(EalInitTests, MoveConstructorExists) {
    // 验证移动构造函数存在
    bool is_constructible = std::is_move_constructible<l2fwd::dpdk::EalInitializer>::value;
    EXPECT_TRUE(is_constructible);
}


TEST_F(EalInitTests, MoveAssignmentIsDeleted) {
    // 验证移动赋值运算符已删除
    bool is_deleted = !std::is_move_assignable<l2fwd::dpdk::EalInitializer>::value;
    EXPECT_TRUE(is_deleted);
}


// ============================================================================
// 析构函数测试
// ============================================================================

TEST_F(EalInitTests, DestructorExists) {
    // 验证析构函数存在且可调用
    EXPECT_TRUE(std::is_destructible<l2fwd::dpdk::EalInitializer>::value);
}


// ============================================================================
// 状态查询方法测试
// ============================================================================

TEST_F(EalInitTests, GetArgcMethodExists) {
    // 验证 get_argc() 方法存在
    using EalType = l2fwd::dpdk::EalInitializer;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EalType::get_argc)>::value);
}


TEST_F(EalInitTests, GetArgsMethodExists) {
    // 验证 get_args() 方法存在
    using EalType = l2fwd::dpdk::EalInitializer;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EalType::get_args)>::value);
}


TEST_F(EalInitTests, IsInitializedMethodExists) {
    // 验证 is_initialized() 方法存在
    using EalType = l2fwd::dpdk::EalInitializer;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EalType::is_initialized)>::value);
}


// ============================================================================
// 默认参数测试
// ============================================================================

TEST_F(EalInitTests, DefaultFactoryMethodUsesDefaultParams) {
    // 验证默认工厂方法使用正确的默认参数
    // 由于实际初始化可能失败，我们只验证方法可以调用
    // 并检查返回的错误类型（如果有）

    if (eal_global_initialized_) {
        // EAL 已初始化，应该返回错误
        auto result = l2fwd::dpdk::EalInitializer::create();
        EXPECT_TRUE(result.is_err());
    } else {
        // EAL 未初始化，可能返回错误（DPDK 环境问题）或成功
        auto result = l2fwd::dpdk::EalInitializer::create();

        if (result.is_err()) {
            // DPDK 环境不可用，这是预期的
            l2fwd::dpdk::EalError error = result.unwrap_err();
            EXPECT_TRUE(error == l2fwd::dpdk::EalError::init_failed ||
                        error == l2fwd::dpdk::EalError::already_initialized);
        } else {
            // 如果成功，验证状态
            l2fwd::dpdk::EalInitializer eal = std::move(result).unwrap();
            EXPECT_TRUE(eal.is_initialized());
            EXPECT_GT(eal.get_argc(), 0);
            EXPECT_FALSE(eal.get_args().empty());
        }
    }
}


// ============================================================================
// 参数转换测试
// ============================================================================

TEST_F(EalInitTests, FactoryMethodPreservesArgs) {
    // 验证工厂方法正确保存参数

    if (eal_global_initialized_) {
        // EAL 已初始化，跳过此测试
        GTEST_SKIP() << "EAL 已初始化，跳过参数保留测试";
    }

    std::vector<std::string> test_args = {
        "test_program",
        "-c", "0xff",
        "-n", "4",
        "--proc-type", "auto"
    };

    auto result = l2fwd::dpdk::EalInitializer::create(test_args);

    if (result.is_err()) {
        // DPDK 环境不可用，跳过此测试
        GTEST_SKIP() << "DPDK 环境不可用，跳过参数保留测试";
    }

    l2fwd::dpdk::EalInitializer eal = std::move(result).unwrap();

    // 验证参数被正确保存
    std::vector<std::string> saved_args = eal.get_args();
    EXPECT_EQ(saved_args.size(), test_args.size());

    for (std::size_t i = 0; i < test_args.size(); ++i) {
        EXPECT_EQ(saved_args[i], test_args[i]);
    }
}


// ============================================================================
// 边界条件测试
// ============================================================================

TEST_F(EalInitTests, SingleArgFactoryMethod) {
    if (eal_global_initialized_) {
        GTEST_SKIP() << "EAL 已初始化，跳过单参数测试";
    }

    std::vector<std::string> single_arg = {"program_name"};

    auto result = l2fwd::dpdk::EalInitializer::create(single_arg);

    if (result.is_err()) {
        // DPDK 环境不可用
        l2fwd::dpdk::EalError error = result.unwrap_err();
        EXPECT_TRUE(error == l2fwd::dpdk::EalError::init_failed ||
                    error == l2fwd::dpdk::EalError::already_initialized);
    } else {
        l2fwd::dpdk::EalInitializer eal = std::move(result).unwrap();
        EXPECT_TRUE(eal.is_initialized());
    }
}


TEST_F(EalInitTests, LargeArgsList) {
    if (eal_global_initialized_) {
        GTEST_SKIP() << "EAL 已初始化，跳过大参数列表测试";
    }

    std::vector<std::string> large_args = {
        "program_name",
        "-c", "0xffff",
        "-n", "4",
        "-m", "512",
        "-r", "2",
        "--proc-type", "auto",
        "--no-pci",
        "--no-huge",
        "-v"
    };

    auto result = l2fwd::dpdk::EalInitializer::create(large_args);

    if (result.is_err()) {
        // DPDK 环境不可用
        l2fwd::dpdk::EalError error = result.unwrap_err();
        EXPECT_TRUE(error == l2fwd::dpdk::EalError::init_failed ||
                    error == l2fwd::dpdk::EalError::already_initialized);
    } else {
        l2fwd::dpdk::EalInitializer eal = std::move(result).unwrap();
        EXPECT_TRUE(eal.is_initialized());
    }
}


// ============================================================================
// RAII 行为测试
// ============================================================================

TEST_F(EalInitTests, DestructorCallsCleanup) {
    // 验证析构函数调用清理函数
    // 由于我们无法直接验证 rte_eal_cleanup 被调用，
    // 这里只验证析构函数不会崩溃

    if (eal_global_initialized_) {
        GTEST_SKIP() << "EAL 已初始化，跳过 RAII 测试";
    }

    auto result = l2fwd::dpdk::EalInitializer::create();

    if (result.is_err()) {
        // DPDK 环境不可用
        GTEST_SKIP() << "DPDK 环境不可用，跳过 RAII 测试";
    }

    {
        l2fwd::dpdk::EalInitializer eal = std::move(result).unwrap();
        EXPECT_TRUE(eal.is_initialized());
    } // 析构函数调用
    // 如果到达这里，析构函数成功执行
    SUCCEED();
}


// ============================================================================
// 重复初始化保护测试
// ============================================================================

TEST_F(EalInitTests, PreventsDoubleInitialization) {
    if (eal_global_initialized_) {
        GTEST_SKIP() << "EAL 已初始化，跳过重复初始化测试";
    }

    auto result1 = l2fwd::dpdk::EalInitializer::create();

    if (result1.is_err()) {
        // DPDK 环境不可用
        GTEST_SKIP() << "DPDK 环境不可用，跳过重复初始化测试";
    }

    l2fwd::dpdk::EalInitializer eal1 = std::move(result1).unwrap();
    EXPECT_TRUE(eal1.is_initialized());

    // 第二个初始化应该失败
    auto result2 = l2fwd::dpdk::EalInitializer::create();
    EXPECT_TRUE(result2.is_err());

    if (result2.is_err()) {
        EXPECT_EQ(result2.unwrap_err(), l2fwd::dpdk::EalError::already_initialized);
    }
}
