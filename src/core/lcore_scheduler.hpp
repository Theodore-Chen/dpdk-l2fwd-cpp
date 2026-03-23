#ifndef L2FWD_CORE_LCORE_SCHEDULER_HPP
#define L2FWD_CORE_LCORE_SCHEDULER_HPP


#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "common/types.hpp"
#include "common/constants.hpp"


// DPDK lcore 头文件
extern "C" {
#include <rte_lcore.h>
}


namespace l2fwd {
namespace core {


// ============================================================================
// 常量定义
// ============================================================================

namespace {
    /// @brief 最大 lcore 任务数量
    constexpr uint16_t MAX_LCORE_TASKS = 256;

    /// @brief 任务名称最大长度
    constexpr std::size_t TASK_NAME_MAX_LEN = 64;
}


// ============================================================================
// 异常类型定义
// ============================================================================

/// @brief lcore 调度器异常基类
class LcoreSchedulerException : public std::runtime_error {
public:
    explicit LcoreSchedulerException(const std::string& msg)
        : std::runtime_error(msg) {}
};


/// @brief lcore 分配失败异常
class LcoreAllocationException : public LcoreSchedulerException {
public:
    explicit LcoreAllocationException(const std::string& msg)
        : LcoreSchedulerException(msg) {}
};


/// @brief 无可用 lcore 异常
class NoAvailableLcoreException : public LcoreSchedulerException {
public:
    explicit NoAvailableLcoreException(const std::string& msg)
        : LcoreSchedulerException(msg) {}
};


/// @brief lcore 启动失败异常
class LcoreLaunchException : public LcoreSchedulerException {
public:
    explicit LcoreLaunchException(const std::string& msg)
        : LcoreSchedulerException(msg) {}
};


/// @brief lcore 无效异常
class InvalidLcoreException : public LcoreSchedulerException {
public:
    explicit InvalidLcoreException(const std::string& msg)
        : LcoreSchedulerException(msg) {}
};


/// @brief 任务已存在异常
class TaskExistsException : public LcoreSchedulerException {
public:
    explicit TaskExistsException(const std::string& msg)
        : LcoreSchedulerException(msg) {}
};


/// @brief 任务不存在异常
class TaskNotFoundException : public LcoreSchedulerException {
public:
    explicit TaskNotFoundException(const std::string& msg)
        : LcoreSchedulerException(msg) {}
};


// ============================================================================
// 类型定义
// ============================================================================

/// @brief lcore 任务函数类型
/// @param arg 任务参数
/// @return 任务返回码，0 表示成功
using lcore_task_func = std::function<int(void* arg)>;


/// @brief lcore 任务信息
struct LcoreTask {
    /// @brief 任务名称
    std::string name;

    /// @brief 分配的 lcore ID
    common::lcore_id lcore_id;

    /// @brief 任务函数
    lcore_task_func func;

    /// @brief 任务参数
    void* arg;

    /// @brief 是否已启动
    bool launched;

    /// @brief 返回码
    int return_code;

    /// @brief 默认构造函数
    LcoreTask()
        : name(""),
          lcore_id(common::INVALID_LCORE_ID),
          func(nullptr),
          arg(nullptr),
          launched(false),
          return_code(0) {}
};


/// @brief lcore 状态信息
struct LcoreStatus {
    /// @brief lcore ID
    common::lcore_id lcore_id;

    /// @brief lcore 是否启用
    bool enabled;

    /// @brief 是否为主 lcore
    bool is_main;

    /// @brief lcore 是否已分配任务
    bool allocated;

    /// @brief 分配的任务名称
    std::string task_name;

    /// @brief 套接字 ID
    common::socket_id socket_id;

    /// @brief 默认构造函数
    LcoreStatus()
        : lcore_id(common::INVALID_LCORE_ID),
          enabled(false),
          is_main(false),
          allocated(false),
          task_name(""),
          socket_id(0) {}
};


/// @brief lcore 调度器配置
struct LcoreSchedulerConfig {
    /// @brief 是否保留主 lcore 不分配任务
    bool reserve_main_lcore;

    /// @brief 是否启用亲和性设置
    bool enable_affinity;

    /// @brief 默认构造函数
    LcoreSchedulerConfig()
        : reserve_main_lcore(true),
          enable_affinity(true) {}
};


/// @brief 调度器统计信息
struct LcoreSchedulerStats {
    /// @brief 总 lcore 数量
    uint16_t total_lcores;

    /// @brief 启用的 lcore 数量
    uint16_t enabled_lcores;

    /// @brief 已分配的 lcore 数量
    uint16_t allocated_lcores;

    /// @brief 可用的 lcore 数量
    uint16_t available_lcores;

    /// @brief 总任务数量
    uint16_t total_tasks;

    /// @brief 运行中的任务数量
    uint16_t running_tasks;

    /// @brief 默认构造函数
    LcoreSchedulerStats()
        : total_lcores(0),
          enabled_lcores(0),
          allocated_lcores(0),
          available_lcores(0),
          total_tasks(0),
          running_tasks(0) {}
};


// ============================================================================
// LcoreScheduler 类
// ============================================================================

/// @brief lcore 调度器类
///
/// 功能：
/// - 管理可用 lcore 资源
/// - 分配 lcore 给任务
/// - 启动和等待 lcore 任务
/// - 主从 lcore 模式支持
/// - lcore 亲和性配置
///
/// 使用示例：
/// @code
/// // 创建调度器
/// l2fwd::core::LcoreScheduler scheduler;
///
/// // 获取可用 lcore 列表
/// std::vector<unsigned int> lcores = scheduler.get_available_lcores();
///
/// // 分配 lcore
/// unsigned int lcore = scheduler.allocate_lcore("worker_task");
///
/// // 启动任务
/// auto task_func = [](void* arg) -> int {
///     // 任务逻辑
///     return 0;
/// };
/// scheduler.launch_task(lcore, "worker_task", task_func, nullptr);
///
/// // 等待任务完成
/// int ret = scheduler.wait_lcore(lcore);
///
/// // 释放 lcore
/// scheduler.release_lcore(lcore);
/// @endcode
class LcoreScheduler {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 构造函数
    LcoreScheduler();

    /// @brief 使用配置构造
    /// @param config 调度器配置
    explicit LcoreScheduler(const LcoreSchedulerConfig& config);

    /// @brief 禁止拷贝
    LcoreScheduler(const LcoreScheduler&) = delete;

    /// @brief 禁止拷贝赋值
    LcoreScheduler& operator=(const LcoreScheduler&) = delete;

    /// @brief 禁止移动
    LcoreScheduler(LcoreScheduler&&) = delete;

    /// @brief 禁止移动赋值
    LcoreScheduler& operator=(LcoreScheduler&&) = delete;

    /// @brief 析构函数
    ~LcoreScheduler();


    // ========================================================================
    // lcore 查询
    // ========================================================================

    /// @brief 获取当前 lcore ID
    /// @return 当前执行的 lcore ID
    common::lcore_id get_current_lcore_id() const;

    /// @brief 获取主 lcore ID
    /// @return 主 lcore ID
    common::lcore_id get_main_lcore_id() const;

    /// @brief 获取启用的 lcore 数量
    /// @return 启用的 lcore 数量
    uint16_t get_lcore_count() const;

    /// @brief 检查当前 lcore 是否为主 lcore
    /// @return true 是主 lcore，false 不是
    bool is_main_lcore() const;

    /// @brief 检查指定 lcore 是否为主 lcore
    /// @param lcore_id 要检查的 lcore ID
    /// @return true 是主 lcore，false 不是
    bool is_main_lcore(common::lcore_id lcore_id) const;

    /// @brief 检查 lcore 是否启用
    /// @param lcore_id 要检查的 lcore ID
    /// @return true 已启用，false 未启用
    bool is_lcore_enabled(common::lcore_id lcore_id) const;

    /// @brief 检查 lcore 是否有效
    /// @param lcore_id 要检查的 lcore ID
    /// @return true 有效，false 无效
    bool is_valid_lcore(common::lcore_id lcore_id) const;


    // ========================================================================
    // lcore 列表管理
    // ========================================================================

    /// @brief 获取所有启用的 lcore ID 列表
    /// @return 启用的 lcore ID 列表
    std::vector<common::lcore_id> get_enabled_lcores() const;

    /// @brief 获取可用的 lcore ID 列表
    /// @return 可用的 lcore ID 列表
    std::vector<common::lcore_id> get_available_lcores() const;

    /// @brief 获取已分配的 lcore ID 列表
    /// @return 已分配的 lcore ID 列表
    std::vector<common::lcore_id> get_allocated_lcores() const;

    /// @brief 获取工作 lcore ID 列表（排除主 lcore）
    /// @return 工作 lcore ID 列表
    std::vector<common::lcore_id> get_worker_lcores() const;


    // ========================================================================
    // lcore 分配管理
    // ========================================================================

    /// @brief 分配一个可用的 lcore
    /// @param task_name 任务名称
    /// @return 分配的 lcore ID
    /// @throws NoAvailableLcoreException 无可用 lcore
    common::lcore_id allocate_lcore(const std::string& task_name);

    /// @brief 分配指定的 lcore
    /// @param lcore_id 要分配的 lcore ID
    /// @param task_name 任务名称
    /// @throws InvalidLcoreException lcore 无效或未启用
    /// @throws LcoreAllocationException lcore 已分配
    void allocate_specific_lcore(common::lcore_id lcore_id,
                                  const std::string& task_name);

    /// @brief 释放已分配的 lcore
    /// @param lcore_id 要释放的 lcore ID
    /// @throws InvalidLcoreException lcore 无效
    void release_lcore(common::lcore_id lcore_id);

    /// @brief 释放所有已分配的 lcore
    void release_all();

    /// @brief 检查 lcore 是否已分配
    /// @param lcore_id 要检查的 lcore ID
    /// @return true 已分配，false 未分配
    bool is_lcore_allocated(common::lcore_id lcore_id) const;


    // ========================================================================
    // 任务启动和等待
    // ========================================================================

    /// @brief 在指定 lcore 上启动任务
    /// @param lcore_id 目标 lcore ID
    /// @param task_name 任务名称
    /// @param func 任务函数
    /// @param arg 任务参数
    /// @throws InvalidLcoreException lcore 无效
    /// @throws LcoreLaunchException 启动失败
    void launch_task(common::lcore_id lcore_id,
                     const std::string& task_name,
                     lcore_task_func func,
                     void* arg);

    /// @brief 等待指定 lcore 上的任务完成
    /// @param lcore_id 要等待的 lcore ID
    /// @return 任务返回码
    /// @throws InvalidLcoreException lcore 无效
    int wait_lcore(common::lcore_id lcore_id);

    /// @brief 等待所有已启动的任务完成
    /// @return 成功等待的 lcore 数量
    uint16_t wait_all();


    // ========================================================================
    // 状态查询
    /// @brief 获取 lcore 状态信息
    /// @param lcore_id 要查询的 lcore ID
    /// @return lcore 状态信息
    /// @throws InvalidLcoreException lcore 无效
    LcoreStatus get_lcore_status(common::lcore_id lcore_id) const;

    /// @brief 获取统计信息
    /// @return 统计信息
    LcoreSchedulerStats get_stats() const;


    // ========================================================================
    // 亲和性配置
    // ========================================================================

    /// @brief 获取 lcore 对应的 socket ID
    /// @param lcore_id 要查询的 lcore ID
    /// @return socket ID
    /// @throws InvalidLcoreException lcore 无效
    common::socket_id get_socket_id(common::lcore_id lcore_id) const;


    // ========================================================================
    // 配置管理
    // ========================================================================

    /// @brief 设置是否保留主 lcore
    /// @param reserve true 保留主 lcore，false 不保留
    void set_reserve_main_lcore(bool reserve);

    /// @brief 获取是否保留主 lcore
    /// @return true 保留，false 不保留
    bool get_reserve_main_lcore() const;

    /// @brief 设置是否启用亲和性
    /// @param enable true 启用，false 禁用
    void set_enable_affinity(bool enable);

    /// @brief 获取是否启用亲和性
    /// @return true 启用，false 禁用
    bool get_enable_affinity() const;


    // ========================================================================
    // 静态工具方法
    // ========================================================================

    /// @brief 检查 lcore ID 是否在有效范围内
    /// @param lcore_id 要检查的 lcore ID
    /// @return true 有效，false 无效
    static bool is_lcore_id_in_range(common::lcore_id lcore_id);


private:
    // ========================================================================
    // 内部辅助方法
    // ========================================================================

    /// @brief 初始化 lcore 状态表
    void initialize_lcore_state();

    /// @brief 刷新 lcore 状态
    void refresh_lcore_state();

    /// @brief 分配 lcore 内部实现
    /// @param task_name 任务名称
    /// @param specific_lcore_id 指定的 lcore ID，INVALID_LCORE_ID 表示自动分配
    /// @return 分配的 lcore ID
    common::lcore_id allocate_lcore_internal(const std::string& task_name,
                                              common::lcore_id specific_lcore_id);

    /// @brief DPDK lcore 任务函数包装器
    /// @param arg 任务参数（指向 LcoreTask 的指针）
    /// @return 任务返回码
    static int lcore_task_wrapper(void* arg);


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief lcore 分配状态（lcore ID -> 任务名称）
    std::map<common::lcore_id, std::string> lcore_allocation_;

    /// @brief 任务映射（任务名称 -> lcore ID）
    std::map<std::string, common::lcore_id> task_to_lcore_;

    /// @brief 任务信息映射（lcore ID -> 任务信息）
    std::map<common::lcore_id, LcoreTask> lcore_tasks_;

    /// @brief 主 lcore ID
    common::lcore_id main_lcore_id_;

    /// @brief 配置
    LcoreSchedulerConfig config_;
};


} // namespace core
} // namespace l2fwd


#endif // L2FWD_CORE_LCORE_SCHEDULER_HPP
