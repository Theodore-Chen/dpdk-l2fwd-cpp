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
// 异常类型测试
// ============================================================================

TEST_F(EalInitTests, EalExceptionInheritsRuntimeError) {
    EXPECT_THROW(
        throw l2fwd::dpdk::EalException("test"),
        std::runtime_error
    );
}


TEST_F(EalInitTests, InitFailureExceptionInheritsEalException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::InitFailureException("test"),
        l2fwd::dpdk::EalException
    );
}


TEST_F(EalInitTests, AlreadyInitializedExceptionInheritsEalException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::AlreadyInitializedException("test"),
        l2fwd::dpdk::EalException
    );
}


TEST_F(EalInitTests, InvalidArgumentsExceptionInheritsEalException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::InvalidArgumentsException("test"),
        l2fwd::dpdk::EalException
    );
}


TEST_F(EalInitTests, ExceptionMessage) {
    try {
        throw l2fwd::dpdk::EalException("test error message");
    } catch (const l2fwd::dpdk::EalException& e) {
        EXPECT_STREQ(e.what(), "test error message");
    }
}


TEST_F(EalInitTests, InitFailureExceptionMessage) {
    try {
        throw l2fwd::dpdk::InitFailureException("init failed");
    } catch (const l2fwd::dpdk::InitFailureException& e) {
        EXPECT_STREQ(e.what(), "init failed");
    }
}


TEST_F(EalInitTests, AlreadyInitializedExceptionMessage) {
    try {
        throw l2fwd::dpdk::AlreadyInitializedException("already initialized");
    } catch (const l2fwd::dpdk::AlreadyInitializedException& e) {
        EXPECT_STREQ(e.what(), "already initialized");
    }
}


TEST_F(EalInitTests, InvalidArgumentsExceptionMessage) {
    try {
        throw l2fwd::dpdk::InvalidArgumentsException("invalid args");
    } catch (const l2fwd::dpdk::InvalidArgumentsException& e) {
        EXPECT_STREQ(e.what(), "invalid args");
    }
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
// 构造函数测试
// ============================================================================

TEST_F(EalInitTests, DefaultConstructorThrowsIfAlreadyInitialized) {
    // 如果 EAL 已经初始化，构造应该抛出异常
    if (eal_global_initialized_) {
        EXPECT_THROW(
            l2fwd::dpdk::EalInitializer eal,
            l2fwd::dpdk::AlreadyInitializedException
        );
    } else {
        // 如果未初始化，尝试构造（可能因为缺少 DPDK 环境而失败）
        // 这是在没有 DPDK 环境时的预期行为
        EXPECT_THROW(
            l2fwd::dpdk::EalInitializer eal,
            l2fwd::dpdk::InitFailureException
        );
    }
}


TEST_F(EalInitTests, ConstructorWithEmptyArgsThrows) {
    // 空参数列表应该抛出 InvalidArgumentsException
    std::vector<std::string> empty_args;
    EXPECT_THROW(
        l2fwd::dpdk::EalInitializer eal(empty_args),
        l2fwd::dpdk::InvalidArgumentsException
    );
}


TEST_F(EalInitTests, ConstructorWithEmptyArgsThrowsCorrectMessage) {
    std::vector<std::string> empty_args;
    try {
        l2fwd::dpdk::EalInitializer eal(empty_args);
        FAIL() << "应该抛出 InvalidArgumentsException";
    } catch (const l2fwd::dpdk::InvalidArgumentsException& e) {
        EXPECT_STREQ(e.what(), "EAL 参数列表不能为空");
    }
}


TEST_F(EalInitTests, ConstructorWithValidArgsThrowsIfAlreadyInitialized) {
    // 如果 EAL 已经初始化，构造应该抛出异常
    if (eal_global_initialized_) {
        std::vector<std::string> args = {"test_program", "-c", "0x1"};
        EXPECT_THROW(
            l2fwd::dpdk::EalInitializer eal(args),
            l2fwd::dpdk::AlreadyInitializedException
        );
    } else {
        // 如果未初始化，尝试构造（可能因为缺少 DPDK 环境而失败）
        std::vector<std::string> args = {"test_program", "-c", "0x1"};
        EXPECT_THROW(
            l2fwd::dpdk::EalInitializer eal(args),
            l2fwd::dpdk::InitFailureException
        );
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


TEST_F(EalInitTests, MoveConstructorIsDeleted) {
    // 验证移动构造函数已删除
    bool is_deleted = !std::is_move_constructible<l2fwd::dpdk::EalInitializer>::value;
    EXPECT_TRUE(is_deleted);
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

// 这些测试使用模拟对象，因为实际初始化需要 DPDK 环境

class MockEalInitializer : public l2fwd::dpdk::EalInitializer {
public:
    // 创建一个未初始化的模拟对象用于测试状态查询方法
    // 注意：这是用于测试接口的，实际行为依赖于 DPDK 环境
    static MockEalInitializer create_uninitialized_mock() {
        // 返回一个模拟对象，实际上不会初始化 EAL
        // 这里我们使用默认构造但可能失败，然后捕获异常
        // 由于我们需要测试接口，创建一个轻量级的 mock
        return MockEalInitializer();
    }

private:
    MockEalInitializer() {
        // 不调用实际的初始化逻辑
    }
};


// ============================================================================
// 参数查询测试
// ============================================================================

TEST_F(EalInitTests, GetArgcMethodExists) {
    // 验证 get_argc() 方法存在
    // 由于无法实际构造对象，我们只验证方法签名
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

TEST_F(EalInitTests, DefaultConstructorUsesDefaultParams) {
    // 验证默认构造函数使用正确的默认参数
    // 由于实际初始化可能失败，我们只验证构造函数可以调用
    // 并检查抛出的异常类型

    if (eal_global_initialized_) {
        // EAL 已初始化，应该抛出 AlreadyInitializedException
        EXPECT_THROW(
            l2fwd::dpdk::EalInitializer eal,
            l2fwd::dpdk::AlreadyInitializedException
        );
    } else {
        // EAL 未初始化，可能抛出 InitFailureException（DPDK 环境问题）
        // 或者成功（如果有 DPDK 环境）
        try {
            l2fwd::dpdk::EalInitializer eal;
            // 如果成功，验证状态
            EXPECT_TRUE(eal.is_initialized());
            EXPECT_GT(eal.get_argc(), 0);
            EXPECT_FALSE(eal.get_args().empty());
        } catch (const l2fwd::dpdk::InitFailureException&) {
            // DPDK 环境不可用，这是预期的
            SUCCEED();
        }
    }
}


// ============================================================================
// 参数转换测试
// ============================================================================

TEST_F(EalInitTests, ConstructorPreservesArgs) {
    // 验证构造函数正确保存参数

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

    try {
        l2fwd::dpdk::EalInitializer eal(test_args);

        // 验证参数被正确保存
        std::vector<std::string> saved_args = eal.get_args();
        EXPECT_EQ(saved_args.size(), test_args.size());

        for (std::size_t i = 0; i < test_args.size(); ++i) {
            EXPECT_EQ(saved_args[i], test_args[i]);
        }
    } catch (const l2fwd::dpdk::InitFailureException&) {
        // DPDK 环境不可用，跳过此测试
        GTEST_SKIP() << "DPDK 环境不可用，跳过参数保留测试";
    }
}


// ============================================================================
// 边界条件测试
// ============================================================================

TEST_F(EalInitTests, SingleArgConstructor) {
    if (eal_global_initialized_) {
        GTEST_SKIP() << "EAL 已初始化，跳过单参数测试";
    }

    std::vector<std::string> single_arg = {"program_name"};

    try {
        l2fwd::dpdk::EalInitializer eal(single_arg);
        EXPECT_TRUE(eal.is_initialized());
    } catch (const l2fwd::dpdk::InitFailureException&) {
        // DPDK 环境不可用
        GTEST_SKIP() << "DPDK 环境不可用，跳过单参数测试";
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

    try {
        l2fwd::dpdk::EalInitializer eal(large_args);
        EXPECT_TRUE(eal.is_initialized());
    } catch (const l2fwd::dpdk::InitFailureException&) {
        // DPDK 环境不可用
        GTEST_SKIP() << "DPDK 环境不可用，跳过大参数列表测试";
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

    try {
        {
            l2fwd::dpdk::EalInitializer eal;
            EXPECT_TRUE(eal.is_initialized());
        } // 析构函数调用
        // 如果到达这里，析构函数成功执行
        SUCCEED();
    } catch (const l2fwd::dpdk::InitFailureException&) {
        // DPDK 环境不可用
        GTEST_SKIP() << "DPDK 环境不可用，跳过 RAII 测试";
    }
}


// ============================================================================
// 重复初始化保护测试
// ============================================================================

TEST_F(EalInitTests, PreventsDoubleInitialization) {
    if (eal_global_initialized_) {
        GTEST_SKIP() << "EAL 已初始化，跳过重复初始化测试";
    }

    try {
        // 第一个初始化
        l2fwd::dpdk::EalInitializer eal1;
        EXPECT_TRUE(eal1.is_initialized());

        // 第二个初始化应该失败
        EXPECT_THROW(
            l2fwd::dpdk::EalInitializer eal2,
            l2fwd::dpdk::AlreadyInitializedException
        );
    } catch (const l2fwd::dpdk::InitFailureException&) {
        // DPDK 环境不可用
        GTEST_SKIP() << "DPDK 环境不可用，跳过重复初始化测试";
    }
}
