#ifndef L2FWD_DPDK_EAL_INIT_HPP
#define L2FWD_DPDK_EAL_INIT_HPP


#include <string>
#include <vector>

#include "common/result.hpp"


// DPDK EAL 头文件
extern "C" {
#include <rte_eal.h>
}


namespace l2fwd {
namespace dpdk {


// ============================================================================
// 错误类型定义
// ============================================================================

/// @brief EAL 初始化错误类型
enum class EalError {
    /// EAL 已经初始化
    already_initialized,
    /// 参数列表为空
    empty_args,
    /// EAL 初始化失败
    init_failed,
};


/// @brief 获取 EAL 错误描述
/// @param error 错误类型
/// @return 错误描述字符串
inline const char* get_error_message(EalError error) noexcept {
    switch (error) {
        case EalError::already_initialized:
            return "EAL 已经初始化，不能重复初始化";
        case EalError::empty_args:
            return "EAL 参数列表不能为空";
        case EalError::init_failed:
            return "EAL 初始化失败";
        default:
            return "未知错误";
    }
}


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
/// auto result = l2fwd::dpdk::EalInitializer::create();
/// if (result.is_err()) {
///     // 处理错误
///     return;
/// }
/// l2fwd::dpdk::EalInitializer eal = std::move(result).unwrap();
///
/// // 使用自定义参数初始化
/// std::vector<std::string> args = {
///     "program_name",
///     "-c", "0xf",       // 使用 core 0-3
///     "-n", "4",         // 4 个内存通道
///     "--proc-type", "auto"
/// };
/// auto result = l2fwd::dpdk::EalInitializer::create(args);
/// if (result.is_err()) {
///     // 处理错误
///     return;
/// }
/// l2fwd::dpdk::EalInitializer eal = std::move(result).unwrap();
/// @endcode
class EalInitializer {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 默认构造函数（已删除，使用 create() 工厂方法）
    EalInitializer() = delete;

    /// @brief 禁止拷贝
    EalInitializer(const EalInitializer&) = delete;

    /// @brief 禁止拷贝赋值
    EalInitializer& operator=(const EalInitializer&) = delete;

    /// @brief 移动构造函数
    EalInitializer(EalInitializer&&) noexcept;

    /// @brief 禁止移动赋值
    EalInitializer& operator=(EalInitializer&&) = delete;

    /// @brief 析构函数
    /// 自动调用 rte_eal_cleanup 清理资源
    ~EalInitializer();


    // ========================================================================
    // 工厂方法
    // ========================================================================

    /// @brief 使用默认参数创建 EalInitializer
    /// 使用默认 EAL 参数：
    /// - 程序名设为 "l2fwd"
    /// - 核心掩码设为 0x1（使用 core 0）
    /// - 内存通道数设为 1
    /// @return 成功返回 EalInitializer，失败返回 EalError
    static l2fwd::common::result<EalInitializer, EalError> create();

    /// @brief 使用自定义参数创建 EalInitializer
    /// @param args EAL 参数列表（第一个元素应为程序名）
    /// @return 成功返回 EalInitializer，失败返回 EalError
    static l2fwd::common::result<EalInitializer, EalError> create(
        const std::vector<std::string>& args);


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
    // 私有构造函数（仅由工厂方法使用）
    // ========================================================================

    /// @brief 私有构造函数
    /// @param args EAL 参数列表
    explicit EalInitializer(const std::vector<std::string>& args);


    // ========================================================================
    // 内部初始化方法
    // ========================================================================

    /// @brief 内部初始化实现
    /// @param args EAL 参数列表
    /// @return 成功返回 void，失败返回 EalError
    l2fwd::common::result<void, EalError> initialize(
        const std::vector<std::string>& args);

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
