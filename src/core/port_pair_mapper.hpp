/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#ifndef L2FWD_CORE_PORT_PAIR_MAPPER_HPP
#define L2FWD_CORE_PORT_PAIR_MAPPER_HPP


#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "common/types.hpp"
#include "common/constants.hpp"
#include "common/result.hpp"


namespace l2fwd {
namespace core {


// ============================================================================
// 错误类型定义
// ============================================================================

/// @brief 端口对映射配置错误类型
enum class PortPairMapperError {
    /// @brief 端口列表为空
    empty_port_list,
    /// @brief 端口 ID 超出最大值
    port_id_exceeds_max
};


// ============================================================================
// PortPairMapper 类
// ============================================================================

/// @brief 端口对映射器类
///
/// 实现 O(1) 目标端口查找，替代 MAC 学习机制。
/// 参考原始 l2fwd C 代码的 l2fwd_dst_ports[portid] 数组。
///
/// 默认映射规则（交替配对）:
/// - port0 ↔ port1
/// - port2 ↔ port3
/// - port4 ↔ port5
/// - ...
///
/// 如果端口数量为奇数，最后一个端口映射到第一个可用端口。
///
/// 使用示例：
/// @code
/// // 创建映射器
/// auto mapper = l2fwd::core::PortPairMapper::create();
///
/// // 配置默认映射
/// std::vector<l2fwd::common::port_id> ports = {0, 1, 2, 3};
/// auto result = mapper->configure_default(ports);
/// if (result.is_err()) { /* 处理错误 */ }
///
/// // 查找目标端口
/// l2fwd::common::port_id dst = mapper->get_dst_port(0);  // 返回 1
/// l2fwd::common::port_id dst = mapper->get_dst_port(1);  // 返回 0
/// @endcode
class PortPairMapper {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 工厂方法：创建映射器实例
    /// @param output 输出参数，成功时写入创建的映射器
    /// @return 成功返回 ok()，失败返回错误
    static common::result<void, PortPairMapperError> create(PortPairMapper& output);

    /// @brief 禁止拷贝
    PortPairMapper(const PortPairMapper&) = delete;

    /// @brief 禁止拷贝赋值
    PortPairMapper& operator=(const PortPairMapper&) = delete;

    /// @brief 禁止移动
    PortPairMapper(PortPairMapper&&) = delete;

    /// @brief 禁止移动赋值
    PortPairMapper& operator=(PortPairMapper&&) = delete;

    /// @brief 析构函数
    ~PortPairMapper() = default;


    // ========================================================================
    // 配置方法
    // ========================================================================

    /// @brief 配置默认端口对映射（交替配对）
    ///
    /// 映射规则:
    /// - port[n] ↔ port[n+1]（n 为偶数）
    /// - 如果端口数量为奇数，最后一个端口映射到第一个端口
    ///
    /// @param ports 端口 ID 列表
    /// @return 成功返回 ok()，失败返回错误
    common::result<void, PortPairMapperError>
        configure_default(const std::vector<common::port_id>& ports);


    // ========================================================================
    // 查询方法
    // ========================================================================

    /// @brief 获取指定源端口的目标端口
    ///
    /// @param src_port 源端口 ID
    /// @return 目标端口 ID，如果未配置则返回 INVALID_PORT_ID
    ///
    /// @note 此方法标记为 noexcept，用于数据面热路径
    /// @note 时间复杂度: O(1)
    common::port_id get_dst_port(common::port_id src_port) const noexcept;

    /// @brief 检查指定端口是否已配置映射
    ///
    /// @param port_id 端口 ID
    /// @return true 已配置，false 未配置
    bool has_mapping(common::port_id port_id) const noexcept;

    /// @brief 获取已配置的端口数量
    ///
    /// @return 端口数量
    uint16_t get_port_count() const noexcept;

    /// @brief 清空所有映射
    void clear() noexcept;


    // ========================================================================
    // 验证方法
    // ========================================================================

    /// @brief 验证当前映射配置的有效性
    ///
    /// 检查:
    /// - 所有映射的目标端口有效
    /// - 双向映射一致性（如果 port_a → port_b，则 port_b → port_a）
    ///
    /// @return true 配置有效，false 配置无效
    bool validate() const noexcept;


private:
    // ========================================================================
    // 构造函数（私有，使用工厂方法）
    // ========================================================================

    /// @brief 私有默认构造函数
    PortPairMapper() = default;


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief 目标端口映射数组
    /// dst_ports_[src_port] = dst_port
    std::array<common::port_id, common::MAX_PORTS> dst_ports_;

    /// @brief 已配置的端口数量
    uint16_t port_count_;
};


} // namespace core
} // namespace l2fwd


#endif // L2FWD_CORE_PORT_PAIR_MAPPER_HPP
