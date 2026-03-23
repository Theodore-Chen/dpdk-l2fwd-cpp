#include "dpdk/ethdev.hpp"

#include <cstring>


namespace l2fwd {
namespace dpdk {


// ============================================================================
// 辅助函数
// ============================================================================

namespace {
    /// @brief 检查端口是否有效
    /// @param port_id 端口 ID
    /// @return true 有效，false 无效
    bool is_port_valid(common::port_id port_id) {
        if (port_id >= RTE_MAX_ETHPORTS) {
            return false;
        }
        return rte_eth_dev_is_valid_port(port_id) == 1;
    }
} // namespace


// ============================================================================
// 构造函数和析构函数实现
// ============================================================================

Ethdev::Ethdev(common::port_id port_id)
    : port_id_(port_id),
      configured_(false),
      started_(false),
      nb_rx_queues_(0),
      nb_tx_queues_(0),
      closed_(false) {
    // 检查端口是否有效
    if (!is_port_valid(port_id_)) {
        throw InvalidPortIdException(
            "无效的端口 ID: " + std::to_string(port_id_));
    }
}


Ethdev::~Ethdev() {
    if (!closed_) {
        try {
            close();
        } catch (...) {
            // 析构函数不应抛出异常
        }
    }
}


// ============================================================================
// 端口配置实现
// ============================================================================

void Ethdev::configure(const PortConfig& config) {
    if (configured_) {
        throw PortConfigException(
            "端口 " + std::to_string(port_id_) + " 已经配置");
    }

    if (started_) {
        throw PortConfigException(
            "端口 " + std::to_string(port_id_) + " 已经启动，不能重新配置");
    }

    // 保存队列数量
    nb_rx_queues_ = config.nb_rx_queues;
    nb_tx_queues_ = config.nb_tx_queues;

    // 准备配置结构
    struct rte_eth_conf eth_conf;
    std::memset(&eth_conf, 0, sizeof(eth_conf));

    // 使用默认配置或用户提供的配置
    if (config.eth_conf != nullptr) {
        std::memcpy(&eth_conf, config.eth_conf, sizeof(eth_conf));
    } else {
        // 设置默认值
        eth_conf.rxmode.mtu = RTE_ETHER_MTU;
    }

    // 调用 DPDK 配置函数
    int ret = rte_eth_dev_configure(port_id_,
                                    nb_rx_queues_,
                                    nb_tx_queues_,
                                    &eth_conf);

    if (ret != 0) {
        nb_rx_queues_ = 0;
        nb_tx_queues_ = 0;
        throw PortConfigException(
            "配置端口 " + std::to_string(port_id_) + " 失败" +
            " (错误码: " + std::to_string(ret) + ")");
    }

    configured_ = true;
}


void Ethdev::start() {
    if (!configured_) {
        throw PortStartException(
            "端口 " + std::to_string(port_id_) + " 未配置，无法启动");
    }

    if (started_) {
        throw PortStartException(
            "端口 " + std::to_string(port_id_) + " 已经启动");
    }

    int ret = rte_eth_dev_start(port_id_);
    if (ret != 0) {
        throw PortStartException(
            "启动端口 " + std::to_string(port_id_) + " 失败" +
            " (错误码: " + std::to_string(ret) + ")");
    }

    started_ = true;
}


void Ethdev::stop() {
    if (!started_) {
        throw PortStopException(
            "端口 " + std::to_string(port_id_) + " 未启动");
    }

    rte_eth_dev_stop(port_id_);
    started_ = false;
}


void Ethdev::close() {
    if (closed_) {
        return;
    }

    if (started_) {
        rte_eth_dev_stop(port_id_);
        started_ = false;
    }

    rte_eth_dev_close(port_id_);
    configured_ = false;
    closed_ = true;
}


// ============================================================================
// 队列配置实现
// ============================================================================

void Ethdev::rx_queue_setup(common::queue_id queue_id,
                            const RxQueueConfig& config) {
    if (!configured_) {
        throw QueueConfigException(
            "端口 " + std::to_string(port_id_) + " 未配置");
    }

    if (queue_id >= nb_rx_queues_) {
        throw QueueConfigException(
            "无效的 RX 队列 ID: " + std::to_string(queue_id) +
            " (端口 " + std::to_string(port_id_) +
            " 只有 " + std::to_string(nb_rx_queues_) + " 个 RX 队列)");
    }

    if (config.mempool == nullptr) {
        throw QueueConfigException(
            "RX 队列 " + std::to_string(queue_id) + " 配置失败: mempool 不能为空");
    }

    // 准备 RX 配置
    struct rte_eth_rxconf rx_conf;
    std::memset(&rx_conf, 0, sizeof(rx_conf));

    if (config.rx_conf != nullptr) {
        std::memcpy(&rx_conf, config.rx_conf, sizeof(rx_conf));
    } else {
        // 设置默认缓存大小
        rx_conf.rx_thresh.pthresh = 8;
        rx_conf.rx_thresh.hthresh = 8;
        rx_conf.rx_thresh.wthresh = 4;
        rx_conf.rx_free_thresh = 32;
    }

    // 设置 RX 队列
    int ret = rte_eth_rx_queue_setup(port_id_,
                                      queue_id,
                                      config.nb_desc,
                                      config.socket_id,
                                      &rx_conf,
                                      config.mempool);

    if (ret != 0) {
        throw QueueConfigException(
            "设置 RX 队列 " + std::to_string(queue_id) + " 失败" +
            " (端口: " + std::to_string(port_id_) +
            ", 错误码: " + std::to_string(ret) + ")");
    }
}


void Ethdev::tx_queue_setup(common::queue_id queue_id,
                            const TxQueueConfig& config) {
    if (!configured_) {
        throw QueueConfigException(
            "端口 " + std::to_string(port_id_) + " 未配置");
    }

    if (queue_id >= nb_tx_queues_) {
        throw QueueConfigException(
            "无效的 TX 队列 ID: " + std::to_string(queue_id) +
            " (端口 " + std::to_string(port_id_) +
            " 只有 " + std::to_string(nb_tx_queues_) + " 个 TX 队列)");
    }

    // 准备 TX 配置
    struct rte_eth_txconf tx_conf;
    std::memset(&tx_conf, 0, sizeof(tx_conf));

    if (config.tx_conf != nullptr) {
        std::memcpy(&tx_conf, config.tx_conf, sizeof(tx_conf));
    } else {
        // 设置默认缓存大小
        tx_conf.tx_thresh.pthresh = 32;
        tx_conf.tx_thresh.hthresh = 0;
        tx_conf.tx_thresh.wthresh = 0;
        tx_conf.tx_free_thresh = 32;
        tx_conf.tx_rs_thresh = 32;
    }

    // 设置 TX 队列
    int ret = rte_eth_tx_queue_setup(port_id_,
                                      queue_id,
                                      config.nb_desc,
                                      config.socket_id,
                                      &tx_conf);

    if (ret != 0) {
        throw QueueConfigException(
            "设置 TX 队列 " + std::to_string(queue_id) + " 失败" +
            " (端口: " + std::to_string(port_id_) +
            ", 错误码: " + std::to_string(ret) + ")");
    }
}


// ============================================================================
// RX/TX 操作实现
// ============================================================================

uint16_t Ethdev::rx_burst(common::queue_id queue_id,
                          struct rte_mbuf** rx_pkts,
                          const uint16_t nb_pkts) {
    if (!started_) {
        return 0;
    }

    return rte_eth_rx_burst(port_id_, queue_id, rx_pkts, nb_pkts);
}


uint16_t Ethdev::tx_burst(common::queue_id queue_id,
                          struct rte_mbuf** tx_pkts,
                          const uint16_t nb_pkts) {
    if (!started_) {
        return 0;
    }

    return rte_eth_tx_burst(port_id_, queue_id, tx_pkts, nb_pkts);
}


// ============================================================================
// 信息查询实现
// ============================================================================

common::port_id Ethdev::get_port_id() const {
    return port_id_;
}


MacAddr Ethdev::get_mac_addr() const {
    struct rte_ether_addr mac_addr;
    std::memset(&mac_addr, 0, sizeof(mac_addr));

    rte_eth_macaddr_get(port_id_, &mac_addr);

    return MacAddr(mac_addr);
}


LinkStatus Ethdev::get_link_status() const {
    struct rte_eth_link link;
    std::memset(&link, 0, sizeof(link));

    rte_eth_link_get_nowait(port_id_, &link);

    return LinkStatus(link);
}


bool Ethdev::wait_link_up(uint32_t timeout_ms) {
    // 计算重试次数（每次检查间隔 10ms）
    const uint32_t check_interval_ms = 10;
    uint32_t elapsed_ms = 0;

    while (elapsed_ms < timeout_ms) {
        struct rte_eth_link link;
        rte_eth_link_get(port_id_, &link);

        if (link.link_status == RTE_ETH_LINK_UP) {
            return true;
        }

        // 休眠一小段时间
        rte_delay_us_block(check_interval_ms * 1000);
        elapsed_ms += check_interval_ms;
    }

    // 最后检查一次
    struct rte_eth_link link;
    rte_eth_link_get(port_id_, &link);
    return (link.link_status == RTE_ETH_LINK_UP);
}


bool Ethdev::is_started() const {
    return started_;
}


// ============================================================================
// 统计信息实现
// ============================================================================

bool Ethdev::get_stats(struct rte_eth_stats* stats) {
    if (stats == nullptr) {
        return false;
    }

    int ret = rte_eth_stats_get(port_id_, stats);
    return (ret == 0);
}


bool Ethdev::reset_stats() {
    int ret = rte_eth_stats_reset(port_id_);
    return (ret == 0);
}


// ============================================================================
// 工具函数实现
// ============================================================================

uint16_t get_nb_ethdev_ports() {
    return rte_eth_dev_count_avail();
}


bool is_valid_port(common::port_id port_id) {
    return rte_eth_dev_is_valid_port(port_id) == 1;
}


MacAddr get_port_mac_addr(common::port_id port_id) {
    if (!is_valid_port(port_id)) {
        throw InvalidPortIdException(
            "无效的端口 ID: " + std::to_string(port_id));
    }

    struct rte_ether_addr mac_addr;
    std::memset(&mac_addr, 0, sizeof(mac_addr));

    int ret = rte_eth_macaddr_get(port_id, &mac_addr);
    if (ret != 0) {
        throw EthdevException(
            "获取端口 " + std::to_string(port_id) + " MAC 地址失败" +
            " (错误码: " + std::to_string(ret) + ")");
    }

    return MacAddr(mac_addr);
}


LinkStatus get_port_link_status(common::port_id port_id) {
    if (!is_valid_port(port_id)) {
        throw InvalidPortIdException(
            "无效的端口 ID: " + std::to_string(port_id));
    }

    struct rte_eth_link link;
    std::memset(&link, 0, sizeof(link));

    rte_eth_link_get_nowait(port_id, &link);

    return LinkStatus(link);
}


} // namespace dpdk
} // namespace l2fwd
