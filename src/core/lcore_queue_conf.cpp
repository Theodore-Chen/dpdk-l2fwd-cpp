/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include "core/lcore_queue_conf.hpp"

#include <algorithm>


namespace l2fwd {
namespace core {


// ============================================================================
// LcoreQueueConf 实现
// ============================================================================

common::result<void, LcoreQueueConfError>
LcoreQueueConf::add_port(common::port_id port_id) {
    if (is_full()) {
        return common::result<void, LcoreQueueConfError>(
            LcoreQueueConfError::queue_full
        );
    }
    rx_port_list.push_back(port_id);
    return common::result<void, LcoreQueueConfError>();
}


uint16_t LcoreQueueConf::get_port_count() const {
    return static_cast<uint16_t>(rx_port_list.size());
}


common::port_id LcoreQueueConf::get_port(uint16_t index) const noexcept {
    if (index >= rx_port_list.size()) {
        return common::INVALID_PORT_ID;
    }
    return rx_port_list[index];
}


void LcoreQueueConf::clear() {
    rx_port_list.clear();
}


bool LcoreQueueConf::is_full() const {
    return rx_port_list.size() >= MAX_RX_QUEUE_PER_LCORE;
}


bool LcoreQueueConf::contains_port(common::port_id port_id) const {
    return std::find(rx_port_list.begin(), rx_port_list.end(), port_id)
           != rx_port_list.end();
}


// ============================================================================
// LcoreQueueManager 实现
// ============================================================================

common::result<void, LcoreQueueConfError>
LcoreQueueManager::create(LcoreQueueManager& output) {
    // 在 output 上使用 placement new 并初始化成员
    new (&output) LcoreQueueManager();
    // 手动初始化成员变量（因为 = default 不会初始化）
    output.queues_per_lcore_ = DEFAULT_RX_QUEUE_PER_LCORE;
    output.lcore_confs_.resize(common::MAX_PORTS);
    return common::result<void, LcoreQueueConfError>();
}


common::result<void, LcoreQueueConfError>
LcoreQueueManager::set_queues_per_lcore(uint16_t count) {
    if (count == 0 || count > MAX_RX_QUEUE_PER_LCORE) {
        return common::result<void, LcoreQueueConfError>(
            LcoreQueueConfError::invalid_queues_per_lcore
        );
    }
    queues_per_lcore_ = count;
    return common::result<void, LcoreQueueConfError>();
}


uint16_t LcoreQueueManager::get_queues_per_lcore() const {
    return queues_per_lcore_;
}


uint16_t LcoreQueueManager::assign_ports(
    const std::vector<common::port_id>& ports) {

    if (ports.empty()) {
        return 0;
    }

    uint16_t assigned_count = 0;
    common::lcore_id current_lcore = 0;

    for (std::size_t i = 0; i < ports.size(); ++i) {
        // 查找下一个可用的 lcore
        while (current_lcore < lcore_confs_.size()) {
            LcoreQueueConf& conf = lcore_confs_[current_lcore];
            if (conf.get_port_count() < queues_per_lcore_) {
                // 找到有空间的 lcore
                auto result = conf.add_port(ports[i]);
                if (result.is_ok()) {
                    ++assigned_count;
                }
                break;
            }
            ++current_lcore;
        }

        if (current_lcore >= lcore_confs_.size()) {
            // 没有更多可用的 lcore
            break;
        }
    }

    return assigned_count;
}


void LcoreQueueManager::clear() {
    for (std::size_t i = 0; i < lcore_confs_.size(); ++i) {
        lcore_confs_[i].clear();
    }
}


const LcoreQueueConf* LcoreQueueManager::get_lcore_conf(
    common::lcore_id lcore_id) const {

    if (!is_valid_lcore_id(lcore_id)) {
        return nullptr;
    }
    return &lcore_confs_[lcore_id];
}


LcoreQueueConf* LcoreQueueManager::get_lcore_conf(common::lcore_id lcore_id) {
    if (!is_valid_lcore_id(lcore_id)) {
        return nullptr;
    }
    return &lcore_confs_[lcore_id];
}


std::vector<common::lcore_id> LcoreQueueManager::get_configured_lcores() const {
    std::vector<common::lcore_id> result;

    for (std::size_t i = 0; i < lcore_confs_.size(); ++i) {
        if (lcore_confs_[i].get_port_count() > 0) {
            result.push_back(static_cast<common::lcore_id>(i));
        }
    }

    return result;
}


uint16_t LcoreQueueManager::get_configured_lcore_count() const {
    uint16_t count = 0;

    for (std::size_t i = 0; i < lcore_confs_.size(); ++i) {
        if (lcore_confs_[i].get_port_count() > 0) {
            ++count;
        }
    }

    return count;
}


bool LcoreQueueManager::is_lcore_configured(common::lcore_id lcore_id) const {
    if (!is_valid_lcore_id(lcore_id)) {
        return false;
    }
    return lcore_confs_[lcore_id].get_port_count() > 0;
}


bool LcoreQueueManager::is_valid_lcore_id(common::lcore_id lcore_id) {
    // DPDK lcore ID 通常不超过 RTE_MAX_LCORE
    // 这里使用一个合理的上限
    return lcore_id < 256;
}


} // namespace core
} // namespace l2fwd
