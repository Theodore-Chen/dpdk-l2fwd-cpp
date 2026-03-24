#ifndef L2FWD_CLI_ARG_PARSER_HPP
#define L2FWD_CLI_ARG_PARSER_HPP


#include <cstdint>
#include <string>
#include <vector>

#include "common/result.hpp"


namespace l2fwd {
namespace cli {


// ============================================================================
// 错误类型定义
// ============================================================================

/// @brief 参数解析错误类型
enum class ArgParseErrorCode {
    missing_portmask_value,      ///< -p 参数缺少值
    invalid_portmask,            ///< 无效的端口掩码格式
    missing_queues_value,        ///< -q 参数缺少值
    invalid_queues_range,        ///< 队列数量超出范围
    invalid_queues_format,       ///< 队列数量格式错误
    missing_stats_period_value,  ///< -T 参数缺少值
    invalid_stats_period,        ///< 统计周期必须大于 0
    invalid_stats_period_format, ///< 统计周期格式错误
    missing_portmap_value,       ///< --portmap 参数缺少值
    unknown_argument             ///< 未知参数
};

/// @brief 参数解析错误
struct ArgParseError {
    ArgParseErrorCode code;      ///< 错误码
    std::string message;         ///< 错误消息

    /// @brief 构造函数
    ArgParseError(ArgParseErrorCode c, std::string msg)
        : code(c), message(std::move(msg)) {}
};


// ============================================================================
// 应用配置结构体
// ============================================================================

/// @brief 应用参数配置结构
/// 包含所有命令行可配置的应用参数
struct AppConfig {
    /// @brief 端口掩码（十六进制字符串）
    /// 如 "0x1" 表示端口 0，"0x3" 表示端口 0 和 1
    std::string portmask = "0x1";

    /// @brief 每个端口的队列数量
    uint16_t n_queues = 1;

    /// @brief 统计打印周期（秒）
    uint32_t stats_period = 10;

    /// @brief 是否禁用 MAC 地址更新
    bool no_mac_updating = false;

    /// @brief 端口映射配置
    /// 格式: "[port,queue]"
    std::string portmap = "";

    /// @brief DPDK EAL 参数（在 -- 之前的参数）
    std::vector<std::string> eal_args;

    /// @brief 应用是否应该显示帮助信息
    bool show_help = false;

    /// @brief 应用是否应该显示版本信息
    bool show_version = false;
};


// ============================================================================
// 参数解析器类
// ============================================================================

/// @brief 命令行参数解析器
///
/// 功能：
/// - 分离 DPDK EAL 参数和应用参数（使用 -- 分隔）
/// - 解析应用特定参数（-p, -q, -T, --no-mac-updating, --portmap）
/// - 参数验证和错误提示
/// - 生成帮助信息
///
/// 使用示例：
/// @code
/// int main(int argc, char* argv[]) {
///     l2fwd::cli::ArgParser parser;
///     l2fwd::cli::AppConfig config = parser.parse(argc, argv);
///
///     if (config.show_help) {
///         parser.print_help();
///         return 0;
///     }
///
///     // 使用 config.eal_args 初始化 DPDK EAL
///     // 使用其他配置参数...
/// }
/// @endcode
class ArgParser {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 默认构造函数
    ArgParser() = default;


    /// @brief 默认析构函数
    ~ArgParser() = default;


    /// @brief 禁止拷贝
    ArgParser(const ArgParser&) = delete;


    /// @brief 禁止拷贝赋值
    ArgParser& operator=(const ArgParser&) = delete;


    // ========================================================================
    // 解析方法
    // ========================================================================

    /// @brief 解析命令行参数
    ///
    /// @param argc 参数个数
    /// @param argv 参数数组
    /// @return 解析后的应用配置，失败时返回 ArgParseError
    common::result<AppConfig, ArgParseError> parse(int argc, char* argv[]);


    /// @brief 解析命令行参数（字符串向量形式）
    ///
    /// @param args 参数向量
    /// @return 解析后的应用配置，失败时返回 ArgParseError
    common::result<AppConfig, ArgParseError> parse(const std::vector<std::string>& args);


    // ========================================================================
    // 帮助信息方法
    // ========================================================================

    /// @brief 打印帮助信息到标准输出
    void print_help() const;


    /// @brief 获取帮助信息字符串
    /// @return 帮助信息字符串
    std::string get_help_text() const;


    /// @brief 打印版本信息到标准输出
    void print_version() const;


    /// @brief 获取版本信息字符串
    /// @return 版本信息字符串
    std::string get_version_text() const;


private:
    /// @brief 程序名称（从 argv[0] 提取）
    std::string program_name_;

    /// @brief 应用版本号
    static const char* const VERSION;

    /// @brief 解析应用参数
    /// @param args 应用参数向量
    /// @param config 输出配置
    /// @return 解析成功返回 ok()，失败返回 ArgParseError
    common::result<void, ArgParseError> parse_app_args(
        const std::vector<std::string>& args, AppConfig& config);

    /// @brief 验证端口掩码格式
    /// @param mask 端口掩码字符串
    /// @return 是否有效
    bool validate_portmask(const std::string& mask) const;

    /// @brief 验证队列数
    /// @param nq 队列数
    /// @return 是否有效
    bool validate_queues(uint16_t nq) const;

    /// @brief 验证统计周期
    /// @param period 周期（秒）
    /// @return 是否有效
    bool validate_stats_period(uint32_t period) const;

    /// @brief 解析十六进制字符串为整数
    /// @param hex_str 十六进制字符串
    /// @return 解析后的整数
    uint64_t parse_hex(const std::string& hex_str) const noexcept;
};


} // namespace cli
} // namespace l2fwd


#endif // L2FWD_CLI_ARG_PARSER_HPP
