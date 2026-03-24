#ifndef L2FWD_COMMON_LOGGER_HPP
#define L2FWD_COMMON_LOGGER_HPP

#include <cstdio>
#include <cstdint>

namespace l2fwd {
namespace common {

/// @brief 日志级别枚举
enum class LogLevel : uint8_t {
    INFO = 1,    ///< 一般信息
    ERROR = 3,   ///< 错误信息
};

/// @brief 全局日志级别（inline 变量，C++17）
inline LogLevel g_log_level = LogLevel::INFO;

/// @brief 日志宏基础实现
#define L2FWD_LOG_IMPL(level, level_str, fmt, ...) \
    do { \
        if (static_cast<uint8_t>(level) >= \
            static_cast<uint8_t>(::l2fwd::common::g_log_level)) { \
            ::std::printf("[%s] " fmt "\n", level_str, ##__VA_ARGS__); \
        } \
    } while (0)

/// @brief 信息级别日志宏
#define L2FWD_LOG_INFO(fmt, ...) \
    L2FWD_LOG_IMPL(::l2fwd::common::LogLevel::INFO, "INFO", fmt, ##__VA_ARGS__)

/// @brief 错误级别日志宏
#define L2FWD_LOG_ERROR(fmt, ...) \
    L2FWD_LOG_IMPL(::l2fwd::common::LogLevel::ERROR, "ERROR", fmt, ##__VA_ARGS__)

} // namespace common
} // namespace l2fwd

#endif // L2FWD_COMMON_LOGGER_HPP
