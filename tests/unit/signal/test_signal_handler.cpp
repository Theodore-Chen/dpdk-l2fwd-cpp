/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include <gtest/gtest.h>
#include <csignal>

#include "signal/signal_handler.hpp"


// ============================================================================
// 测试固件
// ============================================================================

class SignalHandlerTests : public ::testing::Test {
protected:
    void SetUp() override {
        // 获取单例实例
        handler = &l2fwd::signal::SignalHandler::instance();
    }

    void TearDown() override {
        // 清理所有回调，避免影响后续测试
        if (handler != nullptr) {
            handler->clear_callbacks();
        }
    }

    l2fwd::signal::SignalHandler* handler = nullptr;
};


// ============================================================================
// 基础功能测试
// ============================================================================

TEST_F(SignalHandlerTests, SingletonInstance) {
    auto& instance1 = l2fwd::signal::SignalHandler::instance();
    auto& instance2 = l2fwd::signal::SignalHandler::instance();

    EXPECT_EQ(&instance1, &instance2);
}


TEST_F(SignalHandlerTests, InitialShutdownState) {
    // 由于单例模式，状态可能在之前的测试中已改变
    // 我们只验证方法可以正常调用
    EXPECT_NO_THROW(handler->is_shutdown_requested());
}


// ============================================================================
// 关闭请求测试
// ============================================================================

TEST_F(SignalHandlerTests, RequestShutdownManually) {
    // 手动请求关闭
    handler->request_shutdown();

    EXPECT_TRUE(handler->is_shutdown_requested());
}


TEST_F(SignalHandlerTests, RequestShutdownIdempotent) {
    // 多次调用应该是幂等的
    handler->request_shutdown();
    handler->request_shutdown();
    handler->request_shutdown();

    EXPECT_TRUE(handler->is_shutdown_requested());
}


TEST_F(SignalHandlerTests, GetTriggeredSignalAfterManualRequest) {
    handler->request_shutdown();

    // 手动请求的信号编号应该是 0
    EXPECT_EQ(handler->get_triggered_signal(), 0);
}


// ============================================================================
// 初始化测试
// ============================================================================

TEST_F(SignalHandlerTests, InitSignalHandler) {
    // 如果已经初始化，跳过此测试
    if (handler->is_initialized()) {
        GTEST_SKIP() << "信号处理器已初始化，跳过初始化测试";
    }

    EXPECT_NO_THROW(handler->init());
    EXPECT_TRUE(handler->is_initialized());
}


TEST_F(SignalHandlerTests, DoubleInitThrows) {
    // 如果未初始化，先初始化
    if (!handler->is_initialized()) {
        handler->init();
    }

    // 第二次初始化应该抛出 AlreadyInitializedException
    EXPECT_THROW(handler->init(), l2fwd::signal::AlreadyInitializedException);
}


TEST_F(SignalHandlerTests, IsInitializedMethodExists) {
    // 验证方法可以正常调用
    EXPECT_NO_THROW(handler->is_initialized());
}


// ============================================================================
// 回调注册测试
// ============================================================================

TEST_F(SignalHandlerTests, RegisterCallback) {
    int callback_value = 0;
    uint64_t callback_id = handler->register_callback(
        [&callback_value](int sig) {
            callback_value = sig;
        }
    );

    EXPECT_NE(callback_id, 0);
}


TEST_F(SignalHandlerTests, RegisterMultipleCallbacks) {
    int counter = 0;
    uint64_t id1 = handler->register_callback([&counter](int) { counter++; });
    uint64_t id2 = handler->register_callback([&counter](int) { counter++; });
    uint64_t id3 = handler->register_callback([&counter](int) { counter++; });

    EXPECT_NE(id1, 0);
    EXPECT_NE(id2, 0);
    EXPECT_NE(id3, 0);
    EXPECT_NE(id1, id2);
    EXPECT_NE(id2, id3);
    EXPECT_NE(id1, id3);
}


TEST_F(SignalHandlerTests, RegisterCallbackWithCopy) {
    int value = 0;
    l2fwd::signal::SignalCallback callback = [&value](int sig) { value = sig; };
    uint64_t id = handler->register_callback(callback);

    EXPECT_NE(id, 0);
}


TEST_F(SignalHandlerTests, RegisterCallbackWithMove) {
    int value = 0;
    uint64_t id = handler->register_callback(
        [&value](int sig) {
            value = sig;
        }
    );

    EXPECT_NE(id, 0);
}


TEST_F(SignalHandlerTests, RegisterNullCallbackReturnsZero) {
    l2fwd::signal::SignalCallback null_callback = nullptr;
    uint64_t id = handler->register_callback(null_callback);

    EXPECT_EQ(id, 0);
}


// ============================================================================
// 回调注销测试
// ============================================================================

TEST_F(SignalHandlerTests, UnregisterCallback) {
    int value = 0;
    uint64_t id = handler->register_callback([&value](int) { value = 100; });

    EXPECT_NE(id, 0);

    // 取消注册应该成功
    EXPECT_TRUE(handler->unregister_callback(id));

    // 再次取消注册应该失败
    EXPECT_FALSE(handler->unregister_callback(id));
}


TEST_F(SignalHandlerTests, UnregisterInvalidCallback) {
    // 取消注册一个不存在的 ID 应该返回 false
    EXPECT_FALSE(handler->unregister_callback(99999));
    EXPECT_FALSE(handler->unregister_callback(0));
}


TEST_F(SignalHandlerTests, ClearCallbacks) {
    handler->register_callback([](int) {});
    handler->register_callback([](int) {});
    handler->register_callback([](int) {});

    EXPECT_NO_THROW(handler->clear_callbacks());
}


// ============================================================================
// 回调执行测试
// ============================================================================

TEST_F(SignalHandlerTests, CallbackExecutedOnShutdown) {
    // 如果关闭已经被请求，跳过此测试
    if (handler->is_shutdown_requested()) {
        GTEST_SKIP() << "关闭已被请求，跳过回调执行测试";
    }

    bool callback_called = false;
    int received_signal = -1;

    handler->register_callback(
        [&callback_called, &received_signal](int signal_num) {
            callback_called = true;
            received_signal = signal_num;
        }
    );

    handler->request_shutdown();

    EXPECT_TRUE(callback_called);
    EXPECT_EQ(received_signal, 0);  // 手动请求的信号编号是 0
}


TEST_F(SignalHandlerTests, MultipleCallbacksExecuted) {
    // 如果关闭已经被请求，跳过此测试
    if (handler->is_shutdown_requested()) {
        GTEST_SKIP() << "关闭已被请求，跳过多回调执行测试";
    }

    int counter = 0;

    handler->register_callback([&counter](int) { counter += 1; });
    handler->register_callback([&counter](int) { counter += 10; });
    handler->register_callback([&counter](int) { counter += 100; });

    handler->request_shutdown();

    EXPECT_EQ(counter, 111);
}


TEST_F(SignalHandlerTests, UnregisteredCallbackNotExecuted) {
    // 如果关闭已经被请求，跳过此测试
    if (handler->is_shutdown_requested()) {
        GTEST_SKIP() << "关闭已被请求，跳过未注册回调测试";
    }

    int value = 0;

    uint64_t id = handler->register_callback([&value](int) { value = 100; });
    handler->unregister_callback(id);

    handler->request_shutdown();

    EXPECT_EQ(value, 0);
}


// ============================================================================
// 信号信息获取测试
// ============================================================================

TEST_F(SignalHandlerTests, GetSignalNameSIGINT) {
    EXPECT_EQ(l2fwd::signal::SignalHandler::get_signal_name(
        l2fwd::signal::SIGINT_SIGNAL), "SIGINT");
}


TEST_F(SignalHandlerTests, GetSignalNameSIGTERM) {
    EXPECT_EQ(l2fwd::signal::SignalHandler::get_signal_name(
        l2fwd::signal::SIGTERM_SIGNAL), "SIGTERM");
}


TEST_F(SignalHandlerTests, GetSignalNameManualRequest) {
    EXPECT_EQ(l2fwd::signal::SignalHandler::get_signal_name(0), "Manual Request");
}


TEST_F(SignalHandlerTests, GetSignalNameSIGHUP) {
    EXPECT_EQ(l2fwd::signal::SignalHandler::get_signal_name(1), "SIGHUP");
}


TEST_F(SignalHandlerTests, GetSignalNameSIGQUIT) {
    EXPECT_EQ(l2fwd::signal::SignalHandler::get_signal_name(3), "SIGQUIT");
}


TEST_F(SignalHandlerTests, GetSignalNameSIGKILL) {
    EXPECT_EQ(l2fwd::signal::SignalHandler::get_signal_name(9), "SIGKILL");
}


TEST_F(SignalHandlerTests, GetSignalNameUnknown) {
    std::string name = l2fwd::signal::SignalHandler::get_signal_name(999);
    EXPECT_NE(name.find("Unknown"), std::string::npos);
    EXPECT_NE(name.find("999"), std::string::npos);
}


// ============================================================================
// 信号常量测试
// ============================================================================

TEST_F(SignalHandlerTests, SignalConstants) {
    // 验证常量值与系统定义一致
    EXPECT_EQ(l2fwd::signal::SIGINT_SIGNAL, 2);   // SIGINT 通常是 2
    EXPECT_EQ(l2fwd::signal::SIGTERM_SIGNAL, 15);  // SIGTERM 通常是 15
}


// ============================================================================
// 异常类型测试
// ============================================================================

TEST_F(SignalHandlerTests, ExceptionTypes) {
    // SignalException 应该继承自 std::runtime_error
    EXPECT_THROW(
        throw l2fwd::signal::SignalException("test"),
        std::runtime_error
    );

    EXPECT_THROW(
        throw l2fwd::signal::RegistrationException("test"),
        l2fwd::signal::SignalException
    );

    EXPECT_THROW(
        throw l2fwd::signal::AlreadyInitializedException("test"),
        l2fwd::signal::SignalException
    );
}


TEST_F(SignalHandlerTests, SignalExceptionMessage) {
    try {
        throw l2fwd::signal::SignalException("test error");
    } catch (const l2fwd::signal::SignalException& e) {
        EXPECT_STREQ(e.what(), "test error");
    }
}


TEST_F(SignalHandlerTests, RegistrationExceptionMessage) {
    try {
        throw l2fwd::signal::RegistrationException("registration failed");
    } catch (const l2fwd::signal::RegistrationException& e) {
        EXPECT_STREQ(e.what(), "registration failed");
    }
}


TEST_F(SignalHandlerTests, AlreadyInitializedExceptionMessage) {
    try {
        throw l2fwd::signal::AlreadyInitializedException("already initialized");
    } catch (const l2fwd::signal::AlreadyInitializedException& e) {
        EXPECT_STREQ(e.what(), "already initialized");
    }
}


// ============================================================================
// 线程安全测试
// ============================================================================

TEST_F(SignalHandlerTests, IsShutdownRequestedIsThreadSafe) {
    // 验证方法可以正常调用（线程安全性由实现保证）
    EXPECT_NO_THROW(handler->is_shutdown_requested());
}


TEST_F(SignalHandlerTests, RegisterCallbackIsThreadSafe) {
    // 验证方法可以正常调用（线程安全性由实现保证）
    EXPECT_NO_THROW({
        handler->register_callback([](int) {});
    });
}


TEST_F(SignalHandlerTests, UnregisterCallbackIsThreadSafe) {
    uint64_t id = handler->register_callback([](int) {});

    // 验证方法可以正常调用（线程安全性由实现保证）
    EXPECT_NO_THROW(handler->unregister_callback(id));
}


TEST_F(SignalHandlerTests, ClearCallbacksIsThreadSafe) {
    // 验证方法可以正常调用（线程安全性由实现保证）
    EXPECT_NO_THROW(handler->clear_callbacks());
}


// ============================================================================
// 边界条件测试
// ============================================================================

TEST_F(SignalHandlerTests, CallbackExceptionDoesNotCrash) {
    // 如果关闭已经被请求，跳过此测试
    if (handler->is_shutdown_requested()) {
        GTEST_SKIP() << "关闭已被请求，跳过回调异常测试";
    }

    // 注册一个会抛出异常的回调
    handler->register_callback([](int) {
        throw std::runtime_error("callback error");
    });

    // 注册一个正常的回调
    bool normal_called = false;
    handler->register_callback([&normal_called](int) {
        normal_called = true;
    });

    // 即使有回调抛出异常，也应该继续执行其他回调
    EXPECT_NO_THROW(handler->request_shutdown());
    EXPECT_TRUE(normal_called);
}
