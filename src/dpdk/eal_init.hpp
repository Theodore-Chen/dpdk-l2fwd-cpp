#ifndef L2FWD_DPDK_EAL_INIT_HPP
#define L2FWD_DPDK_EAL_INIT_HPP


#include <stdexcept>
#include <string>
#include <vector>


// DPDK EAL 头文件
extern "C" {
#include <rte_eal.h>
}


namespace l2fwd {
namespace dpdk {


// ============================================================================
// 异常类型定义
// ============================================================================

/// @brief EAL 初始化异常基类
class EalException : public std::runtime_error {
public:
    explicit EalException(const std::string& msg)
        : std::runtime_error(msg) {}
};


/// @brief EAL 初始化失败异常
class InitFailureException : public EalException {
public:
    explicit InitFailureException(const std::string& msg)
        : EalException(msg) {}
};


/// @brief EAL 重复初始化异常
class AlreadyInitializedException : public EalException {
public:
    explicit AlreadyInitializedException(const std::string& msg)
        : EalException(msg) {}
};


/// @brief EAL 参数无效异常
class InvalidArgumentsException : public EalException {
public:
    explicit InvalidArgumentsException(const std::string& msg)
        : EalException(msg) {}
};


// ============================================================================
// EAL 初始化器类
// ============================================================================

/// @brief DPDK EAL 初始化器（RAII 风格）
///
/// 功能：
/// - 封装 rte_eal_init 和 rte_eal_cleanup 调用
/// - RAII 风格确保资源正确释放
/// - 支持自定义 EAL 参数
/// - 防止重复初始化
/// - 提供初始化状态查询
///
/// 使用示例：
/// @code
/// // 使用默认参数初始化
/// {
///     l2fwd::dpdk::EalInitializer eal;
///     // EAL 已初始化
/// } // 析构时自动清理
///
/// // 使用自定义参数初始化
/// {
///     std::vector<std::string> args = {
///         "program_name",
///         "-c", "0xf",       // 使用 core 0-3
///         "-n", "4",         // 4 个内存通道
///         "--proc-type", "auto"
///     };
///     l2fwd::dpdk::EalInitializer eal(args);
/// }
/// @endcode
class EalInitializer {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 默认构造函数
    /// 使用默认 EAL 参数初始化：
    /// - 程序名设为 "l2fwd"
    /// - 核心掩码设为 0x1（使用 core 0）
    /// - 内存通道数设为 1
    /// @throws InitFailureException EAL 初始化失败
    /// @throws AlreadyInitializedException EAL 已经初始化
    EalInitializer();

    /// @brief 使用自定义参数构造
    /// @param args EAL 参数列表（第一个元素应为程序名）
    /// @throws InitFailureException EAL 初始化失败
    /// @throws AlreadyInitializedException EAL 已经初始化
    /// @throws InvalidArgumentsException 参数无效
    explicit EalInitializer(const std::vector<std::string>& args);

    /// @brief 禁止拷贝
    EalInitializer(const EalInitializer&) = delete;

    /// @brief 禁止拷贝赋值
    EalInitializer& operator=(const EalInitializer&) = delete;

    /// @brief 禁止移动
    EalInitializer(EalInitializer&&) = delete;

    /// @brief 禁止移动赋值
    EalInitializer& operator=(EalInitializer&&) = delete;

    /// @brief 析构函数
    /// 自动调用 rte_eal_cleanup 清理资源
    ~EalInitializer();


    // ========================================================================
    // 状态查询
    // ========================================================================

    /// @brief 检查 EAL 是否已成功初始化
    /// @return true 已初始化，false 未初始化
    bool is_initialized() const;

    /// @brief 获取用于初始化的参数数量
    /// @return 参数数量
    int get_argc() const;

    /// @brief 获取用于初始化的参数列表
    /// @return 参数列表的副本
    std::vector<std::string> get_args() const;


    // ========================================================================
    // 静态工具方法
    // ========================================================================

    /// @brief 检查 EAL 是否已在进程中初始化
    /// 注意：此方法检查全局 EAL 状态，而非实例状态
    /// @return true EAL 已初始化，false 未初始化
    static bool is_eal_global_initialized();


private:
    // ========================================================================
    // 内部初始化方法
    // ========================================================================

    /// @brief 内部初始化实现
    /// @param args EAL 参数列表
    void initialize(const std::vector<std::string>& args);

    /// @brief 转换字符串参数为 C 风格参数数组
    /// @param args 字符串参数列表
    /// @return C 风格参数数组
    std::vector<char*> convert_args(const std::vector<std::string>& args);


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief 初始化是否成功
    bool initialized_;

    /// @brief EAL 参数数量
    int argc_;

    /// @brief EAL 参数列表（保持副本用于查询）
    std::vector<std::string> args_;

    /// @brief C 风格参数数组（用于传递给 rte_eal_init）
    std::vector<char*> argv_;
};


} // namespace dpdk
} // namespace l2fwd


#endif // L2FWD_DPDK_EAL_INIT_HPP
