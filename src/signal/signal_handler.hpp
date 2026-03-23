#ifndef L2FWD_SIGNAL_SIGNAL_HANDLER_HPP
#define L2FWD_SIGNAL_SIGNAL_HANDLER_HPP


#include <atomic>
#include <cstdint>
#include <csignal>
#include <functional>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>


namespace l2fwd {
namespace signal {


// ============================================================================
// 异常类型定义
// ============================================================================

/// @brief 信号处理异常基类
class SignalException : public std::runtime_error {
public:
    explicit SignalException(const std::string& msg)
        : std::runtime_error(msg) {}
};


/// @brief 信号注册失败异常
class RegistrationException : public SignalException {
public:
    explicit RegistrationException(const std::string& msg)
        : SignalException(msg) {}
};


/// @brief 信号处理已初始化异常
/// 尝试重复初始化信号处理时抛出
class AlreadyInitializedException : public SignalException {
public:
    explicit AlreadyInitializedException(const std::string& msg)
        : SignalException(msg) {}
};


// ============================================================================
// 回调函数类型定义
// ============================================================================

/// @brief 信号回调函数类型
/// @param signal_num 接收到的信号编号
using SignalCallback = std::function<void(int signal_num)>;


// ============================================================================
// 支持的信号类型常量
// ============================================================================

/// @brief SIGINT 信号编号（中断信号，通常由 Ctrl+C 触发）
constexpr int SIGINT_SIGNAL = 2;

/// @brief SIGTERM 信号编号（终止信号）
constexpr int SIGTERM_SIGNAL = 15;


// ============================================================================
// 信号处理器类
// ============================================================================

/// @brief 信号处理管理类（单例模式）
///
/// 功能：
/// - 捕获 SIGINT 和 SIGTERM 信号
/// - 设置全局关闭标志
/// - 支持自定义信号处理回调
/// - 线程安全的信号处理
/// - 使用 sigaction 替代 signal 以获得更可靠的行为
///
/// 使用示例：
/// @code
/// // 初始化信号处理
/// l2fwd::signal::SignalHandler::instance().init();
///
/// // 注册自定义回调
/// l2fwd::signal::SignalHandler::instance().register_callback(
///     [](int signal_num) {
///         std::cout << "Received signal: " << signal_num << std::endl;
///     }
/// );
///
/// // 在主循环中检查关闭状态
/// while (!l2fwd::signal::SignalHandler::instance().is_shutdown_requested()) {
///     // 执行工作...
/// }
///
/// // 手动触发关闭
/// l2fwd::signal::SignalHandler::instance().request_shutdown();
/// @endcode
class SignalHandler {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 析构函数
    ~SignalHandler();

    /// @brief 禁止拷贝
    SignalHandler(const SignalHandler&) = delete;

    /// @brief 禁止拷贝赋值
    SignalHandler& operator=(const SignalHandler&) = delete;

    /// @brief 禁止移动
    SignalHandler(SignalHandler&&) = delete;

    /// @brief 禁止移动赋值
    SignalHandler& operator=(SignalHandler&&) = delete;


    // ========================================================================
    // 单例访问
    // ========================================================================

    /// @brief 获取 SignalHandler 单例实例
    /// @return 单例实例的引用
    static SignalHandler& instance();


    // ========================================================================
    // 初始化方法
    // ========================================================================

    /// @brief 初始化信号处理器
    /// 注册 SIGINT 和 SIGTERM 信号处理函数
    /// @throws RegistrationException 信号注册失败时抛出
    /// @throws AlreadyInitializedException 重复初始化时抛出
    void init();

    /// @brief 检查信号处理器是否已初始化
    /// @return true 已初始化，false 未初始化
    bool is_initialized() const;


    // ========================================================================
    // 关闭状态查询
    // ========================================================================

    /// @brief 检查是否收到关闭请求
    /// 线程安全方法，可在任何线程调用
    /// @return true 收到关闭请求，false 未收到
    bool is_shutdown_requested() const;

    /// @brief 手动请求关闭
    /// 设置关闭标志并执行所有回调
    void request_shutdown();


    // ========================================================================
    // 回调管理
    // ========================================================================

    /// @brief 注册信号处理回调函数
    /// 线程安全方法，可在任何线程调用
    /// @param callback 回调函数，接收信号编号作为参数
    /// @return 回调 ID，用于后续注销
    uint64_t register_callback(const SignalCallback& callback);

    /// @brief 注册信号处理回调函数（移动语义）
    /// 线程安全方法，可在任何线程调用
    /// @param callback 回调函数，接收信号编号作为参数
    /// @return 回调 ID，用于后续注销
    uint64_t register_callback(SignalCallback&& callback);

    /// @brief 注销信号处理回调函数
    /// 线程安全方法，可在任何线程调用
    /// @param callback_id 要注销的回调 ID
    /// @return true 成功注销，false 回调 ID 不存在
    bool unregister_callback(uint64_t callback_id);

    /// @brief 清除所有回调函数
    /// 线程安全方法，可在任何线程调用
    void clear_callbacks();


    // ========================================================================
    // 信号信息获取
    // ========================================================================

    /// @brief 获取触发关闭的信号编号
    /// @return 信号编号，如果没有信号触发则返回 0
    int get_triggered_signal() const;

    /// @brief 获取信号名称字符串
    /// @param signal_num 信号编号
    /// @return 信号名称字符串
    static std::string get_signal_name(int signal_num);


private:
    // ========================================================================
    // 构造函数（私有）
    // ========================================================================

    /// @brief 默认构造函数（私有，实现单例模式）
    SignalHandler();


    // ========================================================================
    // 内部信号处理函数
    // ========================================================================

    /// @brief 静态信号处理函数（由 sigaction 调用）
    /// @param signal_num 接收到的信号编号
    /// @param siginfo 信号信息
    /// @param context 上下文信息
    static void signal_handler_func(int signal_num,
                                     siginfo_t* siginfo,
                                     void* context);

    /// @brief 内部处理逻辑
    /// @param signal_num 接收到的信号编号
    void handle_signal(int signal_num);

    /// @brief 执行所有注册的回调
    /// @param signal_num 触发的信号编号
    void execute_callbacks(int signal_num);


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief 是否已初始化
    bool initialized_;

    /// @brief 关闭请求标志（原子操作，线程安全）
    std::atomic<bool> shutdown_requested_;

    /// @brief 触发关闭的信号编号
    std::atomic<int> triggered_signal_;

    /// @brief 回调 ID 计数器
    std::atomic<uint64_t> callback_id_counter_;

    /// @brief 回调列表互斥锁
    mutable std::mutex callbacks_mutex_;

    /// @brief 信号处理互斥锁（防止重入）
    mutable std::mutex handler_mutex_;

    /// @brief 回调函数列表
    std::map<uint64_t, SignalCallback> callbacks_;

    /// @brief 旧 SIGINT 信号处理动作
    struct sigaction old_sigint_action_;

    /// @brief 旧 SIGTERM 信号处理动作
    struct sigaction old_sigterm_action_;
};


} // namespace signal
} // namespace l2fwd


#endif // L2FWD_SIGNAL_SIGNAL_HANDLER_HPP
