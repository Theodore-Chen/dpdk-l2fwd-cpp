#ifndef L2FWD_COMMON_LOGGER_HPP
#define L2FWD_COMMON_LOGGER_HPP


#include <cstdio>
#include <cstdint>


namespace l2fwd {
namespace common {


// ============================================================================
// 日志级别定义
// ============================================================================

/// @brief 日志级别枚举
enum class LogLevel : uint8_t {
    DEBUG = 0,   ///< 调试信息
    INFO = 1,    ///< 一般信息
    WARN = 2,    ///< 警告信息
    ERROR = 3,   ///< 错误信息
    FATAL = 4    ///< 致命错误
};


/// @brief 全局日志级别
/// 默认为 INFO，可通过 set_log_level() 修改
extern LogLevel g_log_level;


// ============================================================================
// 日志级别设置接口
// ============================================================================

/// @brief 设置全局日志级别
/// @param level 要设置的日志级别
inline void set_log_level(LogLevel level) noexcept {
    g_log_level = level;
}


/// @brief 获取当前全局日志级别
/// @return 当前日志级别
inline LogLevel get_log_level() noexcept {
    return g_log_level;
}


// ============================================================================
// 日志宏定义
// ============================================================================

/// @brief 日志宏基础实现
#define L2FWD_LOG_IMPL(level, level_str, fmt, ...) \
    do { \
        if (static_cast<uint8_t>(level) >= \
            static_cast<uint8_t>(::l2fwd::common::g_log_level)) { \
            ::std::printf("[%s] %s:%d: " fmt "\n", \
                level_str, __FILE__, __LINE__, ##__VA_ARGS__); \
        } \
    } while (0)


/// @brief 调试级别日志宏
#define L2FWD_LOG_DEBUG(fmt, ...) \
    L2FWD_LOG_IMPL(::l2fwd::common::LogLevel::DEBUG, "DEBUG", fmt, ##__VA_ARGS__)


/// @brief 信息级别日志宏
#define L2FWD_LOG_INFO(fmt, ...) \
    L2FWD_LOG_IMPL(::l2fwd::common::LogLevel::INFO, "INFO", fmt, ##__VA_ARGS__)


/// @brief 警告级别日志宏
#define L2FWD_LOG_WARN(fmt, ...) \
    L2FWD_LOG_IMPL(::l2fwd::common::LogLevel::WARN, "WARN", fmt, ##__VA_ARGS__)


/// @brief 错误级别日志宏
#define L2FWD_LOG_ERROR(fmt, ...) \
    L2FWD_LOG_IMPL(::l2fwd::common::LogLevel::ERROR, "ERROR", fmt, ##__VA_ARGS__)


/// @brief 致命错误级别日志宏
#define L2FWD_LOG_FATAL(fmt, ...) \
    do { \
        L2FWD_LOG_IMPL(::l2fwd::common::LogLevel::FATAL, "FATAL", fmt, ##__VA_ARGS__); \
        ::std::abort(); \
    } while (0)


// ============================================================================
// 条件日志宏
// ============================================================================

/// @brief 条件调试日志宏
#define L2FWD_LOG_DEBUG_IF(condition, fmt, ...) \
    do { \
        if (condition) { \
            L2FWD_LOG_DEBUG(fmt, ##__VA_ARGS__); \
        } \
    } while (0)


/// @brief 条件警告日志宏
#define L2FWD_LOG_WARN_IF(condition, fmt, ...) \
    do { \
        if (condition) { \
            L2FWD_LOG_WARN(fmt, ##__VA_ARGS__); \
        } \
    } while (0)


/// @brief 条件错误日志宏
#define L2FWD_LOG_ERROR_IF(condition, fmt, ...) \
    do { \
        if (condition) { \
            L2FWD_LOG_ERROR(fmt, ##__VA_ARGS__); \
        } \
    } while (0)


} // namespace common
} // namespace l2fwd


#endif // L2FWD_COMMON_LOGGER_HPP
