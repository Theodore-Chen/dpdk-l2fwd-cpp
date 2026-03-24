#include "common/signal_handler.hpp"

#include <csignal>
#include <cstring>
#include <iostream>
#include <map>
#include <vector>
#include <errno.h>

#include "common/result.hpp"


namespace l2fwd {
namespace signal {


// ============================================================================
// 静态成员变量定义
// ============================================================================

/// @brief 单例实例指针（使用指针以支持延迟构造）
static SignalHandler* g_instance = nullptr;


// ============================================================================
// 构造函数和析构函数实现
// ============================================================================

SignalHandler::SignalHandler()
    : initialized_(false),
      shutdown_requested_(false),
      triggered_signal_(0),
      callback_id_counter_(0),
      callbacks_mutex_(),
      handler_mutex_(),
      callbacks_(),
      old_sigint_action_(),
      old_sigterm_action_()
{
    // 初始化 sigaction 结构体
    std::memset(&old_sigint_action_, 0, sizeof(old_sigint_action_));
    std::memset(&old_sigterm_action_, 0, sizeof(old_sigterm_action_));
}


SignalHandler::~SignalHandler() {
    // 尝试恢复默认信号处理
    if (initialized_) {
        sigaction(SIGINT_SIGNAL, &old_sigint_action_, nullptr);
        sigaction(SIGTERM_SIGNAL, &old_sigterm_action_, nullptr);
    }

    // 清除单例指针
    if (g_instance == this) {
        g_instance = nullptr;
    }
}


// ============================================================================
// 单例访问实现
// ============================================================================

SignalHandler& SignalHandler::instance() {
    // 静态局部变量实现线程安全的懒加载单例
    static SignalHandler instance;
    g_instance = &instance;
    return instance;
}


// ============================================================================
// 初始化方法实现
// ============================================================================

common::result<void, SignalError> SignalHandler::init() {
    std::lock_guard<std::mutex> lock(handler_mutex_);

    if (initialized_) {
        return common::err<void, SignalError>(
            SignalError::AlreadyInitialized
        );
    }

    // 设置新的信号处理动作
    struct sigaction sa;
    std::memset(&sa, 0, sizeof(sa));

    // 使用 sa_sigaction 而不是 sa_handler 以获取更多信息
    sa.sa_sigaction = &SignalHandler::signal_handler_func;
    // SA_RESTART: 让被中断的系统调用自动重启
    // SA_SIGINFO: 使用三参数版本的信号处理函数
    sa.sa_flags = SA_RESTART | SA_SIGINFO;
    // 初始化信号掩码为空（不阻塞任何信号）
    sigemptyset(&sa.sa_mask);

    // 注册 SIGINT 信号处理
    if (sigaction(SIGINT_SIGNAL, &sa, &old_sigint_action_) == -1) {
        return common::err<void, SignalError>(
            SignalError::SigintRegisterFailed
        );
    }

    // 注册 SIGTERM 信号处理
    if (sigaction(SIGTERM_SIGNAL, &sa, &old_sigterm_action_) == -1) {
        // 恢复 SIGINT 的旧处理动作
        sigaction(SIGINT_SIGNAL, &old_sigint_action_, nullptr);
        return common::err<void, SignalError>(
            SignalError::SigtermRegisterFailed
        );
    }

    initialized_ = true;
    return common::ok<SignalError>();
}


bool SignalHandler::is_initialized() const {
    std::lock_guard<std::mutex> lock(handler_mutex_);
    return initialized_;
}


// ============================================================================
// 关闭状态查询实现
// ============================================================================

bool SignalHandler::is_shutdown_requested() const {
    // atomic::load 是线程安全的，不需要额外的锁
    return shutdown_requested_.load(std::memory_order_acquire);
}


void SignalHandler::request_shutdown() {
    handle_signal(0);  // 0 表示手动请求
}


// ============================================================================
// 回调管理实现
// ============================================================================

uint64_t SignalHandler::register_callback(const SignalCallback& callback) {
    if (!callback) {
        return 0;
    }

    std::lock_guard<std::mutex> lock(callbacks_mutex_);

    uint64_t callback_id = ++callback_id_counter_;
    callbacks_[callback_id] = callback;

    return callback_id;
}


uint64_t SignalHandler::register_callback(SignalCallback&& callback) {
    if (!callback) {
        return 0;
    }

    std::lock_guard<std::mutex> lock(callbacks_mutex_);

    uint64_t callback_id = ++callback_id_counter_;
    callbacks_[callback_id] = std::move(callback);

    return callback_id;
}


bool SignalHandler::unregister_callback(uint64_t callback_id) {
    std::lock_guard<std::mutex> lock(callbacks_mutex_);

    const auto& it = callbacks_.find(callback_id);
    if (it != callbacks_.end()) {
        callbacks_.erase(it);
        return true;
    }

    return false;
}


void SignalHandler::clear_callbacks() {
    std::lock_guard<std::mutex> lock(callbacks_mutex_);
    callbacks_.clear();
}


// ============================================================================
// 信号信息获取实现
// ============================================================================

int SignalHandler::get_triggered_signal() const {
    return triggered_signal_.load(std::memory_order_acquire);
}


std::string SignalHandler::get_signal_name(int signal_num) {
    switch (signal_num) {
        case SIGINT_SIGNAL:
            return "SIGINT";
        case SIGTERM_SIGNAL:
            return "SIGTERM";
        case 0:
            return "Manual Request";
        case 1:
            return "SIGHUP";
        case 3:
            return "SIGQUIT";
        case 9:
            return "SIGKILL";
        default:
            return "Unknown (" + std::to_string(signal_num) + ")";
    }
}


std::string SignalHandler::get_error_message(SignalError error) {
    switch (error) {
        case SignalError::AlreadyInitialized:
            return "信号处理器已经初始化";
        case SignalError::SigintRegisterFailed:
            return "注册 SIGINT 信号处理失败";
        case SignalError::SigtermRegisterFailed:
            return "注册 SIGTERM 信号处理失败";
        default:
            return "未知信号错误";
    }
}


// ============================================================================
// 内部信号处理函数实现
// ============================================================================

void SignalHandler::signal_handler_func(int signal_num,
                                         siginfo_t* siginfo,
                                         void* context) {
    (void)siginfo;   // 抑制未使用警告
    (void)context;   // 抑制未使用警告

    // 获取单例实例并处理信号
    // 注意：这里不能使用 instance() 方法，因为可能会在信号处理上下文中
    // 触发构造，而信号处理函数中只能使用可重入的函数
    if (g_instance != nullptr) {
        g_instance->handle_signal(signal_num);
    }
}


void SignalHandler::handle_signal(int signal_num) {
    // 使用递归锁防止信号处理过程中的重入
    std::lock_guard<std::mutex> lock(handler_mutex_);

    // 只处理一次关闭请求
    bool expected = false;
    if (!shutdown_requested_.compare_exchange_strong(expected, true,
                                                       std::memory_order_acq_rel)) {
        // 已经请求关闭，直接返回
        return;
    }

    // 记录触发信号的编号
    triggered_signal_.store(signal_num, std::memory_order_release);

    // 执行所有注册的回调
    execute_callbacks(signal_num);
}


void SignalHandler::execute_callbacks(int signal_num) {
    // 创建回调的副本以避免在持有锁的情况下执行回调
    std::vector<SignalCallback> callbacks_copy;

    {
        std::lock_guard<std::mutex> lock(callbacks_mutex_);
        callbacks_copy.reserve(callbacks_.size());
        for (const auto& pair : callbacks_) {
            callbacks_copy.push_back(pair.second);
        }
    }

    // 在不持有锁的情况下执行回调
    for (const auto& callback : callbacks_copy) {
        try {
            callback(signal_num);
        } catch (const std::exception& e) {
            // 捕获回调中的异常，防止异常逃逸到信号处理函数
            // 在信号处理函数中抛出异常会导致未定义行为
            std::cerr << "信号处理回调异常: " << e.what() << std::endl;
        } catch (...) {
            std::cerr << "信号处理回调发生未知异常" << std::endl;
        }
    }
}


} // namespace signal
} // namespace l2fwd
