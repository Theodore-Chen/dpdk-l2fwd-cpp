/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include "core/port_pair_mapper.hpp"


namespace l2fwd {
namespace core {


// ============================================================================
// 构造函数
// ============================================================================

common::result<void, PortPairMapperError>
PortPairMapper::create(PortPairMapper& output) {
    // 在 output 上使用 placement new 并初始化成员
    new (&output) PortPairMapper();
    // 手动初始化成员变量
    output.dst_ports_.fill(common::INVALID_PORT_ID);
    output.port_count_ = 0;
    return common::result<void, PortPairMapperError>();
}


// ============================================================================
// 配置方法
// ============================================================================

common::result<void, PortPairMapperError>
PortPairMapper::configure_default(const std::vector<common::port_id>& ports) {
    // 验证端口数量
    if (ports.empty()) {
        return common::result<void, PortPairMapperError>(
            PortPairMapperError::empty_port_list
        );
    }

    // 验证所有端口 ID 有效
    for (const auto& port_id : ports) {
        if (port_id >= common::MAX_PORTS) {
            return common::result<void, PortPairMapperError>(
                PortPairMapperError::port_id_exceeds_max
            );
        }
    }

    // 清空现有配置
    dst_ports_.fill(common::INVALID_PORT_ID);
    port_count_ = static_cast<uint16_t>(ports.size());

    // 配置交替配对: port[n] ↔ port[n+1]
    // 参考原始 l2fwd 代码的配对逻辑
    const std::size_t nb_ports = ports.size();

    for (std::size_t i = 0; i < nb_ports; ++i) {
        const common::port_id current_port = ports[i];

        if (i % 2 == 0) {
            // 偶数索引，尝试映射到下一个端口
            if (i + 1 < nb_ports) {
                // 存在下一个端口，配对
                const common::port_id next_port = ports[i + 1];
                dst_ports_[current_port] = next_port;
                dst_ports_[next_port] = current_port;
            } else {
                // 最后一个端口且为奇数总数，自映射
                dst_ports_[current_port] = current_port;
            }
        }
        // 奇数索引在前一次迭代中已经处理
    }

    return common::result<void, PortPairMapperError>();
}


// ============================================================================
// 查询方法
// ============================================================================

common::port_id PortPairMapper::get_dst_port(common::port_id src_port) const noexcept {
    if (src_port >= common::MAX_PORTS) {
        return common::INVALID_PORT_ID;
    }
    return dst_ports_[src_port];
}


bool PortPairMapper::has_mapping(common::port_id port_id) const noexcept {
    if (port_id >= common::MAX_PORTS) {
        return false;
    }
    return dst_ports_[port_id] != common::INVALID_PORT_ID;
}


uint16_t PortPairMapper::get_port_count() const noexcept {
    return port_count_;
}


void PortPairMapper::clear() noexcept {
    dst_ports_.fill(common::INVALID_PORT_ID);
    port_count_ = 0;
}


// ============================================================================
// 验证方法
// ============================================================================

bool PortPairMapper::validate() const noexcept {
    // 检查双向映射一致性
    // 如果 port_a → port_b，则应该有 port_b → port_a
    for (uint16_t i = 0; i < common::MAX_PORTS; ++i) {
        const common::port_id dst = dst_ports_[i];

        // 跳过未配置的端口
        if (dst == common::INVALID_PORT_ID) {
            continue;
        }

        // 检查目标端口是否有效
        if (dst >= common::MAX_PORTS) {
            return false;
        }

        // 检查双向映射一致性
        const common::port_id reverse_dst = dst_ports_[dst];
        if (reverse_dst != i) {
            return false;
        }
    }

    return true;
}


} // namespace core
} // namespace l2fwd
