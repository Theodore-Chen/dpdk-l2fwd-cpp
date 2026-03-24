#ifndef L2FWD_CORE_PORT_MANAGER_HPP
#define L2FWD_CORE_PORT_MANAGER_HPP


#include <array>
#include <cstdint>
#include <string>

#include "common/types.hpp"
#include "common/constants.hpp"
#include "common/result.hpp"
#include "core/mempool_manager.hpp"

// DPDK ethdev 头文件
extern "C" {
#include <rte_ethdev.h>
#include <rte_mbuf.h>
}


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

    /// @brief MAC 地址字节数
    constexpr std::size_t MAC_ADDR_BYTES = 6;
} // namespace


// ============================================================================
// 错误类型定义
// ============================================================================

/// @brief 端口管理器错误类型
enum class PortError {
    /// @brief 无效的端口 ID
    invalid_port_id,
    /// @brief 端口不存在
    port_not_found,
    /// @brief 端口已存在
    port_already_exists,
    /// @brief 端口已启动
    port_already_started,
    /// @brief 端口未启动
    port_not_started,
    /// @brief 空内存池
    null_mempool,
    /// @brief 空端口 ID 数组
    null_port_ids_array,
    /// @brief DPDK 配置失败
    configure_failed,
    /// @brief RX 队列设置失败
    rx_queue_setup_failed,
    /// @brief TX 队列设置失败
    tx_queue_setup_failed,
    /// @brief 无效的队列 ID
    invalid_queue_id,
    /// @brief 端口未配置
    port_not_configured,
    /// @brief 启动端口失败
    start_failed,
    /// @brief 停止端口失败
    stop_failed,
    /// @brief promiscuous 模式操作失败
    promiscuous_failed
};


/// @brief 获取 PortError 对应的错误信息
/// @param error 错误类型
/// @return 错误信息字符串
const char* get_error_message(PortError error);


// ============================================================================
// MAC 地址类型
// ============================================================================

/// @brief MAC 地址类型
class MacAddr {
public:
    /// @brief 默认构造函数（零地址）
    MacAddr()
        : bytes_{{0}} {}

    /// @brief 从字节数组构造
    explicit MacAddr(const uint8_t addr[MAC_ADDR_BYTES]) {
        for (std::size_t i = 0; i < MAC_ADDR_BYTES; ++i) {
            bytes_[i] = addr[i];
        }
    }

    /// @brief 从 rte_ether_addr 构造
    explicit MacAddr(const struct rte_ether_addr& addr) {
        for (std::size_t i = 0; i < MAC_ADDR_BYTES; ++i) {
            bytes_[i] = addr.addr_bytes[i];
        }
    }

    /// @brief 获取指定索引的字节
    uint8_t operator[](std::size_t index) const {
        return bytes_[index];
    }

    /// @brief 转换为字符串表示
    std::string to_string() const {
        char buf[32];
        snprintf(buf, sizeof(buf), "%02x:%02x:%02x:%02x:%02x:%02x",
                 bytes_[0], bytes_[1], bytes_[2],
                 bytes_[3], bytes_[4], bytes_[5]);
        return std::string(buf);
    }

    /// @brief 检查是否为零地址
    bool is_zero() const {
        for (std::size_t i = 0; i < MAC_ADDR_BYTES; ++i) {
            if (bytes_[i] != 0) {
                return false;
            }
        }
        return true;
    }

    /// @brief 比较运算符
    bool operator==(const MacAddr& other) const {
        return bytes_ == other.bytes_;
    }

    bool operator!=(const MacAddr& other) const {
        return !(*this == other);
    }

private:
    std::array<uint8_t, MAC_ADDR_BYTES> bytes_;
};


// ============================================================================
// 链路状态结构
// ============================================================================

/// @brief 链路状态信息
struct LinkStatus {
    /// @brief 链路是否启用
    bool link_up;

    /// @brief 链路速度（Mbps）
    uint32_t link_speed;

    /// @brief 全双工模式
    bool link_full_duplex;

    /// @brief 自动协商
    bool link_autoneg;

    /// @brief 默认构造函数（链路断开）
    LinkStatus()
        : link_up(false),
          link_speed(0),
          link_full_duplex(false),
          link_autoneg(false) {}

    /// @brief 从 rte_eth_link 构造
    explicit LinkStatus(const struct rte_eth_link& link)
        : link_up(link.link_status == RTE_ETH_LINK_UP),
          link_speed(link.link_speed),
          link_full_duplex(link.link_duplex == RTE_ETH_LINK_FULL_DUPLEX),
          link_autoneg(link.link_autoneg == RTE_ETH_LINK_AUTONEG) {}
};


// ============================================================================
// 端口配置结构
// ============================================================================

/// @brief RX 队列配置
struct RxQueueConfig {
    /// @brief 队列描述符数量
    uint16_t nb_desc;

    /// @brief 内存池指针
    struct rte_mempool* mempool;

    /// @brief 套接字 ID
    uint32_t socket_id;

    /// @brief RX 缓存大小
    uint16_t cache_size;

    /// @brief 配置结构指针（可选的高级配置）
    const struct rte_eth_rxconf* rx_conf;

    /// @brief 默认构造函数
    RxQueueConfig()
        : nb_desc(common::RX_DESC_PER_QUEUE),
          mempool(nullptr),
          socket_id(0),
          cache_size(32),
          rx_conf(nullptr) {}
};


/// @brief TX 队列配置
struct TxQueueConfig {
    /// @brief 队列描述符数量
    uint16_t nb_desc;

    /// @brief 套接字 ID
    uint32_t socket_id;

    /// @brief TX 缓存大小
    uint16_t cache_size;

    /// @brief 配置结构指针（可选的高级配置）
    const struct rte_eth_txconf* tx_conf;

    /// @brief 默认构造函数
    TxQueueConfig()
        : nb_desc(common::TX_DESC_PER_QUEUE),
          socket_id(0),
          cache_size(32),
          tx_conf(nullptr) {}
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
// 端口内部状态（存储在数组中）
// ============================================================================

/// @brief 端口内部状态
struct PortState {
    /// @brief 端口是否已初始化
    bool initialized;

    /// @brief 端口是否已配置
    bool configured;

    /// @brief 端口是否已启动
    bool started;

    /// @brief RX 队列数量
    uint16_t nb_rx_queues;

    /// @brief TX 队列数量
    uint16_t nb_tx_queues;

    /// @brief promiscuous 模式状态
    bool promiscuous_enabled;

    /// @brief 默认构造函数
    PortState()
        : initialized(false),
          configured(false),
          started(false),
          nb_rx_queues(0),
          nb_tx_queues(0),
          promiscuous_enabled(false) {}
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
/// l2fwd::core::MacAddr mac = port_manager.get_mac_addr(0);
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
    /// @return Result<void, PortError> 成功返回 ok()，失败返回具体错误
    common::result<void, PortError> init_port(common::port_id port_id,
                                              Mempool* mempool,
                                              const PortManagerConfig& config);

    /// @brief 初始化多个端口
    /// @param port_ids 端口 ID 数组
    /// @param nb_ports 端口数量
    /// @param mempool 内存池指针
    /// @param config 端口配置
    /// @return Result<void, PortError> 成功返回 ok()，失败返回具体错误
    common::result<void, PortError> init_ports(const common::port_id* port_ids,
                                               uint16_t nb_ports,
                                               Mempool* mempool,
                                               const PortManagerConfig& config);


    // ========================================================================
    // 端口控制
    // ========================================================================

    /// @brief 启动指定端口
    /// @param port_id 端口 ID
    /// @return Result<void, PortError> 成功返回 ok()，失败返回具体错误
    common::result<void, PortError> start_port(common::port_id port_id);

    /// @brief 启动所有已初始化的端口
    void start_all_ports();

    /// @brief 停止指定端口
    /// @param port_id 端口 ID
    /// @return Result<void, PortError> 成功返回 ok()，失败返回具体错误
    common::result<void, PortError> stop_port(common::port_id port_id);

    /// @brief 停止所有已启动的端口
    void stop_all_ports();


    // ========================================================================
    // Promiscuous 模式控制
    // ========================================================================

    /// @brief 启用指定端口的 promiscuous 模式
    /// @param port_id 端口 ID
    /// @return Result<void, PortError> 成功返回 ok()，失败返回具体错误
    common::result<void, PortError> promiscuous_enable(common::port_id port_id);

    /// @brief 禁用指定端口的 promiscuous 模式
    /// @param port_id 端口 ID
    /// @return Result<void, PortError> 成功返回 ok()，失败返回具体错误
    common::result<void, PortError> promiscuous_disable(common::port_id port_id);

    /// @brief 检查端口是否启用了 promiscuous 模式
    /// @param port_id 端口 ID
    /// @return Result<bool, PortError> 成功返回是否启用，失败返回错误
    common::result<bool, PortError> promiscuous_is_enabled(common::port_id port_id) const;


    // ========================================================================
    // 端口信息查询
    // ========================================================================

    /// @brief 获取指定端口的 MAC 地址
    /// @param port_id 端口 ID
    /// @return Result<MacAddr, PortError> 成功返回 MAC 地址，失败返回错误
    common::result<MacAddr, PortError> get_mac_addr(common::port_id port_id) const;

    /// @brief 获取指定端口的链路状态
    /// @param port_id 端口 ID
    /// @return Result<LinkStatus, PortError> 成功返回链路状态，失败返回错误
    common::result<LinkStatus, PortError> get_link_status(common::port_id port_id) const;

    /// @brief 获取指定端口的完整状态信息
    /// @param port_id 端口 ID
    /// @return Result<PortStatus, PortError> 成功返回端口状态，失败返回错误
    common::result<PortStatus, PortError> get_port_status(common::port_id port_id) const;


    // ========================================================================
    // RX/TX 操作
    // ========================================================================

    /// @brief 从指定队列接收一批数据包
    /// @param port_id 端口 ID
    /// @param queue_id 队列 ID
    /// @param rx_pkts 接收的 mbuf 数组
    /// @param nb_pkts 可接收的最大包数量
    /// @return 实际接收的包数量
    uint16_t rx_burst(common::port_id port_id,
                      common::queue_id queue_id,
                      struct rte_mbuf** rx_pkts,
                      const uint16_t nb_pkts);

    /// @brief 向指定队列发送一批数据包
    /// @param port_id 端口 ID
    /// @param queue_id 队列 ID
    /// @param tx_pkts 要发送的 mbuf 数组
    /// @param nb_pkts 要发送的包数量
    /// @return 实际发送的包数量
    uint16_t tx_burst(common::port_id port_id,
                      common::queue_id queue_id,
                      struct rte_mbuf** tx_pkts,
                      const uint16_t nb_pkts);


    // ========================================================================
    // 端口管理
    // ========================================================================

    /// @brief 检查端口是否存在
    /// @param port_id 端口 ID
    /// @return true 存在，false 不存在
    bool has_port(common::port_id port_id) const;

    /// @brief 检查端口是否已启动
    /// @param port_id 端口 ID
    /// @return true 已启动，false 未启动
    bool is_started(common::port_id port_id) const;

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

    /// @brief 配置端口
    /// @param port_id 端口 ID
    /// @param config 端口配置
    /// @return Result<void, PortError> 成功返回 ok()，失败返回具体错误
    common::result<void, PortError> configure_port(common::port_id port_id,
                                                    const PortManagerConfig& config);

    /// @brief 设置 RX 队列
    /// @param port_id 端口 ID
    /// @param queue_id 队列 ID
    /// @param config RX 队列配置
    /// @return Result<void, PortError> 成功返回 ok()，失败返回具体错误
    common::result<void, PortError> setup_rx_queue(common::port_id port_id,
                                                    common::queue_id queue_id,
                                                    const RxQueueConfig& config);

    /// @brief 设置 TX 队列
    /// @param port_id 端口 ID
    /// @param queue_id 队列 ID
    /// @param config TX 队列配置
    /// @return Result<void, PortError> 成功返回 ok()，失败返回具体错误
    common::result<void, PortError> setup_tx_queue(common::port_id port_id,
                                                    common::queue_id queue_id,
                                                    const TxQueueConfig& config);


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief 端口状态数组
    std::array<PortState, common::MAX_PORTS> port_states_;

    /// @brief 已管理的端口数量
    uint16_t port_count_;
};


} // namespace core
} // namespace l2fwd


#endif // L2FWD_CORE_PORT_MANAGER_HPP
