#ifndef L2FWD_APP_APP_CONTEXT_HPP
#define L2FWD_APP_APP_CONTEXT_HPP


#include <cstdint>
#include <string>
#include <stdexcept>


namespace l2fwd {
namespace app {


/// @brief 运行时配置验证异常
class ConfigValidationException : public std::runtime_error {
public:
    explicit ConfigValidationException(const std::string& msg)
        : std::runtime_error(msg) {}
};


/// @brief 应用运行时配置
///
/// 简洁的应用上下文容器，存储 l2fwd 的运行时配置。
/// 使用聚合初始化构造，提供验证接口。
struct AppContext {
    /// @brief 端口掩码，每个 bit 代表一个启用端口
    uint32_t port_mask;

    /// @brief 每个 lcore 的队列数量
    uint16_t queues_per_lcore;

    /// @brief 统计打印周期（毫秒）
    uint32_t stats_period_ms;

    /// @brief 是否启用 MAC 地址更新
    bool mac_updating;

    /// @brief 获取默认配置
    static AppContext get_default() {
        return AppContext{
            0x1,                // port_mask: 端口 0
            1,                  // queues_per_lcore
            10000,              // stats_period_ms: 10 秒
            true                // mac_updating
        };
    }

    /// @brief 验证配置是否有效
    /// @throws ConfigValidationException 配置无效时抛出
    void validate() const;

    /// @brief 获取配置摘要字符串
    /// @return 配置摘要信息
    std::string get_summary() const;
};


} // namespace app
} // namespace l2fwd


#endif // L2FWD_APP_APP_CONTEXT_HPP
