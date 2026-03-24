#include <core/lcore_scheduler.hpp>
#include <algorithm>


namespace l2fwd {
namespace core {


void LcoreScheduler::launch_on_workers(int (*func)(void*), void* arg) {
    int ret = rte_eal_mp_remote_launch(func, arg, SKIP_MAIN);
    if (ret != 0) {
        throw std::runtime_error("Failed to launch workers: rte_eal_mp_remote_launch returned " +
                                 std::to_string(ret));
    }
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
