/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include "forwarding/l2_forwarder.hpp"

#include <cstring>

#include <rte_ethdev.h>


namespace l2fwd {
namespace forwarding {


// ============================================================================
// 构造函数和析构函数
// ============================================================================

L2Forwarder::L2Forwarder(core::PortManager& port_manager,
                         core::PortPairMapper& port_mapper,
                         const L2ForwarderConfig& config)
    : port_manager_(port_manager),
      port_mapper_(port_mapper),
      config_(),
      forwarding_ports_(),
      forwarding_port_count_(0),
      port_stats_(),
      tx_buffers_(),
      rx_buffer_(nullptr),
      rx_buffer_size_(0) {
    // 验证配置
    if (!validate_config(config)) {
        throw L2ForwarderConfigInvalidException("Invalid L2 forwarder configuration");
    }

    // 保存配置
    config_ = config;

    // 初始化端口列表
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        forwarding_ports_[i] = common::INVALID_PORT_ID;
        port_stats_[i] = nullptr;
        tx_buffers_[i] = nullptr;
    }

    // 分配 RX 缓冲区
    rx_buffer_size_ = config_.rx_burst_size;
    rx_buffer_ = new struct rte_mbuf*[rx_buffer_size_];
    for (uint16_t i = 0; i < rx_buffer_size_; ++i) {
        rx_buffer_[i] = nullptr;
    }
}


L2Forwarder::~L2Forwarder() {
    // 释放 RX 缓冲区
    delete[] rx_buffer_;
    rx_buffer_ = nullptr;

    // 释放 TX 缓冲区
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        if (tx_buffers_[i] != nullptr) {
            delete tx_buffers_[i];
            tx_buffers_[i] = nullptr;
        }
    }

    // 释放统计信息
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_stats_[i] != nullptr) {
            delete port_stats_[i];
            port_stats_[i] = nullptr;
        }
    }
}


// ============================================================================
// 数据面操作（noexcept 保证）
// ============================================================================

uint16_t L2Forwarder::forward_packets(common::port_id rx_port_id,
                                      ForwardResult& result) noexcept {
    // 重置结果
    result.reset();

    // 检查端口是否有效
    if (!is_valid_port_id(rx_port_id)) {
        return 0;
    }

    // 接收数据包
    uint16_t nb_rx = rx_burst(rx_port_id, rx_buffer_, rx_buffer_size_);
    result.rx_count = nb_rx;

    if (nb_rx == 0) {
        return 0;
    }

    // 查找目标端口
    common::port_id dst_port_id = port_mapper_.get_dst_port(rx_port_id);

    // 如果没有配置目标端口，丢弃所有包
    if (dst_port_id == common::INVALID_PORT_ID) {
        for (uint16_t i = 0; i < nb_rx; ++i) {
            rte_pktmbuf_free(rx_buffer_[i]);
        }
        result.dropped_count = nb_rx;
        return nb_rx;
    }

    // 目标端口与源端口相同，丢弃所有包
    if (dst_port_id == rx_port_id) {
        for (uint16_t i = 0; i < nb_rx; ++i) {
            rte_pktmbuf_free(rx_buffer_[i]);
        }
        result.dropped_count = nb_rx;
        return nb_rx;
    }

    // 可选：更新 MAC 地址
    if (config_.mac_update) {
        // 获取源端口和目标端口的 MAC 地址
        dpdk::Ethdev* rx_ethdev = port_manager_.get_ethdev(rx_port_id);
        dpdk::Ethdev* tx_ethdev = port_manager_.get_ethdev(dst_port_id);

        if (rx_ethdev != nullptr && tx_ethdev != nullptr) {
            dpdk::MacAddr rx_mac = rx_ethdev->get_mac_addr();
            dpdk::MacAddr tx_mac = tx_ethdev->get_mac_addr();

            // 更新每个包的 MAC 地址
            for (uint16_t i = 0; i < nb_rx; ++i) {
                struct rte_mbuf* pkt = rx_buffer_[i];
                if (pkt != nullptr) {
                    struct rte_ether_hdr* eth_hdr =
                        rte_pktmbuf_mtod(pkt, struct rte_ether_hdr*);
                    if (eth_hdr != nullptr) {
                        // 更新源 MAC 为接收端口 MAC
                        // 更新目标 MAC 为发送端口 MAC
                        struct rte_ether_addr src_addr;
                        struct rte_ether_addr dst_addr;
                        rte_eth_random_addr(src_addr.addr_bytes);  // 占位
                        rte_eth_random_addr(dst_addr.addr_bytes);  // 占位

                        for (std::size_t j = 0; j < 6; ++j) {
                            src_addr.addr_bytes[j] = rx_mac[j];
                            dst_addr.addr_bytes[j] = tx_mac[j];
                        }

                        rte_ether_addr_copy(&src_addr, &eth_hdr->src_addr);
                        rte_ether_addr_copy(&dst_addr, &eth_hdr->dst_addr);
                    }
                }
            }
        }
    }

    // 发送数据包
    uint16_t nb_tx = tx_burst(dst_port_id, rx_buffer_, nb_rx);
    result.tx_count = nb_tx;

    // 释放未发送的数据包
    if (nb_tx < nb_rx) {
        for (uint16_t i = nb_tx; i < nb_rx; ++i) {
            rte_pktmbuf_free(rx_buffer_[i]);
        }
        result.dropped_count = (nb_rx - nb_tx);
    }

    // 刷新 TX 缓冲区
    flush_all_tx_buffers();

    return nb_rx;
}


uint16_t L2Forwarder::rx_burst(common::port_id port_id,
                                struct rte_mbuf** pkts,
                                uint16_t nb_pkts) noexcept {
    if (pkts == nullptr || nb_pkts == 0) {
        return 0;
    }

    dpdk::Ethdev* ethdev = port_manager_.get_ethdev(port_id);
    if (ethdev == nullptr) {
        return 0;
    }

    // 使用队列 0 进行接收
    uint16_t nb_rx = ethdev->rx_burst(0, pkts, nb_pkts);

    // 更新统计信息
    if (port_stats_[port_id] != nullptr) {
        uint64_t rx_bytes = 0;
        for (uint16_t i = 0; i < nb_rx; ++i) {
            rx_bytes += pkts[i]->pkt_len;
        }
        port_stats_[port_id]->add_rx_packets(nb_rx);
        port_stats_[port_id]->add_rx_bytes(rx_bytes);
    }

    return nb_rx;
}


uint16_t L2Forwarder::tx_burst(common::port_id port_id,
                                struct rte_mbuf** pkts,
                                uint16_t nb_pkts) noexcept {
    if (pkts == nullptr || nb_pkts == 0) {
        return 0;
    }

    // 使用 TX 缓冲区发送
    if (tx_buffers_[port_id] != nullptr) {
        return tx_buffers_[port_id]->send(pkts, nb_pkts);
    }

    // 直接发送
    dpdk::Ethdev* ethdev = port_manager_.get_ethdev(port_id);
    if (ethdev == nullptr) {
        return 0;
    }

    uint16_t nb_tx = ethdev->tx_burst(0, pkts, nb_pkts);

    // 更新统计信息
    if (port_stats_[port_id] != nullptr) {
        uint64_t tx_bytes = 0;
        for (uint16_t i = 0; i < nb_tx; ++i) {
            tx_bytes += pkts[i]->pkt_len;
        }
        port_stats_[port_id]->add_tx_packets(nb_tx);
        port_stats_[port_id]->add_tx_bytes(tx_bytes);

        if (nb_tx < nb_pkts) {
            port_stats_[port_id]->add_tx_dropped(nb_pkts - nb_tx);
        }
    }

    return nb_tx;
}


// ============================================================================
// 端口管理
// ============================================================================

void L2Forwarder::add_port(common::port_id port_id) {
    if (!port_manager_.has_port(port_id)) {
        throw L2ForwarderPortNotFoundException(
            "Port not found in port manager: " + std::to_string(port_id));
    }

    // 检查是否已添加
    if (has_port(port_id)) {
        return;
    }

    // 添加到端口列表
    if (forwarding_port_count_ >= common::MAX_PORTS) {
        throw L2ForwarderConfigInvalidException("Too many forwarding ports");
    }

    forwarding_ports_[forwarding_port_count_] = port_id;
    ++forwarding_port_count_;

    // 创建统计信息
    if (port_stats_[port_id] == nullptr) {
        port_stats_[port_id] = new PortStats();
    }

    // 创建 TX 缓冲区
    if (tx_buffers_[port_id] == nullptr) {
        core::TxBufferConfig tx_config;
        tx_config.buffer_size = 32;
        tx_buffers_[port_id] = new core::TxBuffer(port_id, 0, tx_config);
    }
}


void L2Forwarder::remove_port(common::port_id port_id) {
    // 从端口列表中移除
    bool found = false;
    for (uint16_t i = 0; i < forwarding_port_count_; ++i) {
        if (forwarding_ports_[i] == port_id) {
            found = true;
            // 将后面的端口前移
            for (uint16_t j = i; j < forwarding_port_count_ - 1; ++j) {
                forwarding_ports_[j] = forwarding_ports_[j + 1];
            }
            --forwarding_port_count_;
            forwarding_ports_[forwarding_port_count_] = common::INVALID_PORT_ID;
            break;
        }
    }

    if (found) {
        // 释放统计信息
        if (port_stats_[port_id] != nullptr) {
            delete port_stats_[port_id];
            port_stats_[port_id] = nullptr;
        }

        // 释放 TX 缓冲区
        if (tx_buffers_[port_id] != nullptr) {
            delete tx_buffers_[port_id];
            tx_buffers_[port_id] = nullptr;
        }
    }
}


bool L2Forwarder::has_port(common::port_id port_id) const {
    for (uint16_t i = 0; i < forwarding_port_count_; ++i) {
        if (forwarding_ports_[i] == port_id) {
            return true;
        }
    }
    return false;
}


uint16_t L2Forwarder::get_port_count() const {
    return forwarding_port_count_;
}


uint16_t L2Forwarder::get_port_list(common::port_id* port_ids,
                                     uint16_t max_ports) const {
    if (port_ids == nullptr || max_ports == 0) {
        return 0;
    }

    uint16_t count = (forwarding_port_count_ < max_ports) ?
        forwarding_port_count_ : max_ports;

    for (uint16_t i = 0; i < count; ++i) {
        port_ids[i] = forwarding_ports_[i];
    }

    return count;
}


// ============================================================================
// 统计信息
// ============================================================================

const PortStats& L2Forwarder::get_port_stats(common::port_id port_id) const {
    static PortStats empty_stats;

    if (port_id >= common::MAX_PORTS || port_stats_[port_id] == nullptr) {
        return empty_stats;
    }

    return *(port_stats_[port_id]);
}


void L2Forwarder::reset_port_stats(common::port_id port_id) {
    if (port_id < common::MAX_PORTS && port_stats_[port_id] != nullptr) {
        port_stats_[port_id]->reset();
    }
}


void L2Forwarder::reset_all_stats() {
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_stats_[i] != nullptr) {
            port_stats_[i]->reset();
        }
    }

    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        if (tx_buffers_[i] != nullptr) {
            tx_buffers_[i]->reset_stats();
        }
    }
}


// ============================================================================
// 配置查询
// ============================================================================

uint16_t L2Forwarder::get_rx_burst_size() const {
    return config_.rx_burst_size;
}


void L2Forwarder::set_rx_burst_size(uint16_t size) {
    if (size == 0 || size > MAX_RX_BURST_SIZE) {
        throw L2ForwarderConfigInvalidException(
            "Invalid RX burst size: " + std::to_string(size));
    }

    config_.rx_burst_size = size;

    // 重新分配 RX 缓冲区
    delete[] rx_buffer_;
    rx_buffer_size_ = size;
    rx_buffer_ = new struct rte_mbuf*[rx_buffer_size_];
    for (uint16_t i = 0; i < rx_buffer_size_; ++i) {
        rx_buffer_[i] = nullptr;
    }
}


bool L2Forwarder::is_mac_update_enabled() const {
    return config_.mac_update;
}


void L2Forwarder::set_mac_update_enabled(bool enabled) {
    config_.mac_update = enabled;
}


// ============================================================================
// 静态工具函数
// ============================================================================

bool L2Forwarder::validate_config(const L2ForwarderConfig& config) {
    // 检查 RX burst 大小
    if (config.rx_burst_size == 0 || config.rx_burst_size > MAX_RX_BURST_SIZE) {
        return false;
    }

    return true;
}


// ============================================================================
// 内部辅助方法
// ============================================================================

bool L2Forwarder::is_valid_port_id(common::port_id port_id) const {
    return port_id < common::MAX_PORTS && has_port(port_id);
}


uint16_t L2Forwarder::flush_tx_buffer(common::port_id port_id) noexcept {
    if (tx_buffers_[port_id] == nullptr) {
        return 0;
    }

    uint16_t nb_tx = tx_buffers_[port_id]->flush();

    // 更新统计信息
    if (port_stats_[port_id] != nullptr) {
        port_stats_[port_id]->add_tx_packets(nb_tx);
    }

    return nb_tx;
}


void L2Forwarder::flush_all_tx_buffers() noexcept {
    for (uint16_t i = 0; i < forwarding_port_count_; ++i) {
        common::port_id port_id = forwarding_ports_[i];
        flush_tx_buffer(port_id);
    }
}


void L2Forwarder::update_mac_addresses(struct rte_mbuf* pkt,
                                       const struct rte_ether_addr& old_src,
                                       const struct rte_ether_addr& new_src,
                                       const struct rte_ether_addr& new_dst) const noexcept {
    (void)old_src;  // 保留参数以备将来使用

    if (pkt == nullptr) {
        return;
    }

    struct rte_ether_hdr* eth_hdr = rte_pktmbuf_mtod(pkt, struct rte_ether_hdr*);
    if (eth_hdr == nullptr) {
        return;
    }

    // 更新源 MAC 和目标 MAC
    rte_ether_addr_copy(&new_src, &eth_hdr->src_addr);
    rte_ether_addr_copy(&new_dst, &eth_hdr->dst_addr);
}


} // namespace forwarding
} // namespace l2fwd
