#ifndef L2FWD_CORE_PORT_MANAGER_HPP
#define L2FWD_CORE_PORT_MANAGER_HPP


#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "common/types.hpp"
#include "common/constants.hpp"
#include "dpdk/ethdev.hpp"
#include "dpdk/mempool.hpp"


namespace l2fwd {
namespace core {


// ============================================================================
// 常量定义
// ============================================================================

namespace {
    /// @brief 默认链路启动超时时间（毫秒）
    constexpr uint32_t DEFAULT_LINK_UP_TIMEOUT_MS = 10000;

    /// @brief 链路状态检查间隔（毫秒）
    constexpr uint32_t LINK_CHECK_INTERVAL_MS = 100;

    /// @brief 最大链路检查次数
    constexpr uint32_t MAX_LINK_CHECKS =
        DEFAULT_LINK_UP_TIMEOUT_MS / LINK_CHECK_INTERVAL_MS;
} // namespace


// ============================================================================
// 异常类型定义
// ============================================================================

/// @brief 端口管理器异常基类
class PortManagerException : public std::runtime_error {
public:
    explicit PortManagerException(const std::string& msg)
        : std::runtime_error(msg) {}
};


/// @brief 端口初始化失败异常
class PortInitException : public PortManagerException {
public:
    explicit PortInitException(const std::string& msg)
        : PortManagerException(msg) {}
};


/// @brief 端口已存在异常
class PortExistsException : public PortManagerException {
public:
    explicit PortExistsException(const std::string& msg)
        : PortManagerException(msg) {}
};


/// @brief 端口不存在异常
class PortNotFoundException : public PortManagerException {
public:
    explicit PortNotFoundException(const std::string& msg)
        : PortManagerException(msg) {}
};


/// @brief MAC 地址获取失败异常
class MacAddrException : public PortManagerException {
public:
    explicit MacAddrException(const std::string& msg)
        : PortManagerException(msg) {}
};


// ============================================================================
// 端口信息结构
// ============================================================================

/// @brief 端口配置参数
struct PortManagerConfig {
    /// @brief RX 队列数量
    uint16_t nb_rx_queues;

    /// @brief TX 队列数量
    uint16_t nb_tx_queues;

    /// @brief RX 描述符数量
    uint16_t rx_desc_count;

    /// @brief TX 描述符数量
    uint16_t tx_desc_count;

    /// @brief 链路启动超时时间（毫秒）
    uint32_t link_up_timeout_ms;

    /// @brief 是否启用 promiscuous 模式
    bool promiscuous_enabled;

    /// @brief 默认构造函数
    PortManagerConfig()
        : nb_rx_queues(common::DEFAULT_RX_QUEUES),
          nb_tx_queues(common::DEFAULT_TX_QUEUES),
          rx_desc_count(common::RX_DESC_PER_QUEUE),
          tx_desc_count(common::TX_DESC_PER_QUEUE),
          link_up_timeout_ms(DEFAULT_LINK_UP_TIMEOUT_MS),
          promiscuous_enabled(false) {}
};


/// @brief 端口状态信息
struct PortStatus {
    /// @brief 端口 ID
    common::port_id port_id;

    /// @brief 端口是否已初始化
    bool initialized;

    /// @brief 端口是否已启动
    bool started;

    /// @brief 链路是否启用
    bool link_up;

    /// @brief 链路速度（Mbps）
    uint32_t link_speed;

    /// @brief MAC 地址字符串
    std::string mac_addr;

    /// @brief promiscuous 模式是否启用
    bool promiscuous_mode;

    /// @brief 默认构造函数
    PortStatus()
        : port_id(common::INVALID_PORT_ID),
          initialized(false),
          started(false),
          link_up(false),
          link_speed(0),
          mac_addr(""),
          promiscuous_mode(false) {}
};


// ============================================================================
// PortManager 类
// ============================================================================

/// @brief 端口管理器类
///
/// 功能：
/// - 管理所有以太网端口的初始化和配置
/// - 提供端口信息查询接口
/// - 提供 promiscuous 模式控制
/// - 提供端口启停控制
/// - 管理端口与内存池的关联
///
/// 使用示例：
/// @code
/// // 创建端口管理器
/// l2fwd::core::PortManager port_manager;
///
/// // 添加并初始化端口
/// l2fwd::core::PortManagerConfig config;
/// config.nb_rx_queues = 1;
/// config.nb_tx_queues = 1;
/// port_manager.init_port(0, mempool, config);
///
/// // 启动所有端口
/// port_manager.start_all_ports();
///
/// // 获取端口 MAC 地址
/// l2fwd::dpdk::MacAddr mac = port_manager.get_mac_addr(0);
///
/// // 启用 promiscuous 模式
/// port_manager.promiscuous_enable(0);
///
/// // 停止端口
/// port_manager.stop_port(0);
/// @endcode
class PortManager {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 构造函数
    PortManager();

    /// @brief 禁止拷贝
    PortManager(const PortManager&) = delete;

    /// @brief 禁止拷贝赋值
    PortManager& operator=(const PortManager&) = delete;

    /// @brief 禁止移动
    PortManager(PortManager&&) = delete;

    /// @brief 禁止移动赋值
    PortManager& operator=(PortManager&&) = delete;

    /// @brief 析构函数
    ~PortManager();


    // ========================================================================
    // 端口初始化
    // ========================================================================

    /// @brief 初始化单个端口
    /// @param port_id 端口 ID
    /// @param mempool 内存池指针
    /// @param config 端口配置
    /// @throws PortInitException 初始化失败
    /// @throws PortExistsException 端口已存在
    void init_port(common::port_id port_id,
                   dpdk::Mempool* mempool,
                   const PortManagerConfig& config);

    /// @brief 初始化多个端口
    /// @param port_ids 端口 ID 数组
    /// @param nb_ports 端口数量
    /// @param mempool 内存池指针
    /// @param config 端口配置
    /// @throws PortInitException 初始化失败
    void init_ports(const common::port_id* port_ids,
                    uint16_t nb_ports,
                    dpdk::Mempool* mempool,
                    const PortManagerConfig& config);


    // ========================================================================
    // 端口控制
    // ========================================================================

    /// @brief 启动指定端口
    /// @param port_id 端口 ID
    /// @throws PortNotFoundException 端口不存在
    /// @throws dpdk::PortStartException 启动失败
    void start_port(common::port_id port_id);

    /// @brief 启动所有已初始化的端口
    void start_all_ports();

    /// @brief 停止指定端口
    /// @param port_id 端口 ID
    /// @throws PortNotFoundException 端口不存在
    /// @throws dpdk::PortStopException 停止失败
    void stop_port(common::port_id port_id);

    /// @brief 停止所有已启动的端口
    void stop_all_ports();


    // ========================================================================
    // Promiscuous 模式控制
    // ========================================================================

    /// @brief 启用指定端口的 promiscuous 模式
    /// @param port_id 端口 ID
    /// @throws PortNotFoundException 端口不存在
    void promiscuous_enable(common::port_id port_id);

    /// @brief 禁用指定端口的 promiscuous 模式
    /// @param port_id 端口 ID
    /// @throws PortNotFoundException 端口不存在
    void promiscuous_disable(common::port_id port_id);

    /// @brief 检查端口是否启用了 promiscuous 模式
    /// @param port_id 端口 ID
    /// @return true 已启用，false 未启用
    /// @throws PortNotFoundException 端口不存在
    bool promiscuous_is_enabled(common::port_id port_id) const;


    // ========================================================================
    // 端口信息查询
    // ========================================================================

    /// @brief 获取指定端口的 MAC 地址
    /// @param port_id 端口 ID
    /// @return MAC 地址
    /// @throws PortNotFoundException 端口不存在
    /// @throws MacAddrException 获取失败
    dpdk::MacAddr get_mac_addr(common::port_id port_id) const;

    /// @brief 获取指定端口的链路状态
    /// @param port_id 端口 ID
    /// @return 链路状态信息
    /// @throws PortNotFoundException 端口不存在
    dpdk::LinkStatus get_link_status(common::port_id port_id) const;

    /// @brief 获取指定端口的完整状态信息
    /// @param port_id 端口 ID
    /// @return 端口状态信息
    /// @throws PortNotFoundException 端口不存在
    PortStatus get_port_status(common::port_id port_id) const;

    /// @brief 获取 Ethdev 对象指针
    /// @param port_id 端口 ID
    /// @return Ethdev 对象指针，不存在返回 nullptr
    dpdk::Ethdev* get_ethdev(common::port_id port_id);

    /// @brief 获取 Ethdev 对象指针（常量）
    /// @param port_id 端口 ID
    /// @return Ethdev 对象指针，不存在返回 nullptr
    const dpdk::Ethdev* get_ethdev(common::port_id port_id) const;


    // ========================================================================
    // 端口管理
    // ========================================================================

    /// @brief 检查端口是否存在
    /// @param port_id 端口 ID
    /// @return true 存在，false 不存在
    bool has_port(common::port_id port_id) const;

    /// @brief 获取已管理的端口数量
    /// @return 端口数量
    uint16_t get_port_count() const;

    /// @brief 清空所有端口
    void clear();


    // ========================================================================
    // 静态工具函数
    // ========================================================================

    /// @brief 获取系统中可用的端口数量
    /// @return 端口数量
    static uint16_t get_nb_available_ports();

    /// @brief 检查指定端口是否可用
    /// @param port_id 端口 ID
    /// @return true 可用，false 不可用
    static bool is_port_available(common::port_id port_id);

    /// @brief 等待链路启动
    /// @param port_id 端口 ID
    /// @param timeout_ms 超时时间（毫秒）
    /// @return true 链路启动成功，false 超时
    static bool wait_link_up(common::port_id port_id, uint32_t timeout_ms);


private:
    // ========================================================================
    // 内部辅助方法
    // ========================================================================

    /// @brief 将端口 ID 转换为数组索引
    /// @param port_id 端口 ID
    /// @return 数组索引
    std::size_t port_id_to_index(common::port_id port_id) const;

    /// @brief 检查端口 ID 是否有效
    /// @param port_id 端口 ID
    /// @return true 有效，false 无效
    bool is_valid_port_id(common::port_id port_id) const;


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief Ethdev 对象指针数组
    std::array<dpdk::Ethdev*, common::MAX_PORTS> ethdevs_;

    /// @brief 端口 promiscuous 模式状态数组
    std::array<bool, common::MAX_PORTS> promiscuous_states_;

    /// @brief 已管理的端口数量
    uint16_t port_count_;
};


} // namespace core
} // namespace l2fwd


#endif // L2FWD_CORE_PORT_MANAGER_HPP
