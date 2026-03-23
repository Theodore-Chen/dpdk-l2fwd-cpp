#ifndef L2FWD_FORWARDING_L2_FORWARDER_HPP
#define L2FWD_FORWARDING_L2_FORWARDER_HPP


#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "common/types.hpp"
#include "common/constants.hpp"
#include "dpdk/ethdev.hpp"
#include "core/port_manager.hpp"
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

    /// @brief 默认 MAC 地址老化时间（秒）
    constexpr uint32_t DEFAULT_MAC_AGING_TIME = 300;

    /// @brief MAC 表大小（每个端口）
    constexpr uint32_t MAC_TABLE_SIZE = 4096;

    /// @brief 广播 MAC 地址特征（第一字节最低位为 1）
    constexpr uint8_t BROADCAST_MAC_BYTE0 = 0xFF;

    /// @brief 多播 MAC 地址特征（第一字节最低位为 1）
    constexpr uint8_t MULTICAST_MAC_MASK = 0x01;
} // namespace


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
// MAC 表条目结构
// ============================================================================

/// @brief MAC 表条目
struct MacTableEntry {
    /// @brief MAC 地址
    dpdk::MacAddr mac_addr;

    /// @brief 端口 ID
    common::port_id port_id;

    /// @brief 最后更新时间戳（TSC）
    common::timestamp last_seen;

    /// @brief 是否有效
    bool valid;

    /// @brief 默认构造函数
    MacTableEntry()
        : mac_addr(),
          port_id(common::INVALID_PORT_ID),
          last_seen(0),
          valid(false) {}
};


// ============================================================================
// L2 转发器配置结构
// ============================================================================

/// @brief L2 转发器配置参数
struct L2ForwarderConfig {
    /// @brief RX burst 大小
    uint16_t rx_burst_size;

    /// @brief MAC 地址老化时间（秒）
    uint32_t mac_aging_time;

    /// @brief 是否启用 MAC 地址学习
    bool mac_learning_enabled;

    /// @brief 是否启用 MAC 地址老化
    bool mac_aging_enabled;

    /// @brief 默认构造函数
    L2ForwarderConfig()
        : rx_burst_size(DEFAULT_RX_BURST_SIZE),
          mac_aging_time(DEFAULT_MAC_AGING_TIME),
          mac_learning_enabled(true),
          mac_aging_enabled(true) {}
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

    /// @brief 学习的 MAC 地址数量
    uint16_t learned_count;

    /// @brief 老化的 MAC 地址数量
    uint16_t aged_count;

    /// @brief 默认构造函数
    ForwardResult()
        : rx_count(0),
          tx_count(0),
          dropped_count(0),
          learned_count(0),
          aged_count(0) {}


    /// @brief 重置结果
    void reset() {
        rx_count = 0;
        tx_count = 0;
        dropped_count = 0;
        learned_count = 0;
        aged_count = 0;
    }
};


// ============================================================================
// L2Forwarder 类
// ============================================================================

/// @brief L2 转发器类
///
/// 功能：
/// - 从端口接收数据包（RX burst）
/// - MAC 地址学习（学习源 MAC 到端口映射）
/// - MAC 地址查找（查找目的 MAC 的转发端口）
/// - 转发数据包到目标端口（TX burst）
/// - MAC 地址老化（清除过期条目）
/// - 统计信息收集
///
/// 使用示例：
/// @code
/// // 创建 L2 转发器
/// l2fwd::forwarding::L2ForwarderConfig config;
/// l2fwd::forwarding::L2Forwarder forwarder(port_manager, config);
///
/// // 添加端口
/// forwarder.add_port(0);
/// forwarder.add_port(1);
///
/// // 主转发循环
/// l2fwd::forwarding::ForwardResult result;
/// for (uint16_t port_id : forwarder.get_port_list()) {
///     forwarder.forward_packets(port_id, result);
/// }
///
/// // 定期老化 MAC 表
/// forwarder.age_mac_entries();
///
/// // 获取统计信息
/// const auto& stats = forwarder.get_port_stats(0);
/// @endcode
class L2Forwarder {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 构造函数
    /// @param port_manager 端口管理器引用
    /// @param config 转发器配置
    /// @throws L2ForwarderConfigInvalidException 配置无效
    L2Forwarder(core::PortManager& port_manager,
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

    /// @brief 学习源 MAC 地址
    /// @param mac_addr 源 MAC 地址
    /// @param port_id 接收端口 ID
    /// @return true 学习成功，false 失败
    /// @note 满足数据面 noexcept 要求
    bool learn_mac_addr(const dpdk::MacAddr& mac_addr,
                        common::port_id port_id) noexcept;

    /// @brief 查找目的 MAC 地址的转发端口
    /// @param mac_addr 目的 MAC 地址
    /// @return 转发端口 ID，未找到返回 INVALID_PORT_ID
    /// @note 满足数据面 noexcept 要求
    common::port_id lookup_mac_addr(const dpdk::MacAddr& mac_addr) noexcept;


    // ========================================================================
    // MAC 表操作
    // ========================================================================

    /// @brief 老化 MAC 表条目
    /// @return 老化的条目数量
    uint32_t age_mac_entries();

    /// @brief 清空 MAC 表
    void clear_mac_table();

    /// @brief 获取 MAC 表条目数量
    /// @return 条目数量
    uint32_t get_mac_table_size() const;

    /// @brief 获取 MAC 表容量
    /// @return 表容量
    uint32_t get_mac_table_capacity() const;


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

    /// @brief 获取 MAC 老化时间
    /// @return 老化时间（秒）
    uint32_t get_mac_aging_time() const;

    /// @brief 设置 MAC 老化时间
    /// @param seconds 老化时间（秒）
    void set_mac_aging_time(uint32_t seconds);

    /// @brief 检查是否启用 MAC 学习
    /// @return true 已启用，false 未启用
    bool is_mac_learning_enabled() const;

    /// @brief 启用/禁用 MAC 学习
    /// @param enabled true 启用，false 禁用
    void set_mac_learning_enabled(bool enabled);

    /// @brief 检查是否启用 MAC 老化
    /// @return true 已启用，false 未启用
    bool is_mac_aging_enabled() const;

    /// @brief 启用/禁用 MAC 老化
    /// @param enabled true 启用，false 禁用
    void set_mac_aging_enabled(bool enabled);


    // ========================================================================
    // 静态工具函数
    // ========================================================================

    /// @brief 检查 MAC 地址是否为广播地址
    /// @param mac_addr MAC 地址
    /// @return true 是广播地址，false 不是
    static bool is_broadcast_mac(const dpdk::MacAddr& mac_addr);

    /// @brief 检查 MAC 地址是否为多播地址
    /// @param mac_addr MAC 地址
    /// @return true 是多播地址，false 不是
    static bool is_multicast_mac(const dpdk::MacAddr& mac_addr);

    /// @brief 验证转发器配置
    /// @param config 转发器配置
    /// @return true 有效，false 无效
    static bool validate_config(const L2ForwarderConfig& config);


private:
    // ========================================================================
    // 内部辅助方法
    // ========================================================================

    /// @brief 获取 MAC 表索引
    /// @param mac_addr MAC 地址
    /// @return 表索引
    uint32_t get_mac_table_index(const dpdk::MacAddr& mac_addr) const;

    /// @brief 检查 MAC 表条目是否过期
    /// @param entry MAC 表条目
    /// @return true 已过期，false 未过期
    bool is_mac_entry_expired(const MacTableEntry& entry) const;

    /// @brief 获取当前时间戳（秒）
    /// @return 时间戳
    uint32_t get_current_seconds() const;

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

    /// @brief 从以太网头提取源 MAC 地址
    /// @param pkt mbuf 指针
    /// @return 源 MAC 地址
    dpdk::MacAddr extract_src_mac(struct rte_mbuf* pkt) const noexcept;

    /// @brief 从以太网头提取目的 MAC 地址
    /// @param pkt mbuf 指针
    /// @return 目的 MAC 地址
    dpdk::MacAddr extract_dst_mac(struct rte_mbuf* pkt) const noexcept;


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief 端口管理器引用
    core::PortManager& port_manager_;

    /// @brief 转发器配置
    L2ForwarderConfig config_;

    /// @brief MAC 表
    std::array<MacTableEntry, MAC_TABLE_SIZE> mac_table_;

    /// @brief MAC 表条目数量
    uint32_t mac_table_count_;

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
