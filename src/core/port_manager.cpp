#include "core/port_manager.hpp"

#include <cstdio>
#include <cstring>

extern "C" {
#include <rte_ethdev.h>
}


namespace l2fwd {
namespace core {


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
// 构造函数和析构函数
// ============================================================================

PortManager::PortManager()
    : port_states_{},
      port_count_(0) {
    // port_states_ 数组会自动初始化为默认值
}


PortManager::~PortManager() {
    // 清理所有端口
    clear();
}


// ============================================================================
// 端口初始化
// ============================================================================

void PortManager::init_port(common::port_id port_id,
                            Mempool* mempool,
                            const PortManagerConfig& config) {
    // 检查端口 ID 是否有效
    if (!is_valid_port_id(port_id)) {
        throw PortManagerException(
            "Invalid port ID: " + std::to_string(port_id));
    }

    // 检查端口是否已存在
    if (has_port(port_id)) {
        throw PortManagerException(
            "Port already exists: " + std::to_string(port_id));
    }

    // 检查内存池是否有效
    if (mempool == nullptr) {
        throw PortManagerException("Mempool is null");
    }

    std::size_t index = port_id_to_index(port_id);
    PortState& state = port_states_[index];

    try {
        // 配置端口
        configure_port(port_id, config);
        state.configured = true;
        state.nb_rx_queues = config.nb_rx_queues;
        state.nb_tx_queues = config.nb_tx_queues;

        // 设置 RX 队列
        for (uint16_t q = 0; q < config.nb_rx_queues; ++q) {
            RxQueueConfig rx_cfg;
            rx_cfg.nb_desc = config.rx_desc_count;
            rx_cfg.mempool = mempool->get_raw_mempool();
            rx_cfg.socket_id = mempool->get_socket_id();
            setup_rx_queue(port_id, q, rx_cfg);
        }

        // 设置 TX 队列
        for (uint16_t q = 0; q < config.nb_tx_queues; ++q) {
            TxQueueConfig tx_cfg;
            tx_cfg.nb_desc = config.tx_desc_count;
            tx_cfg.socket_id = mempool->get_socket_id();
            setup_tx_queue(port_id, q, tx_cfg);
        }

        // 保存 promiscuous 配置
        state.promiscuous_enabled = config.promiscuous_enabled;

        // 如果需要启用 promiscuous 模式
        if (config.promiscuous_enabled) {
            promiscuous_enable(port_id);
        }

        state.initialized = true;
        ++port_count_;

    } catch (const PortManagerException& e) {
        // 清理状态
        port_states_[index] = PortState();

        throw PortManagerException(
            "Failed to initialize port " + std::to_string(port_id) +
            ": " + e.what());
    }
}


void PortManager::init_ports(const common::port_id* port_ids,
                             uint16_t nb_ports,
                             Mempool* mempool,
                             const PortManagerConfig& config) {
    if (nb_ports == 0) {
        return;  // 无操作，允许 nullptr
    }

    if (port_ids == nullptr) {
        throw PortManagerException("Port IDs array is null");
    }

    // 逐个初始化端口
    for (uint16_t i = 0; i < nb_ports; ++i) {
        try {
            init_port(port_ids[i], mempool, config);
        } catch (const PortManagerException& e) {
            // 继续初始化其他端口，但记录错误
            std::fprintf(stderr,
                        "Failed to initialize port %u: %s\n",
                        static_cast<unsigned int>(port_ids[i]),
                        e.what());
        }
    }
}


// ============================================================================
// 端口控制
// ============================================================================

void PortManager::start_port(common::port_id port_id) {
    if (!has_port(port_id)) {
        throw PortManagerException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    PortState& state = port_states_[index];

    if (state.started) {
        throw PortManagerException(
            "Port " + std::to_string(port_id) + " already started");
    }

    int ret = rte_eth_dev_start(port_id);
    if (ret != 0) {
        throw PortManagerException(
            "Failed to start port " + std::to_string(port_id) +
            " (error code: " + std::to_string(ret) + ")");
    }

    state.started = true;
}


void PortManager::start_all_ports() {
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_states_[i].initialized) {
            common::port_id port_id = static_cast<common::port_id>(i);
            try {
                start_port(port_id);
            } catch (const PortManagerException& e) {
                std::fprintf(stderr,
                            "Failed to start port %u: %s\n",
                            static_cast<unsigned int>(port_id),
                            e.what());
            }
        }
    }
}


void PortManager::stop_port(common::port_id port_id) {
    if (!has_port(port_id)) {
        throw PortManagerException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    PortState& state = port_states_[index];

    if (!state.started) {
        throw PortManagerException(
            "Port " + std::to_string(port_id) + " not started");
    }

    rte_eth_dev_stop(port_id);
    state.started = false;
}


void PortManager::stop_all_ports() {
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_states_[i].initialized && port_states_[i].started) {
            common::port_id port_id = static_cast<common::port_id>(i);
            try {
                stop_port(port_id);
            } catch (const PortManagerException& e) {
                std::fprintf(stderr,
                            "Failed to stop port %u: %s\n",
                            static_cast<unsigned int>(port_id),
                            e.what());
            }
        }
    }
}


// ============================================================================
// Promiscuous 模式控制
// ============================================================================

void PortManager::promiscuous_enable(common::port_id port_id) {
    if (!has_port(port_id)) {
        throw PortManagerException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    int ret = rte_eth_promiscuous_enable(port_id);

    if (ret != 0) {
        throw PortManagerException(
            "Failed to enable promiscuous mode on port " +
            std::to_string(port_id) + ": " + std::to_string(ret));
    }

    port_states_[index].promiscuous_enabled = true;
}


void PortManager::promiscuous_disable(common::port_id port_id) {
    if (!has_port(port_id)) {
        throw PortManagerException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    int ret = rte_eth_promiscuous_disable(port_id);

    if (ret != 0) {
        throw PortManagerException(
            "Failed to disable promiscuous mode on port " +
            std::to_string(port_id) + ": " + std::to_string(ret));
    }

    port_states_[index].promiscuous_enabled = false;
}


bool PortManager::promiscuous_is_enabled(common::port_id port_id) const {
    if (!has_port(port_id)) {
        throw PortManagerException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    return port_states_[index].promiscuous_enabled;
}


// ============================================================================
// 端口信息查询
// ============================================================================

MacAddr PortManager::get_mac_addr(common::port_id port_id) const {
    if (!has_port(port_id)) {
        throw PortManagerException(
            "Port not found: " + std::to_string(port_id));
    }

    struct rte_ether_addr mac_addr;
    std::memset(&mac_addr, 0, sizeof(mac_addr));

    rte_eth_macaddr_get(port_id, &mac_addr);

    return MacAddr(mac_addr);
}


LinkStatus PortManager::get_link_status(common::port_id port_id) const {
    if (!has_port(port_id)) {
        throw PortManagerException(
            "Port not found: " + std::to_string(port_id));
    }

    struct rte_eth_link link;
    std::memset(&link, 0, sizeof(link));

    int ret = rte_eth_link_get_nowait(port_id, &link);
    (void)ret;  // 忽略返回值，链接状态可能尚未就绪

    return LinkStatus(link);
}


PortStatus PortManager::get_port_status(common::port_id port_id) const {
    if (!has_port(port_id)) {
        throw PortManagerException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    const PortState& state = port_states_[index];

    PortStatus status;
    status.port_id = port_id;
    status.initialized = state.initialized;
    status.started = state.started;
    status.promiscuous_mode = state.promiscuous_enabled;

    // 获取链路状态
    LinkStatus link_status = get_link_status(port_id);
    status.link_up = link_status.link_up;
    status.link_speed = link_status.link_speed;

    // 获取 MAC 地址
    MacAddr mac_addr = get_mac_addr(port_id);
    status.mac_addr = mac_addr.to_string();

    return status;
}


// ============================================================================
// RX/TX 操作
// ============================================================================

uint16_t PortManager::rx_burst(common::port_id port_id,
                                common::queue_id queue_id,
                                struct rte_mbuf** rx_pkts,
                                const uint16_t nb_pkts) {
    if (!has_port(port_id)) {
        return 0;
    }

    std::size_t index = port_id_to_index(port_id);
    if (!port_states_[index].started) {
        return 0;
    }

    uint16_t nb_rx = rte_eth_rx_burst(port_id, queue_id, rx_pkts, nb_pkts);
    (void)nb_rx;  // 避免未使用警告（某些情况下）
    return nb_rx;
}


uint16_t PortManager::tx_burst(common::port_id port_id,
                                common::queue_id queue_id,
                                struct rte_mbuf** tx_pkts,
                                const uint16_t nb_pkts) {
    if (!has_port(port_id)) {
        return 0;
    }

    std::size_t index = port_id_to_index(port_id);
    if (!port_states_[index].started) {
        return 0;
    }

    return rte_eth_tx_burst(port_id, queue_id, tx_pkts, nb_pkts);
}


// ============================================================================
// 端口管理
// ============================================================================

bool PortManager::has_port(common::port_id port_id) const {
    if (!is_valid_port_id(port_id)) {
        return false;
    }

    std::size_t index = port_id_to_index(port_id);
    return port_states_[index].initialized;
}


bool PortManager::is_started(common::port_id port_id) const {
    if (!has_port(port_id)) {
        return false;
    }

    std::size_t index = port_id_to_index(port_id);
    return port_states_[index].started;
}


uint16_t PortManager::get_port_count() const {
    return port_count_;
}


void PortManager::clear() {
    // 先停止所有端口
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_states_[i].initialized) {
            common::port_id port_id = static_cast<common::port_id>(i);
            try {
                if (port_states_[i].started) {
                    rte_eth_dev_stop(port_id);
                }
            } catch (...) {
                // 忽略停止异常
            }
        }
    }

    // 关闭所有端口并重置状态
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_states_[i].initialized) {
            common::port_id port_id = static_cast<common::port_id>(i);
            try {
                rte_eth_dev_close(port_id);
            } catch (...) {
                // 忽略关闭异常
            }
        }
        port_states_[i] = PortState();
    }

    port_count_ = 0;
}


// ============================================================================
// 静态工具函数
// ============================================================================

uint16_t PortManager::get_nb_available_ports() {
    return rte_eth_dev_count_avail();
}


bool PortManager::is_port_available(common::port_id port_id) {
    return is_port_valid(port_id);
}


bool PortManager::wait_link_up(common::port_id port_id, uint32_t timeout_ms) {
    if (!is_port_valid(port_id)) {
        return false;
    }

    // 计算最大检查次数
    const uint32_t max_checks =
        (timeout_ms + LINK_CHECK_INTERVAL_MS - 1) / LINK_CHECK_INTERVAL_MS;

    // 等待链路启动
    for (uint32_t i = 0; i < max_checks; ++i) {
        struct rte_eth_link link;
        std::memset(&link, 0, sizeof(link));

        int ret = rte_eth_link_get_nowait(port_id, &link);
        if (ret == 0 && link.link_status == RTE_ETH_LINK_UP) {
            return true;
        }

        // 休眠一小段时间
        rte_delay_us_block(LINK_CHECK_INTERVAL_MS * 1000);
    }

    return false;
}


// ============================================================================
// 内部辅助方法
// ============================================================================

void PortManager::configure_port(common::port_id port_id,
                                 const PortManagerConfig& config) {
    // 检查端口是否有效
    if (!is_port_valid(port_id)) {
        throw PortManagerException(
            "Invalid port ID: " + std::to_string(port_id));
    }

    // 准备配置结构
    struct rte_eth_conf eth_conf;
    std::memset(&eth_conf, 0, sizeof(eth_conf));

    // 设置默认值
    eth_conf.rxmode.mtu = RTE_ETHER_MTU;

    // 调用 DPDK 配置函数
    int ret = rte_eth_dev_configure(port_id,
                                    config.nb_rx_queues,
                                    config.nb_tx_queues,
                                    &eth_conf);

    if (ret != 0) {
        throw PortManagerException(
            "Failed to configure port " + std::to_string(port_id) +
            " (error code: " + std::to_string(ret) + ")");
    }
}


void PortManager::setup_rx_queue(common::port_id port_id,
                                 common::queue_id queue_id,
                                 const RxQueueConfig& config) {
    std::size_t index = port_id_to_index(port_id);
    const PortState& state = port_states_[index];

    if (!state.configured) {
        throw PortManagerException(
            "Port " + std::to_string(port_id) + " not configured");
    }

    if (queue_id >= state.nb_rx_queues) {
        throw PortManagerException(
            "Invalid RX queue ID: " + std::to_string(queue_id) +
            " (port " + std::to_string(port_id) +
            " has " + std::to_string(state.nb_rx_queues) + " RX queues)");
    }

    if (config.mempool == nullptr) {
        throw PortManagerException(
            "RX queue " + std::to_string(queue_id) + " config failed: mempool cannot be null");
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
    int ret = rte_eth_rx_queue_setup(port_id,
                                      queue_id,
                                      config.nb_desc,
                                      config.socket_id,
                                      &rx_conf,
                                      config.mempool);

    if (ret != 0) {
        throw PortManagerException(
            "Failed to setup RX queue " + std::to_string(queue_id) +
            " (port: " + std::to_string(port_id) +
            ", error code: " + std::to_string(ret) + ")");
    }
}


void PortManager::setup_tx_queue(common::port_id port_id,
                                 common::queue_id queue_id,
                                 const TxQueueConfig& config) {
    std::size_t index = port_id_to_index(port_id);
    const PortState& state = port_states_[index];

    if (!state.configured) {
        throw PortManagerException(
            "Port " + std::to_string(port_id) + " not configured");
    }

    if (queue_id >= state.nb_tx_queues) {
        throw PortManagerException(
            "Invalid TX queue ID: " + std::to_string(queue_id) +
            " (port " + std::to_string(port_id) +
            " has " + std::to_string(state.nb_tx_queues) + " TX queues)");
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
    int ret = rte_eth_tx_queue_setup(port_id,
                                      queue_id,
                                      config.nb_desc,
                                      config.socket_id,
                                      &tx_conf);

    if (ret != 0) {
        throw PortManagerException(
            "Failed to setup TX queue " + std::to_string(queue_id) +
            " (port: " + std::to_string(port_id) +
            ", error code: " + std::to_string(ret) + ")");
    }
}


std::size_t PortManager::port_id_to_index(common::port_id port_id) const {
    return static_cast<std::size_t>(port_id);
}


bool PortManager::is_valid_port_id(common::port_id port_id) const {
    return port_id < common::MAX_PORTS;
}


} // namespace core
} // namespace l2fwd
