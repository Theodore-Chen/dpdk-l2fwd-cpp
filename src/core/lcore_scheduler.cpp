#include <core/lcore_scheduler.hpp>


namespace l2fwd {
namespace core {


// ============================================================================
// 错误消息实现
// ============================================================================

const char* get_error_message(LcoreScheduleError error) {
    switch (error) {
        case LcoreScheduleError::launch_failed:
            return "Failed to launch workers: rte_eal_mp_remote_launch returned non-zero";
        default:
            return "Unknown lcore schedule error";
    }
}


// ============================================================================
// LcoreScheduler 实现
// ============================================================================

common::result<void, LcoreScheduleError> LcoreScheduler::launch_on_workers(
    int (*func)(void*), void* arg) {
    int ret = rte_eal_mp_remote_launch(func, arg, SKIP_MAIN);
    if (ret != 0) {
        return common::err<void, LcoreScheduleError>(
            LcoreScheduleError::launch_failed);
    }
    return common::ok<LcoreScheduleError>();
}


uint32_t LcoreScheduler::wait_all_workers() {
    rte_eal_mp_wait_lcore();
    return static_cast<uint32_t>(get_worker_lcores().size());
}


common::lcore_id LcoreScheduler::get_main_lcore() const noexcept {
    return static_cast<common::lcore_id>(rte_get_main_lcore());
}


std::vector<common::lcore_id> LcoreScheduler::get_worker_lcores() const {
    std::vector<common::lcore_id> workers;

    for (common::lcore_id id = 0; id < RTE_MAX_LCORE; ++id) {
        if (rte_lcore_is_enabled(id) && id != get_main_lcore()) {
            workers.push_back(id);
        }
    }

    return workers;
}


} // namespace core
} // namespace l2fwd
