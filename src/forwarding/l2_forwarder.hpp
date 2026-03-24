/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#ifndef L2FWD_FORWARDING_L2_FORWARDER_HPP
#define L2FWD_FORWARDING_L2_FORWARDER_HPP


#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "common/types.hpp"
#include "common/constants.hpp"
#include "core/port_manager.hpp"
#include "core/port_pair_mapper.hpp"
#include "core/tx_buffer.hpp"
#include "forwarding/port_stats.hpp"

// DPDK 头文件
extern "C" {
#include <rte_ethdev.h>
#include <rte_mbuf.h>
#include <rte_ether.h>
}


namespace l2fwd {
namespace forwarding {


// ============================================================================
// 常量定义
// ============================================================================

namespace {
    /// @brief 默认 RX burst 大小
    constexpr uint16_t DEFAULT_RX_BURST_SIZE = 32;

    /// @brief 最大 RX burst 大小
    constexpr uint16_t MAX_RX_BURST_SIZE = 512;

    /// @brief 默认 MAC 地址更新标志
    constexpr bool DEFAULT_MAC_UPDATE = true;
}


// ============================================================================
// 异常类型定义
// ============================================================================

/// @brief L2 转发器异常基类
class L2ForwarderException : public std::runtime_error {
public:
    explicit L2ForwarderException(const std::string& msg)
        : std::runtime_error(msg) {}
};


/// @brief L2 转发器配置无效异常
class L2ForwarderConfigInvalidException : public L2ForwarderException {
public:
    explicit L2ForwarderConfigInvalidException(const std::string& msg)
        : L2ForwarderException(msg) {}
};


/// @brief 端口未找到异常
class L2ForwarderPortNotFoundException : public L2ForwarderException {
public:
    explicit L2ForwarderPortNotFoundException(const std::string& msg)
        : L2ForwarderException(msg) {}
};


// ============================================================================
// L2 转发器配置结构
// ============================================================================

/// @brief L2 转发器配置参数
struct L2ForwarderConfig {
    /// @brief RX burst 大小
    uint16_t rx_burst_size;

    /// @brief 是否更新 MAC 地址（源/目标地址替换）
    bool mac_update;

    /// @brief 默认构造函数
    L2ForwarderConfig()
        : rx_burst_size(DEFAULT_RX_BURST_SIZE),
          mac_update(DEFAULT_MAC_UPDATE) {}
};


// ============================================================================
// L2 转发结果结构
// ============================================================================

/// @brief 单次转发的结果统计
struct ForwardResult {
    /// @brief 接收的包数量
    uint16_t rx_count;

    /// @brief 发送的包数量
    uint16_t tx_count;

    /// @brief 丢弃的包数量
    uint16_t dropped_count;

    /// @brief 默认构造函数
    ForwardResult()
        : rx_count(0),
          tx_count(0),
          dropped_count(0) {}

    /// @brief 重置结果
    void reset() noexcept {
        rx_count = 0;
        tx_count = 0;
        dropped_count = 0;
    }
};


// ============================================================================
// L2Forwarder 类
// ============================================================================

/// @brief L2 转发器类（简化版）
///
/// 功能：
/// - 从端口接收数据包（RX burst）
/// - 使用端口对映射查找目标端口
/// - 转发数据包到目标端口（TX burst）
/// - 可选的 MAC 地址更新
/// - 统计信息收集
///
/// 使用示例：
/// @code
/// // 创建 L2 转发器
/// l2fwd::forwarding::L2ForwarderConfig config;
/// l2fwd::forwarding::L2Forwarder forwarder(port_manager, port_mapper, config);
///
/// // 添加端口（通过 PortPairMapper 配置）
/// forwarder.add_port(0);
/// forwarder.add_port(1);
///
/// // 主转发循环
/// l2fwd::forwarding::ForwardResult result;
/// for (uint16_t port_id : forwarder.get_port_list()) {
///     forwarder.forward_packets(port_id, result);
/// }
/// @endcode
class L2Forwarder {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 构造函数
    /// @param port_manager 端口管理器引用
    /// @param port_mapper 端口对映射器引用
    /// @param config 转发器配置
    /// @throws L2ForwarderConfigInvalidException 配置无效
    L2Forwarder(core::PortManager& port_manager,
                core::PortPairMapper& port_mapper,
                const L2ForwarderConfig& config);

    /// @brief 禁止拷贝
    L2Forwarder(const L2Forwarder&) = delete;

    /// @brief 禁止拷贝赋值
    L2Forwarder& operator=(const L2Forwarder&) = delete;

    /// @brief 禁止移动
    L2Forwarder(L2Forwarder&&) = delete;

    /// @brief 禁止移动赋值
    L2Forwarder& operator=(L2Forwarder&&) = delete;

    /// @brief 析构函数
    ~L2Forwarder();


    // ========================================================================
    // 数据面操作（noexcept 保证）
    // ========================================================================

    /// @brief 转发数据包（从指定端口接收并转发）
    /// @param rx_port_id 接收端口 ID
    /// @param result 转发结果统计
    /// @return 实际接收的包数量
    /// @note 满足数据面 noexcept 要求
    uint16_t forward_packets(common::port_id rx_port_id,
                             ForwardResult& result) noexcept;

    /// @brief 从指定端口接收数据包
    /// @param port_id 端口 ID
    /// @param pkts 接收的 mbuf 数组
    /// @param nb_pkts 可接收的最大包数量
    /// @return 实际接收的包数量
    /// @note 满足数据面 noexcept 要求
    uint16_t rx_burst(common::port_id port_id,
                      struct rte_mbuf** pkts,
                      uint16_t nb_pkts) noexcept;

    /// @brief 发送数据包到指定端口
    /// @param port_id 端口 ID
    /// @param pkts 要发送的 mbuf 数组
    /// @param nb_pkts 要发送的包数量
    /// @return 实际发送的包数量
    /// @note 满足数据面 noexcept 要求
    uint16_t tx_burst(common::port_id port_id,
                      struct rte_mbuf** pkts,
                      uint16_t nb_pkts) noexcept;


    // ========================================================================
    // 端口管理
    // ========================================================================

    /// @brief 添加转发端口
    /// @param port_id 端口 ID
    /// @throws L2ForwarderPortNotFoundException 端口不存在
    void add_port(common::port_id port_id);

    /// @brief 移除转发端口
    /// @param port_id 端口 ID
    void remove_port(common::port_id port_id);

    /// @brief 检查端口是否存在
    /// @param port_id 端口 ID
    /// @return true 存在，false 不存在
    bool has_port(common::port_id port_id) const;

    /// @brief 获取端口数量
    /// @return 端口数量
    uint16_t get_port_count() const;

    /// @brief 获取端口列表
    /// @param port_ids 输出端口 ID 数组
    /// @param max_ports 数组最大容量
    /// @return 实际端口数量
    uint16_t get_port_list(common::port_id* port_ids, uint16_t max_ports) const;


    // ========================================================================
    // 统计信息
    // ========================================================================

    /// @brief 获取端口统计信息
    /// @param port_id 端口 ID
    /// @return 端口统计信息
    const PortStats& get_port_stats(common::port_id port_id) const;

    /// @brief 重置端口统计信息
    /// @param port_id 端口 ID
    void reset_port_stats(common::port_id port_id);

    /// @brief 重置所有端口统计信息
    void reset_all_stats();


    // ========================================================================
    // 配置查询
    // ========================================================================

    /// @brief 获取 RX burst 大小
    /// @return RX burst 大小
    uint16_t get_rx_burst_size() const;

    /// @brief 设置 RX burst 大小
    /// @param size RX burst 大小
    /// @throws L2ForwarderConfigInvalidException 参数无效
    void set_rx_burst_size(uint16_t size);

    /// @brief 获取是否更新 MAC 地址
    /// @return true 更新，false 不更新
    bool is_mac_update_enabled() const;

    /// @brief 设置是否更新 MAC 地址
    /// @param enabled true 启用，false 禁用
    void set_mac_update_enabled(bool enabled);


    // ========================================================================
    // 静态工具函数
    // ========================================================================

    /// @brief 验证转发器配置
    /// @param config 转发器配置
    /// @return true 有效，false 无效
    static bool validate_config(const L2ForwarderConfig& config);


private:
    // ========================================================================
    // 内部辅助方法
    // ========================================================================

    /// @brief 检查端口 ID 是否有效
    /// @param port_id 端口 ID
    /// @return true 有效，false 无效
    bool is_valid_port_id(common::port_id port_id) const;

    /// @brief 刷新指定端口的 TX 缓冲区
    /// @param port_id 端口 ID
    /// @return 实际发送的包数量
    uint16_t flush_tx_buffer(common::port_id port_id) noexcept;

    /// @brief 刷新所有端口的 TX 缓冲区
    void flush_all_tx_buffers() noexcept;

    /// @brief 更新以太网头的 MAC 地址
    /// @param pkt mbuf 指针
    /// @param old_src 旧源 MAC 地址
    /// @param new_src 新源 MAC 地址
    /// @param new_dst 新目标 MAC 地址
    void update_mac_addresses(struct rte_mbuf* pkt,
                              const struct rte_ether_addr& old_src,
                              const struct rte_ether_addr& new_src,
                              const struct rte_ether_addr& new_dst) const noexcept;


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief 端口管理器引用
    core::PortManager& port_manager_;

    /// @brief 端口对映射器引用
    core::PortPairMapper& port_mapper_;

    /// @brief 转发器配置
    L2ForwarderConfig config_;

    /// @brief 转发端口列表
    std::array<common::port_id, common::MAX_PORTS> forwarding_ports_;

    /// @brief 转发端口数量
    uint16_t forwarding_port_count_;

    /// @brief 端口统计信息数组
    std::array<PortStats*, common::MAX_PORTS> port_stats_;

    /// @brief TX 缓冲区数组
    std::array<core::TxBuffer*, common::MAX_PORTS> tx_buffers_;

    /// @brief RX mbuf 缓冲区
    struct rte_mbuf** rx_buffer_;

    /// @brief RX 缓冲区大小
    uint16_t rx_buffer_size_;
};


} // namespace forwarding
} // namespace l2fwd


#endif // L2FWD_FORWARDING_L2_FORWARDER_HPP
