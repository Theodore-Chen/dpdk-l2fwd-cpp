#ifndef L2FWD_CONFIG_RUNTIME_CONFIG_HPP
#define L2FWD_CONFIG_RUNTIME_CONFIG_HPP


#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <stdexcept>


namespace l2fwd {
namespace config {


// ============================================================================
// 异常类型定义
// ============================================================================

/// @brief 配置异常基类
class ConfigException : public std::runtime_error {
public:
    explicit ConfigException(const std::string& msg)
        : std::runtime_error(msg) {}
};


/// @brief 配置验证失败异常
class ValidationException : public ConfigException {
public:
    explicit ValidationException(const std::string& msg)
        : ConfigException(msg) {}
};


/// @brief 配置只读异常
/// 尝试修改只读配置时抛出
class ReadOnlyException : public ConfigException {
public:
    explicit ReadOnlyException(const std::string& msg)
        : ConfigException(msg) {}
};


// ============================================================================
// 默认值常量定义
// ============================================================================

/// @brief 默认端口掩码（端口 0）
constexpr uint32_t DEFAULT_PORT_MASK = 0x1;


/// @brief 默认队列数量
constexpr uint16_t DEFAULT_QUEUE_COUNT = 1;


/// @brief 默认统计打印周期（秒）
constexpr uint32_t DEFAULT_STATS_PERIOD = 10;


/// @brief 默认 MAC 地址更新开关
constexpr bool DEFAULT_MAC_UPDATING = true;


/// @brief 最大统计周期（秒）
constexpr uint32_t MAX_STATS_PERIOD = 3600;


/// @brief 最小统计周期（秒）
constexpr uint32_t MIN_STATS_PERIOD = 1;


// ============================================================================
// 运行时配置类
// ============================================================================

/// @brief 运行时配置管理类
///
/// 功能：
/// - 存储运行时配置项
/// - 提供线程安全的配置访问
/// - 支持配置验证
/// - 支持默认值设置
///
/// 使用示例：
/// @code
/// l2fwd::config::RuntimeConfig config;
///
/// // 设置配置
/// config.set_port_mask(0x3);
/// config.set_queue_count(2);
/// config.set_stats_period(5);
/// config.set_mac_updating(false);
///
/// // 验证配置
/// bool valid = config.validate();
///
/// // 获取配置（线程安全）
/// uint32_t mask = config.get_port_mask();
/// uint16_t queues = config.get_queue_count();
/// @endcode
class RuntimeConfig {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 默认构造函数
    /// 使用默认值初始化所有配置项
    RuntimeConfig();


    /// @brief 析构函数
    ~RuntimeConfig();


    /// @brief 禁止拷贝
    RuntimeConfig(const RuntimeConfig&) = delete;


    /// @brief 禁止拷贝赋值
    RuntimeConfig& operator=(const RuntimeConfig&) = delete;


    // ========================================================================
    // 端口掩码配置
    // ========================================================================

    /// @brief 设置端口掩码
    /// @param mask 端口掩码值
    /// @throws ValidationException 掩码值无效时抛出
    void set_port_mask(uint32_t mask);


    /// @brief 获取端口掩码（线程安全）
    /// @return 端口掩码值
    uint32_t get_port_mask() const;


    // ========================================================================
    // 队列数量配置
    // ========================================================================

    /// @brief 设置每个端口的队列数量
    /// @param count 队列数量
    /// @throws ValidationException 队列数量无效时抛出
    void set_queue_count(uint16_t count);


    /// @brief 获取每个端口的队列数量（线程安全）
    /// @return 队列数量
    uint16_t get_queue_count() const;


    // ========================================================================
    // 统计周期配置
    // ========================================================================

    /// @brief 设置统计打印周期
    /// @param period 周期（秒）
    /// @throws ValidationException 周期值无效时抛出
    void set_stats_period(uint32_t period);


    /// @brief 获取统计打印周期（线程安全）
    /// @return 周期（秒）
    uint32_t get_stats_period() const;


    // ========================================================================
    // MAC 地址更新配置
    // ========================================================================

    /// @brief 设置是否启用 MAC 地址更新
    /// @param enabled true 启用，false 禁用
    void set_mac_updating(bool enabled);


    /// @brief 获取 MAC 地址更新开关状态（线程安全）
    /// @return true 启用，false 禁用
    bool get_mac_updating() const;


    // ========================================================================
    // 端口映射配置
    // ========================================================================

    /// @brief 设置端口映射
    /// @param mapping 端口映射表（物理端口 -> 逻辑端口）
    void set_port_mapping(const std::map<uint16_t, uint16_t>& mapping);


    /// @brief 设置单个端口映射
    /// @param physical_port 物理端口 ID
    /// @param logical_port 逻辑端口 ID
    void set_port_mapping(uint16_t physical_port, uint16_t logical_port);


    /// @brief 获取端口映射（线程安全）
    /// @return 端口映射表的副本
    std::map<uint16_t, uint16_t> get_port_mapping() const;


    /// @brief 获取指定物理端口的逻辑端口映射（线程安全）
    /// @param physical_port 物理端口 ID
    /// @param[out] logical_port 输出的逻辑端口 ID
    /// @return true 找到映射，false 未找到
    bool get_port_mapping(uint16_t physical_port, uint16_t& logical_port) const;


    /// @brief 清除端口映射
    void clear_port_mapping();


    // ========================================================================
    // 配置验证
    // ========================================================================

    /// @brief 验证当前配置是否有效
    /// @return true 配置有效，false 配置无效
    bool validate() const;


    /// @brief 验证当前配置并抛出异常
    /// @throws ValidationException 配置无效时抛出
    void validate_or_throw() const;


    /// @brief 验证端口掩码
    /// @param mask 端口掩码
    /// @return true 有效，false 无效
    static bool validate_port_mask(uint32_t mask);


    /// @brief 验证队列数量
    /// @param count 队列数量
    /// @return true 有效，false 无效
    static bool validate_queue_count(uint16_t count);


    /// @brief 验证统计周期
    /// @param period 统计周期
    /// @return true 有效，false 无效
    static bool validate_stats_period(uint32_t period);


    // ========================================================================
    // 配置重置
    // ========================================================================

    /// @brief 重置所有配置为默认值
    void reset();


    /// @brief 获取配置摘要字符串（线程安全）
    /// @return 配置摘要信息
    std::string get_summary() const;


private:
    /// @brief 互斥锁，保护所有配置项的访问
    mutable std::mutex mutex_;

    /// @brief 端口掩码
    uint32_t port_mask_;

    /// @brief 每个端口的队列数量
    uint16_t queue_count_;

    /// @brief 统计打印周期（秒）
    uint32_t stats_period_;

    /// @brief 是否启用 MAC 地址更新
    bool mac_updating_;

    /// @brief 端口映射表（物理端口 -> 逻辑端口）
    std::map<uint16_t, uint16_t> port_mapping_;

    /// @brief 验证端口掩码（非静态，内部使用）
    /// @param mask 端口掩码
    /// @param error_msg 输出错误信息
    /// @return true 有效，false 无效
    bool do_validate_port_mask(uint32_t mask, std::string& error_msg) const;

    /// @brief 验证队列数量（非静态，内部使用）
    /// @param count 队列数量
    /// @param error_msg 输出错误信息
    /// @return true 有效，false 无效
    bool do_validate_queue_count(uint16_t count, std::string& error_msg) const;

    /// @brief 验证统计周期（非静态，内部使用）
    /// @param period 统计周期
    /// @param error_msg 输出错误信息
    /// @return true 有效，false 无效
    bool do_validate_stats_period(uint32_t period, std::string& error_msg) const;
};


} // namespace config
} // namespace l2fwd


#endif // L2FWD_CONFIG_RUNTIME_CONFIG_HPP
