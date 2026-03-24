/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include "forwarding/l2fwd_main_loop.hpp"

#include <cstring>
#include <array>


namespace l2fwd {
namespace forwarding {


// ============================================================================
// 静态成员变量初始化
// ============================================================================

std::atomic<bool> L2fwdMainLoop::force_quit_{false};


// ============================================================================
// SimplePortPairMapper 实现
// ============================================================================

SimplePortPairMapper::SimplePortPairMapper(
    const std::vector<common::port_id>& ports) {

    // 初始化为无效端口
    dst_ports_.fill(common::INVALID_PORT_ID);

    configure_default_mapping(ports);
}


void SimplePortPairMapper::configure_default_mapping(
    const std::vector<common::port_id>& ports) {

    // 先重置所有映射
    dst_ports_.fill(common::INVALID_PORT_ID);

    // 单个端口情况：映射到自己
    if (ports.size() == 1) {
        common::port_id p = ports[0];
        if (p < common::MAX_PORTS) {
            dst_ports_[p] = p;
        }
        return;
    }

    // 简单交替配对: port[i] <-> port[i+1]
    // port[0] -> port[1], port[1] -> port[0]
    // port[2] -> port[3], port[3] -> port[2]

    std::size_t i = 0;
    while (i + 1 < ports.size()) {
        common::port_id p0 = ports[i];
        common::port_id p1 = ports[i + 1];

        if (p0 < common::MAX_PORTS && p1 < common::MAX_PORTS) {
            dst_ports_[p0] = p1;
            dst_ports_[p1] = p0;
        }

        i += 2;
    }

    // 如果端口数量是奇数，最后一个端口映射到第一个端口
    // 但不覆盖第一个端口的已有配对
    if (ports.size() % 2 == 1 && !ports.empty() && ports.size() >= 3) {
        common::port_id last_port = ports.back();

        if (last_port < common::MAX_PORTS) {
            // 最后一个端口映射到第一个
            dst_ports_[last_port] = ports.front();
        }
    }
}


common::port_id SimplePortPairMapper::get_dst_port(
    common::port_id src_port) const noexcept {

    if (src_port >= dst_ports_.size()) {
        return common::INVALID_PORT_ID;
    }
    return dst_ports_[src_port];
}


// ============================================================================
// L2fwdMainLoop 实现
// ============================================================================

L2fwdMainLoop::L2fwdMainLoop(IPortPairMapper& port_mapper,
                             const core::LcoreQueueConf& lcore_conf)
    : port_mapper_(port_mapper),
      lcore_conf_(lcore_conf),
      tx_buffers_{},
      drain_tsc_(0),
      timer_period_tsc_(0),
      stats_callback_(nullptr),
      mac_updating_enabled_(false),
      rx_pkts_(nullptr) {

    // 初始化 TX 缓冲区数组为空指针
    tx_buffers_.fill(nullptr);

    // 设置默认 TX 刷新间隔
    set_tx_drain_interval_us(DEFAULT_TX_DRAIN_US);

    // 分配 RX mbuf 缓冲区
    rx_pkts_ = new struct rte_mbuf*[MAX_PKT_BURST];
    std::memset(rx_pkts_, 0, sizeof(struct rte_mbuf*) * MAX_PKT_BURST);
}


void L2fwdMainLoop::set_tx_buffer(common::port_id port_id,
                                  core::TxBuffer* tx_buffer) {
    if (port_id < tx_buffers_.size()) {
        tx_buffers_[port_id] = tx_buffer;
    }
}


void L2fwdMainLoop::set_tx_drain_interval_us(uint32_t interval_us) {
    if (!is_valid_drain_interval(interval_us)) {
        interval_us = DEFAULT_TX_DRAIN_US;
    }

    // 转换为 TSC 周期
    uint64_t tsc_hz = rte_get_tsc_hz();
    drain_tsc_ = (tsc_hz + 1000000 - 1) / 1000000 * interval_us;
}


void L2fwdMainLoop::set_stats_period_us(uint64_t interval_us) {
    if (interval_us == 0) {
        timer_period_tsc_ = 0;
        return;
    }

    // 转换为 TSC 周期
    uint64_t tsc_hz = rte_get_tsc_hz();
    timer_period_tsc_ = (tsc_hz + 1000000 - 1) / 1000000 * interval_us;
}


void L2fwdMainLoop::set_stats_print_callback(StatsPrintCallback callback) {
    stats_callback_ = std::move(callback);
}


void L2fwdMainLoop::set_mac_updating_enabled(bool enable) {
    mac_updating_enabled_ = enable;
}


void L2fwdMainLoop::set_force_quit(bool quit) {
    force_quit_.store(quit, std::memory_order_relaxed);
}


bool L2fwdMainLoop::should_quit() {
    return force_quit_.load(std::memory_order_relaxed);
}


void L2fwdMainLoop::run() noexcept {
    common::lcore_id lcore_id = get_current_lcore();
    (void)lcore_id;  // 保留以备将来日志使用

    // 如果没有分配端口，直接返回
    if (lcore_conf_.get_port_count() == 0) {
        return;
    }

    // 时间戳变量
    uint64_t prev_tsc = 0;
    uint64_t cur_tsc = 0;
    uint64_t diff_tsc = 0;
    uint64_t timer_tsc = 0;  // 保留以备将来扩展使用
    (void)timer_tsc;

    // 主循环
    while (!should_quit()) {
        cur_tsc = rte_rdtsc();
        diff_tsc = cur_tsc - prev_tsc;

        // TX buffer 定时刷新
        if (diff_tsc > drain_tsc_) {
            flush_tx_buffers();

            // 统计打印（仅主 lcore）
            print_stats_if_needed();

            prev_tsc = cur_tsc;
        }

        // RX burst 并转发
        process_rx_ports();
    }

    // 退出前刷新所有 TX 缓冲区
    flush_tx_buffers();
}


bool L2fwdMainLoop::is_valid_drain_interval(uint32_t interval_us) {
    return interval_us >= MIN_TX_DRAIN_US && interval_us <= MAX_TX_DRAIN_US;
}


void L2fwdMainLoop::flush_tx_buffers() noexcept {
    // 遍历当前 lcore 负责的所有 RX 端口
    for (uint16_t i = 0; i < lcore_conf_.get_port_count(); ++i) {
        common::port_id rx_port = lcore_conf_.get_port(i);

        // 获取目标端口
        common::port_id dst_port = port_mapper_.get_dst_port(rx_port);
        if (dst_port == common::INVALID_PORT_ID) {
            continue;
        }

        // 刷新目标端口的 TX 缓冲区
        if (dst_port < tx_buffers_.size() && tx_buffers_[dst_port] != nullptr) {
            tx_buffers_[dst_port]->flush();
        }
    }
}


void L2fwdMainLoop::process_rx_ports() noexcept {
    // 遍历当前 lcore 负责的所有 RX 端口
    for (uint16_t i = 0; i < lcore_conf_.get_port_count(); ++i) {
        common::port_id rx_port = lcore_conf_.get_port(i);

        // RX burst
        uint16_t nb_rx = rte_eth_rx_burst(rx_port, 0, rx_pkts_, MAX_PKT_BURST);

        if (nb_rx == 0) {
            continue;
        }

        // 转发每个数据包
        for (uint16_t j = 0; j < nb_rx; ++j) {
            // 预取数据包
            rte_prefetch0(rte_pktmbuf_mtod(rx_pkts_[j], void*));

            simple_forward(rx_pkts_[j], rx_port);
        }
    }
}


void L2fwdMainLoop::simple_forward(struct rte_mbuf* mbuf,
                                   common::port_id rx_port) noexcept {
    // 获取目标端口
    common::port_id dst_port = port_mapper_.get_dst_port(rx_port);
    if (dst_port == common::INVALID_PORT_ID) {
        // 无效目标端口，释放数据包
        rte_pktmbuf_free(mbuf);
        return;
    }

    // 可选 MAC 地址更新
    if (mac_updating_enabled_) {
        update_mac_addr(mbuf, dst_port);
    }

    // 发送到 TX 缓冲区
    if (dst_port < tx_buffers_.size() && tx_buffers_[dst_port] != nullptr) {
        tx_buffers_[dst_port]->send(mbuf);
    } else {
        // 没有 TX 缓冲区，直接发送
        struct rte_mbuf* pkts[1] = {mbuf};
        rte_eth_tx_burst(dst_port, 0, pkts, 1);
    }
}


void L2fwdMainLoop::update_mac_addr(struct rte_mbuf* mbuf,
                                    common::port_id dst_port) noexcept {
    // 获取以太网头
    struct rte_ether_hdr* eth_hdr = rte_pktmbuf_mtod(mbuf, struct rte_ether_hdr*);

    // 获取目标端口的 MAC 地址
    struct rte_ether_addr dst_mac_addr;
    rte_eth_macaddr_get(dst_port, &dst_mac_addr);

    // 源 MAC 地址改为当前端口的 MAC
    struct rte_ether_addr src_mac_addr;
    rte_eth_macaddr_get(dst_port, &src_mac_addr);

    // 更新以太网头
    rte_ether_addr_copy(&dst_mac_addr, &eth_hdr->dst_addr);
    rte_ether_addr_copy(&src_mac_addr, &eth_hdr->src_addr);
}


void L2fwdMainLoop::print_stats_if_needed() {
    // 仅在主 lcore 上执行
    if (!is_main_lcore()) {
        return;
    }

    // 检查是否设置了统计打印回调
    if (stats_callback_) {
        stats_callback_();
    }
}


bool L2fwdMainLoop::is_main_lcore() const noexcept {
    return get_current_lcore() == rte_get_main_lcore();
}


common::lcore_id L2fwdMainLoop::get_current_lcore() const noexcept {
    return rte_lcore_id();
}


} // namespace forwarding
} // namespace l2fwd
