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
// 错误信息获取函数
// ============================================================================

/// @brief 获取 PortError 对应的错误信息
/// @param error 错误类型
/// @return 错误信息字符串
const char* get_error_message(PortError error) {
    switch (error) {
        case PortError::invalid_port_id:
            return "Invalid port ID";
        case PortError::port_not_found:
            return "Port not found";
        case PortError::port_already_exists:
            return "Port already exists";
        case PortError::port_already_started:
            return "Port already started";
        case PortError::port_not_started:
            return "Port not started";
        case PortError::null_mempool:
            return "Null mempool";
        case PortError::null_port_ids_array:
            return "Null port IDs array";
        case PortError::configure_failed:
            return "Failed to configure port";
        case PortError::rx_queue_setup_failed:
            return "Failed to setup RX queue";
        case PortError::tx_queue_setup_failed:
            return "Failed to setup TX queue";
        case PortError::invalid_queue_id:
            return "Invalid queue ID";
        case PortError::port_not_configured:
            return "Port not configured";
        case PortError::start_failed:
            return "Failed to start port";
        case PortError::stop_failed:
            return "Failed to stop port";
        case PortError::promiscuous_failed:
            return "Failed to set promiscuous mode";
        default:
            return "Unknown error";
    }
}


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

common::result<void, PortError> PortManager::init_port(common::port_id port_id,
                                                       Mempool* mempool,
                                                       const PortManagerConfig& config) {
    // 检查端口 ID 是否有效
    if (!is_valid_port_id(port_id)) {
        return common::result<void, PortError>(PortError::invalid_port_id);
    }

    // 检查端口是否已存在
    if (has_port(port_id)) {
        return common::result<void, PortError>(PortError::port_already_exists);
    }

    // 检查内存池是否有效
    if (mempool == nullptr) {
        return common::result<void, PortError>(PortError::null_mempool);
    }

    std::size_t index = port_id_to_index(port_id);
    PortState& state = port_states_[index];

    // 配置端口
    auto configure_result = configure_port(port_id, config);
    if (configure_result.is_err()) {
        port_states_[index] = PortState();
        return configure_result;
    }

    state.configured = true;
    state.nb_rx_queues = config.nb_rx_queues;
    state.nb_tx_queues = config.nb_tx_queues;

    // 设置 RX 队列
    for (uint16_t q = 0; q < config.nb_rx_queues; ++q) {
        RxQueueConfig rx_cfg;
        rx_cfg.nb_desc = config.rx_desc_count;
        rx_cfg.mempool = mempool->get_raw_mempool();
        rx_cfg.socket_id = mempool->get_socket_id();

        auto rx_result = setup_rx_queue(port_id, q, rx_cfg);
        if (rx_result.is_err()) {
            port_states_[index] = PortState();
            return rx_result;
        }
    }

    // 设置 TX 队列
    for (uint16_t q = 0; q < config.nb_tx_queues; ++q) {
        TxQueueConfig tx_cfg;
        tx_cfg.nb_desc = config.tx_desc_count;
        tx_cfg.socket_id = mempool->get_socket_id();

        auto tx_result = setup_tx_queue(port_id, q, tx_cfg);
        if (tx_result.is_err()) {
            port_states_[index] = PortState();
            return tx_result;
        }
    }

    // 保存 promiscuous 配置
    state.promiscuous_enabled = config.promiscuous_enabled;

    // 如果需要启用 promiscuous 模式
    if (config.promiscuous_enabled) {
        auto prom_result = promiscuous_enable(port_id);
        if (prom_result.is_err()) {
            port_states_[index] = PortState();
            return prom_result;
        }
    }

    state.initialized = true;
    ++port_count_;

    return common::result<void, PortError>();
}


common::result<void, PortError> PortManager::init_ports(const common::port_id* port_ids,
                                                          uint16_t nb_ports,
                                                          Mempool* mempool,
                                                          const PortManagerConfig& config) {
    if (nb_ports == 0) {
        return common::result<void, PortError>();  // 无操作，允许 nullptr
    }

    if (port_ids == nullptr) {
        return common::result<void, PortError>(PortError::null_port_ids_array);
    }

    // 逐个初始化端口
    for (uint16_t i = 0; i < nb_ports; ++i) {
        auto result = init_port(port_ids[i], mempool, config);
        if (result.is_err()) {
            // 继续初始化其他端口，但记录错误
            std::fprintf(stderr,
                        "Failed to initialize port %u: %s\n",
                        static_cast<unsigned int>(port_ids[i]),
                        get_error_message(result.unwrap_err()));
        }
    }

    return common::result<void, PortError>();
}


// ============================================================================
// 端口控制
// ============================================================================

common::result<void, PortError> PortManager::start_port(common::port_id port_id) {
    if (!has_port(port_id)) {
        return common::result<void, PortError>(PortError::port_not_found);
    }

    std::size_t index = port_id_to_index(port_id);
    PortState& state = port_states_[index];

    if (state.started) {
        return common::result<void, PortError>(PortError::port_already_started);
    }

    int ret = rte_eth_dev_start(port_id);
    if (ret != 0) {
        return common::result<void, PortError>(PortError::start_failed);
    }

    state.started = true;
    return common::result<void, PortError>();
}


void PortManager::start_all_ports() {
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_states_[i].initialized) {
            common::port_id port_id = static_cast<common::port_id>(i);
            auto result = start_port(port_id);
            if (result.is_err()) {
                std::fprintf(stderr,
                            "Failed to start port %u: %s\n",
                            static_cast<unsigned int>(port_id),
                            get_error_message(result.unwrap_err()));
            }
        }
    }
}


common::result<void, PortError> PortManager::stop_port(common::port_id port_id) {
    if (!has_port(port_id)) {
        return common::result<void, PortError>(PortError::port_not_found);
    }

    std::size_t index = port_id_to_index(port_id);
    PortState& state = port_states_[index];

    if (!state.started) {
        return common::result<void, PortError>(PortError::port_not_started);
    }

    rte_eth_dev_stop(port_id);
    state.started = false;
    return common::result<void, PortError>();
}


void PortManager::stop_all_ports() {
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_states_[i].initialized && port_states_[i].started) {
            common::port_id port_id = static_cast<common::port_id>(i);
            auto result = stop_port(port_id);
            if (result.is_err()) {
                std::fprintf(stderr,
                            "Failed to stop port %u: %s\n",
                            static_cast<unsigned int>(port_id),
                            get_error_message(result.unwrap_err()));
            }
        }
    }
}


// ============================================================================
// Promiscuous 模式控制
// ============================================================================

common::result<void, PortError> PortManager::promiscuous_enable(common::port_id port_id) {
    if (!has_port(port_id)) {
        return common::result<void, PortError>(PortError::port_not_found);
    }

    std::size_t index = port_id_to_index(port_id);
    int ret = rte_eth_promiscuous_enable(port_id);

    if (ret != 0) {
        return common::result<void, PortError>(PortError::promiscuous_failed);
    }

    port_states_[index].promiscuous_enabled = true;
    return common::result<void, PortError>();
}


common::result<void, PortError> PortManager::promiscuous_disable(common::port_id port_id) {
    if (!has_port(port_id)) {
        return common::result<void, PortError>(PortError::port_not_found);
    }

    std::size_t index = port_id_to_index(port_id);
    int ret = rte_eth_promiscuous_disable(port_id);

    if (ret != 0) {
        return common::result<void, PortError>(PortError::promiscuous_failed);
    }

    port_states_[index].promiscuous_enabled = false;
    return common::result<void, PortError>();
}


common::result<bool, PortError> PortManager::promiscuous_is_enabled(common::port_id port_id) const {
    if (!has_port(port_id)) {
        return common::result<bool, PortError>(PortError::port_not_found);
    }

    std::size_t index = port_id_to_index(port_id);
    return common::result<bool, PortError>(port_states_[index].promiscuous_enabled);
}


// ============================================================================
// 端口信息查询
// ============================================================================

common::result<MacAddr, PortError> PortManager::get_mac_addr(common::port_id port_id) const {
    if (!has_port(port_id)) {
        return common::result<MacAddr, PortError>(PortError::port_not_found);
    }

    struct rte_ether_addr mac_addr;
    std::memset(&mac_addr, 0, sizeof(mac_addr));

    rte_eth_macaddr_get(port_id, &mac_addr);

    return common::result<MacAddr, PortError>(MacAddr(mac_addr));
}


common::result<LinkStatus, PortError> PortManager::get_link_status(common::port_id port_id) const {
    if (!has_port(port_id)) {
        return common::result<LinkStatus, PortError>(PortError::port_not_found);
    }

    struct rte_eth_link link;
    std::memset(&link, 0, sizeof(link));

    int ret = rte_eth_link_get_nowait(port_id, &link);
    (void)ret;  // 忽略返回值，链接状态可能尚未就绪

    return common::result<LinkStatus, PortError>(LinkStatus(link));
}


common::result<PortStatus, PortError> PortManager::get_port_status(common::port_id port_id) const {
    if (!has_port(port_id)) {
        return common::result<PortStatus, PortError>(PortError::port_not_found);
    }

    std::size_t index = port_id_to_index(port_id);
    const PortState& state = port_states_[index];

    PortStatus status;
    status.port_id = port_id;
    status.initialized = state.initialized;
    status.started = state.started;
    status.promiscuous_mode = state.promiscuous_enabled;

    // 获取链路状态
    auto link_result = get_link_status(port_id);
    if (link_result.is_ok()) {
        LinkStatus link_status = link_result.unwrap();
        status.link_up = link_status.link_up;
        status.link_speed = link_status.link_speed;
    } else {
        status.link_up = false;
        status.link_speed = 0;
    }

    // 获取 MAC 地址
    auto mac_result = get_mac_addr(port_id);
    if (mac_result.is_ok()) {
        MacAddr mac_addr = mac_result.unwrap();
        status.mac_addr = mac_addr.to_string();
    } else {
        status.mac_addr = "";
    }

    return common::result<PortStatus, PortError>(status);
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
        if (port_states_[i].initialized && port_states_[i].started) {
            common::port_id port_id = static_cast<common::port_id>(i);
            rte_eth_dev_stop(port_id);
        }
    }

    // 关闭所有端口并重置状态
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_states_[i].initialized) {
            common::port_id port_id = static_cast<common::port_id>(i);
            rte_eth_dev_close(port_id);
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

common::result<void, PortError> PortManager::configure_port(common::port_id port_id,
                                                             const PortManagerConfig& config) {
    // 检查端口是否有效
    if (!is_port_valid(port_id)) {
        return common::result<void, PortError>(PortError::invalid_port_id);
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
        return common::result<void, PortError>(PortError::configure_failed);
    }

    return common::result<void, PortError>();
}


common::result<void, PortError> PortManager::setup_rx_queue(common::port_id port_id,
                                                             common::queue_id queue_id,
                                                             const RxQueueConfig& config) {
    std::size_t index = port_id_to_index(port_id);
    const PortState& state = port_states_[index];

    if (!state.configured) {
        return common::result<void, PortError>(PortError::port_not_configured);
    }

    if (queue_id >= state.nb_rx_queues) {
        return common::result<void, PortError>(PortError::invalid_queue_id);
    }

    if (config.mempool == nullptr) {
        return common::result<void, PortError>(PortError::null_mempool);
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
        return common::result<void, PortError>(PortError::rx_queue_setup_failed);
    }

    return common::result<void, PortError>();
}


common::result<void, PortError> PortManager::setup_tx_queue(common::port_id port_id,
                                                             common::queue_id queue_id,
                                                             const TxQueueConfig& config) {
    std::size_t index = port_id_to_index(port_id);
    const PortState& state = port_states_[index];

    if (!state.configured) {
        return common::result<void, PortError>(PortError::port_not_configured);
    }

    if (queue_id >= state.nb_tx_queues) {
        return common::result<void, PortError>(PortError::invalid_queue_id);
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
        return common::result<void, PortError>(PortError::tx_queue_setup_failed);
    }

    return common::result<void, PortError>();
}


std::size_t PortManager::port_id_to_index(common::port_id port_id) const {
    return static_cast<std::size_t>(port_id);
}


bool PortManager::is_valid_port_id(common::port_id port_id) const {
    return port_id < common::MAX_PORTS;
}


} // namespace core
} // namespace l2fwd
