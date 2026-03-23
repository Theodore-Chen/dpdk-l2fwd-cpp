#ifndef L2FWD_DPDK_ETHDEV_HPP
#define L2FWD_DPDK_ETHDEV_HPP


#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "common/types.hpp"

// DPDK ethdev 头文件
extern "C" {
#include <rte_ethdev.h>
#include <rte_mbuf.h>
}


namespace l2fwd {
namespace dpdk {


// ============================================================================
// 常量定义
// ============================================================================

namespace {
    /// @brief 默认 RX 队列数量
    constexpr uint16_t DEFAULT_RX_QUEUE_COUNT = 1;

    /// @brief 默认 TX 队列数量
    constexpr uint16_t DEFAULT_TX_QUEUE_COUNT = 1;

    /// @brief 默认 RX 描述符数量
    constexpr uint16_t DEFAULT_RX_DESC_COUNT = 128;

    /// @brief 默认 TX 描述符数量
    constexpr uint16_t DEFAULT_TX_DESC_COUNT = 512;

    /// @brief 默认 RX 缓存大小
    constexpr uint32_t DEFAULT_RX_CACHE_SIZE = 32;

    /// @brief 默认 TX 缓存大小
    constexpr uint32_t DEFAULT_TX_CACHE_SIZE = 32;

    /// @brief MAC 地址字节数
    constexpr std::size_t MAC_ADDR_BYTES = 6;

    /// @brief 默认 burst 读取数量
    constexpr uint16_t DEFAULT_BURST_SIZE = 32;
} // namespace


// ============================================================================
// 异常类型定义
// ============================================================================

/// @brief Ethdev 异常基类
class EthdevException : public std::runtime_error {
public:
    explicit EthdevException(const std::string& msg)
        : std::runtime_error(msg) {}
};


/// @brief 端口配置失败异常
class PortConfigException : public EthdevException {
public:
    explicit PortConfigException(const std::string& msg)
        : EthdevException(msg) {}
};


/// @brief 队列配置失败异常
class QueueConfigException : public EthdevException {
public:
    explicit QueueConfigException(const std::string& msg)
        : EthdevException(msg) {}
};


/// @brief 端口启动失败异常
class PortStartException : public EthdevException {
public:
    explicit PortStartException(const std::string& msg)
        : EthdevException(msg) {}
};


/// @brief 端口停止失败异常
class PortStopException : public EthdevException {
public:
    explicit PortStopException(const std::string& msg)
        : EthdevException(msg) {}
};


/// @brief 端口关闭失败异常
class PortCloseException : public EthdevException {
public:
    explicit PortCloseException(const std::string& msg)
        : EthdevException(msg) {}
};


/// @brief 无效端口 ID 异常
class InvalidPortIdException : public EthdevException {
public:
    explicit InvalidPortIdException(const std::string& msg)
        : EthdevException(msg) {}
};


/// @brief 链路状态异常
class LinkStatusException : public EthdevException {
public:
    explicit LinkStatusException(const std::string& msg)
        : EthdevException(msg) {}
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
        : nb_desc(DEFAULT_RX_DESC_COUNT),
          mempool(nullptr),
          socket_id(0),
          cache_size(DEFAULT_RX_CACHE_SIZE),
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
        : nb_desc(DEFAULT_TX_DESC_COUNT),
          socket_id(0),
          cache_size(DEFAULT_TX_CACHE_SIZE),
          tx_conf(nullptr) {}
};


/// @brief 端口配置
struct PortConfig {
    /// @brief RX 队列数量
    uint16_t nb_rx_queues;

    /// @brief TX 队列数量
    uint16_t nb_tx_queues;

    /// @brief 端口配置结构指针
    const struct rte_eth_conf* eth_conf;

    /// @brief 默认构造函数
    PortConfig()
        : nb_rx_queues(DEFAULT_RX_QUEUE_COUNT),
          nb_tx_queues(DEFAULT_TX_QUEUE_COUNT),
          eth_conf(nullptr) {}
};


// ============================================================================
// Ethdev 类
// ============================================================================

/// @brief DPDK 以太网设备封装类
///
/// 功能：
/// - 封装 DPDK ethdev API
/// - 提供类型安全的端口配置接口
/// - 提供队列配置接口
/// - 提供 RX/TX burst 接口
/// - 支持链路状态查询
/// - 支持 MAC 地址查询
///
/// 使用示例：
/// @code
/// // 创建 ethdev 对象
/// l2fwd::dpdk::Ethdev ethdev(0);
///
/// // 配置端口
/// l2fwd::dpdk::PortConfig port_cfg;
/// port_cfg.nb_rx_queues = 1;
/// port_cfg.nb_tx_queues = 1;
/// ethdev.configure(port_cfg);
///
/// // 设置 RX 队列
/// l2fwd::dpdk::RxQueueConfig rx_cfg;
/// rx_cfg.mempool = mp;
/// ethdev.rx_queue_setup(0, rx_cfg);
///
/// // 设置 TX 队列
/// l2fwd::dpdk::TxQueueConfig tx_cfg;
/// ethdev.tx_queue_setup(0, tx_cfg);
///
/// // 启动端口
/// ethdev.start();
///
/// // 等待链路启动
/// ethdev.wait_link_up();
///
/// // RX burst
/// struct rte_mbuf* bufs[32];
/// uint16_t nb_rx = ethdev.rx_burst(0, bufs, 32);
///
/// // TX burst
/// uint16_t nb_tx = ethdev.tx_burst(0, bufs, nb_rx);
/// @endcode
class Ethdev {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 构造函数
    /// @param port_id 端口 ID
    /// @throws InvalidPortIdException 端口 ID 无效
    explicit Ethdev(common::port_id port_id);

    /// @brief 禁止拷贝
    Ethdev(const Ethdev&) = delete;

    /// @brief 禁止拷贝赋值
    Ethdev& operator=(const Ethdev&) = delete;

    /// @brief 禁止移动
    Ethdev(Ethdev&&) = delete;

    /// @brief 禁止移动赋值
    Ethdev& operator=(Ethdev&&) = delete;

    /// @brief 析构函数
    /// 自动关闭端口
    ~Ethdev();


    // ========================================================================
    // 端口配置
    // ========================================================================

    /// @brief 配置以太网设备
    /// @param config 端口配置
    /// @throws PortConfigException 配置失败
    void configure(const PortConfig& config);

    /// @brief 启动以太网设备
    /// @throws PortStartException 启动失败
    void start();

    /// @brief 停止以太网设备
    /// @throws PortStopException 停止失败
    void stop();

    /// @brief 关闭以太网设备
    /// @throws PortCloseException 关闭失败
    void close();


    // ========================================================================
    // 队列配置
    // ========================================================================

    /// @brief 设置 RX 队列
    /// @param queue_id 队列 ID
    /// @param config RX 队列配置
    /// @throws QueueConfigException 配置失败
    void rx_queue_setup(common::queue_id queue_id, const RxQueueConfig& config);

    /// @brief 设置 TX 队列
    /// @param queue_id 队列 ID
    /// @param config TX 队列配置
    /// @throws QueueConfigException 配置失败
    void tx_queue_setup(common::queue_id queue_id, const TxQueueConfig& config);


    // ========================================================================
    // RX/TX 操作
    // ========================================================================

    /// @brief 从指定队列接收一批数据包
    /// @param queue_id 队列 ID
    /// @param rx_pkts 接收的 mbuf 数组
    /// @param nb_pkts 可接收的最大包数量
    /// @return 实际接收的包数量
    uint16_t rx_burst(common::queue_id queue_id,
                      struct rte_mbuf** rx_pkts,
                      const uint16_t nb_pkts);

    /// @brief 向指定队列发送一批数据包
    /// @param queue_id 队列 ID
    /// @param tx_pkts 要发送的 mbuf 数组
    /// @param nb_pkts 要发送的包数量
    /// @return 实际发送的包数量
    uint16_t tx_burst(common::queue_id queue_id,
                      struct rte_mbuf** tx_pkts,
                      const uint16_t nb_pkts);


    // ========================================================================
    // 信息查询
    // ========================================================================

    /// @brief 获取端口 ID
    /// @return 端口 ID
    common::port_id get_port_id() const;

    /// @brief 获取 MAC 地址
    /// @return MAC 地址
    MacAddr get_mac_addr() const;

    /// @brief 获取链路状态
    /// @return 链路状态信息
    LinkStatus get_link_status() const;

    /// @brief 等待链路启动
    /// @param timeout_ms 超时时间（毫秒）
    /// @return true 链路启动成功，false 超时
    bool wait_link_up(uint32_t timeout_ms = 10000);

    /// @brief 检查端口是否已启动
    /// @return true 已启动，false 未启动
    bool is_started() const;


    // ========================================================================
    // 统计信息
    // ========================================================================

    /// @brief 获取端口统计信息
    /// @param stats 输出统计信息结构
    /// @return true 成功，false 失败
    bool get_stats(struct rte_eth_stats* stats);

    /// @brief 重置端口统计信息
    /// @return true 成功，false 失败
    bool reset_stats();

    /// @brief 获取 RX 队列数量
    /// @return RX 队列数量
    uint16_t get_nb_rx_queues() const { return nb_rx_queues_; }

    /// @brief 获取 TX 队列数量
    /// @return TX 队列数量
    uint16_t get_nb_tx_queues() const { return nb_tx_queues_; }


private:
    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief 端口 ID
    common::port_id port_id_;

    /// @brief 端口是否已配置
    bool configured_;

    /// @brief 端口是否已启动
    bool started_;

    /// @brief RX 队列数量
    uint16_t nb_rx_queues_;

    /// @brief TX 队列数量
    uint16_t nb_tx_queues_;

    /// @brief 端口是否已关闭
    bool closed_;
};


// ============================================================================
// Ethdev 工具函数
// ============================================================================

/// @brief 获取系统中可用的以太网端口数量
/// @return 端口数量
uint16_t get_nb_ethdev_ports();

/// @brief 检查指定端口是否有效
/// @param port_id 端口 ID
/// @return true 有效，false 无效
bool is_valid_port(common::port_id port_id);

/// @brief 获取指定端口的 MAC 地址
/// @param port_id 端口 ID
/// @return MAC 地址
/// @throws InvalidPortIdException 端口 ID 无效
MacAddr get_port_mac_addr(common::port_id port_id);

/// @brief 获取指定端口的链路状态
/// @param port_id 端口 ID
/// @return 链路状态信息
/// @throws InvalidPortIdException 端口 ID 无效
LinkStatus get_port_link_status(common::port_id port_id);


} // namespace dpdk
} // namespace l2fwd


#endif // L2FWD_DPDK_ETHDEV_HPP
