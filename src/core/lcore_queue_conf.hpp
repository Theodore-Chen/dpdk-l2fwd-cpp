/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#ifndef L2FWD_CORE_LCORE_QUEUE_CONF_HPP
#define L2FWD_CORE_LCORE_QUEUE_CONF_HPP


#include <cstdint>
#include <vector>

#include "common/types.hpp"
#include "common/constants.hpp"
#include "common/result.hpp"


namespace l2fwd {
namespace core {


// ============================================================================
// 常量定义
// ============================================================================

namespace {
    /// @brief 每个 lcore 最大的 RX 队列数量
    constexpr uint16_t MAX_RX_QUEUE_PER_LCORE = 16;

    /// @brief 默认每个 lcore 的队列数量
    constexpr uint16_t DEFAULT_RX_QUEUE_PER_LCORE = 1;
}


// ============================================================================
// 错误类型定义
// ============================================================================

/// @brief lcore 队列配置错误类型
enum class LcoreQueueConfError {
    /// @brief 队列已满
    queue_full,
    /// @brief 每队列数参数无效
    invalid_queues_per_lcore,
    /// @brief lcore ID 无效
    invalid_lcore_id
};


// ============================================================================
// LcoreQueueConf 结构体
// ============================================================================

/// @brief 单个 lcore 的队列配置
///
/// 记录每个 lcore 负责轮询哪些端口的 RX 队列。
/// 参考原始 C 代码中的 lcore_queue_conf 结构体。
struct LcoreQueueConf {
    /// @brief 该 lcore 负责的 RX 端口列表
    std::vector<common::port_id> rx_port_list;

    /// @brief 默认构造函数
    LcoreQueueConf() = default;

    /// @brief 添加一个端口到该 lcore
    /// @param port_id 端口 ID
    /// @return 成功返回 ok()，失败返回错误
    common::result<void, LcoreQueueConfError> add_port(common::port_id port_id);

    /// @brief 获取端口数量
    /// @return 端口数量
    uint16_t get_port_count() const;

    /// @brief 获取指定索引的端口
    /// @param index 端口索引
    /// @return 端口 ID，如果索引越界返回 INVALID_PORT_ID
    common::port_id get_port(uint16_t index) const noexcept;

    /// @brief 清空端口列表
    void clear();

    /// @brief 检查队列是否已满
    /// @return true 已满，false 未满
    bool is_full() const;

    /// @brief 检查是否包含指定端口
    /// @param port_id 端口 ID
    /// @return true 包含，false 不包含
    bool contains_port(common::port_id port_id) const;
};


// ============================================================================
// LcoreQueueManager 类
// ============================================================================

/// @brief lcore 队列配置管理器
///
/// 功能：
/// - 管理所有 lcore 的队列配置
/// - 轮询方式分配端口到 lcore
/// - 支持每 lcore 队列数限制
///
/// 使用示例：
/// @code
/// // 创建管理器
/// auto manager = l2fwd::core::LcoreQueueManager::create();
///
/// // 设置每 lcore 队列数
/// auto result = manager->set_queues_per_lcore(1);
/// if (result.is_err()) { /* 处理错误 */ }
///
/// // 分配端口到 lcore
/// std::vector<l2fwd::common::port_id> ports = {0, 1, 2, 3};
/// uint16_t count = manager->assign_ports(ports);
///
/// // 获取 lcore 配置
/// auto conf_result = manager->get_lcore_conf(2);
/// @endcode
class LcoreQueueManager {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 工厂方法：创建管理器实例
    /// @param output 输出参数，成功时写入创建的管理器
    /// @return 成功返回 ok()，失败返回错误
    static common::result<void, LcoreQueueConfError> create(LcoreQueueManager& output);

    /// @brief 禁止拷贝
    LcoreQueueManager(const LcoreQueueManager&) = delete;

    /// @brief 禁止拷贝赋值
    LcoreQueueManager& operator=(const LcoreQueueManager&) = delete;

    /// @brief 禁止移动
    LcoreQueueManager(LcoreQueueManager&&) = delete;

    /// @brief 禁止移动赋值
    LcoreQueueManager& operator=(LcoreQueueManager&&) = delete;

    /// @brief 析构函数
    ~LcoreQueueManager() = default;


    // ========================================================================
    // 配置管理
    // ========================================================================

    /// @brief 设置每个 lcore 的队列数量
    /// @param count 队列数量
    /// @return 成功返回 ok()，失败返回错误
    common::result<void, LcoreQueueConfError> set_queues_per_lcore(uint16_t count);

    /// @brief 获取每个 lcore 的队列数量
    /// @return 队列数量
    uint16_t get_queues_per_lcore() const;


    // ========================================================================
    // 端口分配
    // ========================================================================

    /// @brief 分配端口到 lcore（轮询方式）
    /// @param ports 端口 ID 列表
    /// @return 成功分配的端口数量
    uint16_t assign_ports(const std::vector<common::port_id>& ports);

    /// @brief 清空所有配置
    void clear();


    // ========================================================================
    // 查询操作
    // ========================================================================

    /// @brief 获取指定 lcore 的配置
    /// @param lcore_id lcore ID
    /// @return 成功返回配置指针，失败返回 nullptr
    const LcoreQueueConf* get_lcore_conf(common::lcore_id lcore_id) const;

    /// @brief 获取指定 lcore 的配置（可修改）
    /// @param lcore_id lcore ID
    /// @return 成功返回配置指针，失败返回 nullptr
    LcoreQueueConf* get_lcore_conf(common::lcore_id lcore_id);

    /// @brief 获取所有已配置的 lcore ID
    /// @return lcore ID 列表
    std::vector<common::lcore_id> get_configured_lcores() const;

    /// @brief 获取已配置的 lcore 数量
    /// @return lcore 数量
    uint16_t get_configured_lcore_count() const;

    /// @brief 检查 lcore 是否已配置
    /// @param lcore_id lcore ID
    /// @return true 已配置，false 未配置
    bool is_lcore_configured(common::lcore_id lcore_id) const;


    // ========================================================================
    // 静态工具函数
    // ========================================================================

    /// @brief 检查 lcore ID 是否在有效范围内
    /// @param lcore_id lcore ID
    /// @return true 有效，false 无效
    static bool is_valid_lcore_id(common::lcore_id lcore_id);


private:
    // ========================================================================
    // 构造函数（私有，使用工厂方法）
    // ========================================================================

    /// @brief 私有默认构造函数
    LcoreQueueManager() = default;


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief 每个 lcore 的队列数量限制
    uint16_t queues_per_lcore_;

    /// @brief lcore 队列配置数组
    /// 使用 std::vector 支持动态大小
    std::vector<LcoreQueueConf> lcore_confs_;
};


} // namespace core
} // namespace l2fwd


#endif // L2FWD_CORE_LCORE_QUEUE_CONF_HPP
