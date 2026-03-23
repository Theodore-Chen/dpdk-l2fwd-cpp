#include "core/port_manager.hpp"

#include <cstdio>
#include <cstring>

extern "C" {
#include <rte_ethdev.h>
}


namespace l2fwd {
namespace core {


// ============================================================================
// 构造函数和析构函数
// ============================================================================

PortManager::PortManager()
    : ethdevs_{},
      promiscuous_states_{},
      port_count_(0) {
    // 初始化 ethdevs_ 数组为 nullptr
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        ethdevs_[i] = nullptr;
        promiscuous_states_[i] = false;
    }
}


PortManager::~PortManager() {
    // 清理所有端口
    clear();
}


// ============================================================================
// 端口初始化
// ============================================================================

void PortManager::init_port(common::port_id port_id,
                            dpdk::Mempool* mempool,
                            const PortManagerConfig& config) {
    // 检查端口 ID 是否有效
    if (!is_valid_port_id(port_id)) {
        throw PortInitException(
            "Invalid port ID: " + std::to_string(port_id));
    }

    // 检查端口是否已存在
    if (has_port(port_id)) {
        throw PortExistsException(
            "Port already exists: " + std::to_string(port_id));
    }

    // 检查内存池是否有效
    if (mempool == nullptr) {
        throw PortInitException("Mempool is null");
    }

    std::size_t index = port_id_to_index(port_id);

    try {
        // 创建 Ethdev 对象
        ethdevs_[index] = new dpdk::Ethdev(port_id);

        // 配置端口
        dpdk::PortConfig port_cfg;
        port_cfg.nb_rx_queues = config.nb_rx_queues;
        port_cfg.nb_tx_queues = config.nb_tx_queues;
        ethdevs_[index]->configure(port_cfg);

        // 设置 RX 队列
        for (uint16_t q = 0; q < config.nb_rx_queues; ++q) {
            dpdk::RxQueueConfig rx_cfg;
            rx_cfg.nb_desc = config.rx_desc_count;
            rx_cfg.mempool = mempool->get_raw_mempool();
            rx_cfg.socket_id = mempool->get_socket_id();
            ethdevs_[index]->rx_queue_setup(q, rx_cfg);
        }

        // 设置 TX 队列
        for (uint16_t q = 0; q < config.nb_tx_queues; ++q) {
            dpdk::TxQueueConfig tx_cfg;
            tx_cfg.nb_desc = config.tx_desc_count;
            tx_cfg.socket_id = mempool->get_socket_id();
            ethdevs_[index]->tx_queue_setup(q, tx_cfg);
        }

        // 保存 promiscuous 配置
        promiscuous_states_[index] = config.promiscuous_enabled;

        // 如果需要启用 promiscuous 模式
        if (config.promiscuous_enabled) {
            promiscuous_enable(port_id);
        }

        ++port_count_;

    } catch (const dpdk::EthdevException& e) {
        // 清理已创建的资源
        delete ethdevs_[index];
        ethdevs_[index] = nullptr;
        promiscuous_states_[index] = false;

        throw PortInitException(
            "Failed to initialize port " + std::to_string(port_id) +
            ": " + e.what());
    }
}


void PortManager::init_ports(const common::port_id* port_ids,
                             uint16_t nb_ports,
                             dpdk::Mempool* mempool,
                             const PortManagerConfig& config) {
    if (nb_ports == 0) {
        return;  // 无操作，允许 nullptr
    }

    if (port_ids == nullptr) {
        throw PortInitException("Port IDs array is null");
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
        throw PortNotFoundException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    dpdk::Ethdev* ethdev = ethdevs_[index];

    // 启动端口
    ethdev->start();
}


void PortManager::start_all_ports() {
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        if (ethdevs_[i] != nullptr) {
            common::port_id port_id = static_cast<common::port_id>(i);
            try {
                start_port(port_id);
            } catch (const dpdk::PortStartException& e) {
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
        throw PortNotFoundException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    dpdk::Ethdev* ethdev = ethdevs_[index];

    // 停止端口
    ethdev->stop();
}


void PortManager::stop_all_ports() {
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        if (ethdevs_[i] != nullptr) {
            common::port_id port_id = static_cast<common::port_id>(i);
            try {
                stop_port(port_id);
            } catch (const dpdk::PortStopException& e) {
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
        throw PortNotFoundException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    int ret = rte_eth_promiscuous_enable(port_id);

    if (ret != 0) {
        throw PortManagerException(
            "Failed to enable promiscuous mode on port " +
            std::to_string(port_id) + ": " + std::to_string(ret));
    }

    promiscuous_states_[index] = true;
}


void PortManager::promiscuous_disable(common::port_id port_id) {
    if (!has_port(port_id)) {
        throw PortNotFoundException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    int ret = rte_eth_promiscuous_disable(port_id);

    if (ret != 0) {
        throw PortManagerException(
            "Failed to disable promiscuous mode on port " +
            std::to_string(port_id) + ": " + std::to_string(ret));
    }

    promiscuous_states_[index] = false;
}


bool PortManager::promiscuous_is_enabled(common::port_id port_id) const {
    if (!has_port(port_id)) {
        throw PortNotFoundException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    return promiscuous_states_[index];
}


// ============================================================================
// 端口信息查询
// ============================================================================

dpdk::MacAddr PortManager::get_mac_addr(common::port_id port_id) const {
    if (!has_port(port_id)) {
        throw PortNotFoundException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    return ethdevs_[index]->get_mac_addr();
}


dpdk::LinkStatus PortManager::get_link_status(common::port_id port_id) const {
    if (!has_port(port_id)) {
        throw PortNotFoundException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    return ethdevs_[index]->get_link_status();
}


PortStatus PortManager::get_port_status(common::port_id port_id) const {
    if (!has_port(port_id)) {
        throw PortNotFoundException(
            "Port not found: " + std::to_string(port_id));
    }

    std::size_t index = port_id_to_index(port_id);
    const dpdk::Ethdev* ethdev = ethdevs_[index];

    PortStatus status;
    status.port_id = port_id;
    status.initialized = true;
    status.started = ethdev->is_started();
    status.promiscuous_mode = promiscuous_states_[index];

    // 获取链路状态
    dpdk::LinkStatus link_status = ethdev->get_link_status();
    status.link_up = link_status.link_up;
    status.link_speed = link_status.link_speed;

    // 获取 MAC 地址
    dpdk::MacAddr mac_addr = ethdev->get_mac_addr();
    status.mac_addr = mac_addr.to_string();

    return status;
}


dpdk::Ethdev* PortManager::get_ethdev(common::port_id port_id) {
    if (!has_port(port_id)) {
        return nullptr;
    }

    std::size_t index = port_id_to_index(port_id);
    return ethdevs_[index];
}


const dpdk::Ethdev* PortManager::get_ethdev(common::port_id port_id) const {
    if (!has_port(port_id)) {
        return nullptr;
    }

    std::size_t index = port_id_to_index(port_id);
    return ethdevs_[index];
}


// ============================================================================
// 端口管理
// ============================================================================

bool PortManager::has_port(common::port_id port_id) const {
    if (!is_valid_port_id(port_id)) {
        return false;
    }

    std::size_t index = port_id_to_index(port_id);
    return ethdevs_[index] != nullptr;
}


uint16_t PortManager::get_port_count() const {
    return port_count_;
}


void PortManager::clear() {
    // 先停止所有端口
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        if (ethdevs_[i] != nullptr) {
            try {
                if (ethdevs_[i]->is_started()) {
                    ethdevs_[i]->stop();
                }
            } catch (...) {
                // 忽略停止异常
            }
        }
    }

    // 删除所有 Ethdev 对象
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        delete ethdevs_[i];
        ethdevs_[i] = nullptr;
        promiscuous_states_[i] = false;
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
    return dpdk::is_valid_port(port_id);
}


bool PortManager::wait_link_up(common::port_id port_id, uint32_t timeout_ms) {
    if (!dpdk::is_valid_port(port_id)) {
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

std::size_t PortManager::port_id_to_index(common::port_id port_id) const {
    return static_cast<std::size_t>(port_id);
}


bool PortManager::is_valid_port_id(common::port_id port_id) const {
    return port_id < common::MAX_PORTS;
}


} // namespace core
} // namespace l2fwd
