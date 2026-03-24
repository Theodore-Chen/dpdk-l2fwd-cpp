#ifndef L2FWD_CORE_LCORE_SCHEDULER_HPP
#define L2FWD_CORE_LCORE_SCHEDULER_HPP


#include <common/result.hpp>
#include <common/types.hpp>
#include <vector>


// DPDK lcore 头文件
extern "C" {
#include <rte_lcore.h>
}


namespace l2fwd {
namespace core {


/// @brief lcore 调度错误类型
enum class LcoreScheduleError {
    /// @brief worker 启动失败
    launch_failed
};


/// @brief 获取 lcore 调度错误消息
/// @param error 错误类型
/// @return 错误消息字符串
const char* get_error_message(LcoreScheduleError error);


/// @brief lcore 调度器类
///
/// 简洁封装 rte_eal_mp_remote_launch 的 lcore 任务调度器。
/// 仅提供启动 worker 任务和等待完成的核心功能。
class LcoreScheduler {
public:
    /// @brief 构造函数
    LcoreScheduler() = default;

    /// @brief 析构函数
    ~LcoreScheduler() = default;

    /// @brief 禁止拷贝和移动
    LcoreScheduler(const LcoreScheduler&) = delete;
    LcoreScheduler& operator=(const LcoreScheduler&) = delete;
    LcoreScheduler(LcoreScheduler&&) = delete;
    LcoreScheduler& operator=(LcoreScheduler&&) = delete;

    /// @brief 在所有 worker lcore 上启动任务
    /// @param func 任务函数指针，签名：int func(void* arg)
    /// @param arg 传递给任务函数的参数
    /// @return 成功返回 ok()，失败返回 LcoreScheduleError
    common::result<void, LcoreScheduleError> launch_on_workers(int (*func)(void*), void* arg);

    /// @brief 等待所有 worker lcore 完成
    /// @return 完成的 lcore 数量
    uint32_t wait_all_workers();

    /// @brief 获取主 lcore ID
    /// @return 主 lcore ID
    common::lcore_id get_main_lcore() const noexcept;

    /// @brief 获取 worker lcore 列表（排除主 lcore）
    /// @return worker lcore ID 列表
    std::vector<common::lcore_id> get_worker_lcores() const;
};


} // namespace core
} // namespace l2fwd


#endif // L2FWD_CORE_LCORE_SCHEDULER_HPP
