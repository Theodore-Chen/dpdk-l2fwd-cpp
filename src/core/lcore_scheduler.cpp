#include <core/lcore_scheduler.hpp>


namespace l2fwd {
namespace core {


// ============================================================================
// 构造函数和析构函数
// ============================================================================

LcoreScheduler::LcoreScheduler()
    : main_lcore_id_(common::INVALID_LCORE_ID),
      config_() {
    main_lcore_id_ = static_cast<common::lcore_id>(rte_get_main_lcore());
    initialize_lcore_state();
}


LcoreScheduler::LcoreScheduler(const LcoreSchedulerConfig& config)
    : main_lcore_id_(common::INVALID_LCORE_ID),
      config_(config) {
    main_lcore_id_ = static_cast<common::lcore_id>(rte_get_main_lcore());
    initialize_lcore_state();
}


LcoreScheduler::~LcoreScheduler() {
    // 等待所有运行中的任务
    try {
        wait_all();
    } catch (...) {
        // 析构函数不抛出异常
    }

    // 释放所有分配
    release_all();
}


// ============================================================================
// lcore 查询
// ============================================================================

common::lcore_id LcoreScheduler::get_current_lcore_id() const {
    return static_cast<common::lcore_id>(rte_lcore_id());
}


common::lcore_id LcoreScheduler::get_main_lcore_id() const {
    return main_lcore_id_;
}


uint16_t LcoreScheduler::get_lcore_count() const {
    return static_cast<uint16_t>(rte_lcore_count());
}


bool LcoreScheduler::is_main_lcore() const {
    return is_main_lcore(get_current_lcore_id());
}


bool LcoreScheduler::is_main_lcore(common::lcore_id lcore_id) const {
    return lcore_id == main_lcore_id_;
}


bool LcoreScheduler::is_lcore_enabled(common::lcore_id lcore_id) const {
    if (!is_valid_lcore(lcore_id)) {
        return false;
    }
    return rte_lcore_is_enabled(lcore_id) != 0;
}


bool LcoreScheduler::is_valid_lcore(common::lcore_id lcore_id) const {
    return is_lcore_id_in_range(lcore_id);
}


// ============================================================================
// lcore 列表管理
// ============================================================================

std::vector<common::lcore_id> LcoreScheduler::get_enabled_lcores() const {
    std::vector<common::lcore_id> lcores;

    // 遍历所有可能的 lcore
    for (common::lcore_id id = 0; id < RTE_MAX_LCORE; ++id) {
        if (rte_lcore_is_enabled(id)) {
            lcores.push_back(id);
        }
    }

    return lcores;
}


std::vector<common::lcore_id> LcoreScheduler::get_available_lcores() const {
    std::vector<common::lcore_id> enabled = get_enabled_lcores();
    std::vector<common::lcore_id> available;

    // 过滤掉已分配的 lcore
    for (std::vector<common::lcore_id>::const_iterator it = enabled.begin();
         it != enabled.end(); ++it) {
        common::lcore_id lcore_id = *it;
        bool allocated = lcore_allocation_.find(lcore_id) != lcore_allocation_.end();

        // 检查是否保留主 lcore
        bool reserve_main = config_.reserve_main_lcore && is_main_lcore(lcore_id);

        if (!allocated && !reserve_main) {
            available.push_back(lcore_id);
        }
    }

    return available;
}


std::vector<common::lcore_id> LcoreScheduler::get_allocated_lcores() const {
    std::vector<common::lcore_id> allocated;

    for (std::map<common::lcore_id, std::string>::const_iterator it =
             lcore_allocation_.begin();
         it != lcore_allocation_.end(); ++it) {
        allocated.push_back(it->first);
    }

    return allocated;
}


std::vector<common::lcore_id> LcoreScheduler::get_worker_lcores() const {
    std::vector<common::lcore_id> workers;

    // 遍历所有可能的 lcore，排除主 lcore
    for (common::lcore_id id = 0; id < RTE_MAX_LCORE; ++id) {
        if (rte_lcore_is_enabled(id) && id != main_lcore_id_) {
            workers.push_back(id);
        }
    }

    return workers;
}


// ============================================================================
// lcore 分配管理
// ============================================================================

common::lcore_id LcoreScheduler::allocate_lcore(const std::string& task_name) {
    return allocate_lcore_internal(task_name, common::INVALID_LCORE_ID);
}


void LcoreScheduler::allocate_specific_lcore(common::lcore_id lcore_id,
                                              const std::string& task_name) {
    allocate_lcore_internal(task_name, lcore_id);
}


void LcoreScheduler::release_lcore(common::lcore_id lcore_id) {
    if (!is_valid_lcore(lcore_id)) {
        throw InvalidLcoreException("Invalid lcore ID: " +
                                     std::to_string(lcore_id));
    }

    std::map<common::lcore_id, std::string>::iterator alloc_it =
        lcore_allocation_.find(lcore_id);
    if (alloc_it == lcore_allocation_.end()) {
        // lcore 未分配，无需释放
        return;
    }

    const std::string& task_name = alloc_it->second;

    // 从映射中移除
    lcore_allocation_.erase(alloc_it);
    task_to_lcore_.erase(task_name);

    // 移除任务信息
    std::map<common::lcore_id, LcoreTask>::iterator task_it =
        lcore_tasks_.find(lcore_id);
    if (task_it != lcore_tasks_.end()) {
        // 如果任务正在运行，先等待
        if (task_it->second.launched) {
            try {
                wait_lcore(lcore_id);
            } catch (...) {
                // 忽略异常，继续清理
            }
        }
        lcore_tasks_.erase(task_it);
    }
}


void LcoreScheduler::release_all() {
    // 收集所有已分配的 lcore
    std::vector<common::lcore_id> allocated = get_allocated_lcores();

    // 释放每个 lcore
    for (std::vector<common::lcore_id>::const_iterator it = allocated.begin();
         it != allocated.end(); ++it) {
        try {
            release_lcore(*it);
        } catch (...) {
            // 忽略异常，继续释放其他 lcore
        }
    }
}


bool LcoreScheduler::is_lcore_allocated(common::lcore_id lcore_id) const {
    return lcore_allocation_.find(lcore_id) != lcore_allocation_.end();
}


// ============================================================================
// 任务启动和等待
// ============================================================================

void LcoreScheduler::launch_task(common::lcore_id lcore_id,
                                  const std::string& task_name,
                                  lcore_task_func func,
                                  void* arg) {
    if (!is_valid_lcore(lcore_id)) {
        throw InvalidLcoreException("Invalid lcore ID: " +
                                     std::to_string(lcore_id));
    }

    if (!is_lcore_enabled(lcore_id)) {
        throw InvalidLcoreException("Lcore not enabled: " +
                                     std::to_string(lcore_id));
    }

    // 检查 lcore 是否已分配
    std::map<common::lcore_id, std::string>::const_iterator alloc_it =
        lcore_allocation_.find(lcore_id);
    if (alloc_it == lcore_allocation_.end()) {
        throw LcoreLaunchException("Lcore not allocated: " +
                                    std::to_string(lcore_id));
    }

    // 检查是否已有任务在运行
    std::map<common::lcore_id, LcoreTask>::iterator task_it =
        lcore_tasks_.find(lcore_id);
    if (task_it != lcore_tasks_.end() && task_it->second.launched) {
        throw LcoreLaunchException("Task already launched on lcore: " +
                                    std::to_string(lcore_id));
    }

    // 创建或更新任务信息
    if (task_it == lcore_tasks_.end()) {
        LcoreTask task;
        task.name = task_name;
        task.lcore_id = lcore_id;
        task.func = func;
        task.arg = arg;
        task.launched = false;
        task.return_code = 0;
        lcore_tasks_[lcore_id] = task;
        task_it = lcore_tasks_.find(lcore_id);
    } else {
        task_it->second.func = func;
        task_it->second.arg = arg;
    }

    // 使用 DPDK API 启动任务
    // 注意：rte_eal_remote_launch 需要 C 函数指针
    // 我们需要使用静态包装器
    int ret = rte_eal_remote_launch(lcore_task_wrapper, &(task_it->second), lcore_id);
    if (ret != 0) {
        task_it->second.launched = false;
        throw LcoreLaunchException("Failed to launch task on lcore: " +
                                    std::to_string(lcore_id));
    }

    task_it->second.launched = true;
}


int LcoreScheduler::wait_lcore(common::lcore_id lcore_id) {
    if (!is_valid_lcore(lcore_id)) {
        throw InvalidLcoreException("Invalid lcore ID: " +
                                     std::to_string(lcore_id));
    }

    // 使用 DPDK API 等待 lcore
    int ret = rte_eal_wait_lcore(lcore_id);

    // 更新任务状态
    std::map<common::lcore_id, LcoreTask>::iterator task_it =
        lcore_tasks_.find(lcore_id);
    if (task_it != lcore_tasks_.end()) {
        task_it->second.launched = false;
        task_it->second.return_code = ret;
    }

    return ret;
}


uint16_t LcoreScheduler::wait_all() {
    std::vector<common::lcore_id> allocated = get_allocated_lcores();
    uint16_t count = 0;

    for (std::vector<common::lcore_id>::const_iterator it = allocated.begin();
         it != allocated.end(); ++it) {
        common::lcore_id lcore_id = *it;

        std::map<common::lcore_id, LcoreTask>::iterator task_it =
            lcore_tasks_.find(lcore_id);
        if (task_it != lcore_tasks_.end() && task_it->second.launched) {
            try {
                wait_lcore(lcore_id);
                ++count;
            } catch (...) {
                // 忽略异常，继续等待其他 lcore
            }
        }
    }

    return count;
}


// ============================================================================
// 状态查询
// ============================================================================

LcoreStatus LcoreScheduler::get_lcore_status(common::lcore_id lcore_id) const {
    if (!is_valid_lcore(lcore_id)) {
        throw InvalidLcoreException("Invalid lcore ID: " +
                                     std::to_string(lcore_id));
    }

    LcoreStatus status;
    status.lcore_id = lcore_id;
    status.enabled = is_lcore_enabled(lcore_id);
    status.is_main = is_main_lcore(lcore_id);
    status.socket_id = get_socket_id(lcore_id);

    std::map<common::lcore_id, std::string>::const_iterator alloc_it =
        lcore_allocation_.find(lcore_id);
    if (alloc_it != lcore_allocation_.end()) {
        status.allocated = true;
        status.task_name = alloc_it->second;
    } else {
        status.allocated = false;
        status.task_name = "";
    }

    return status;
}


LcoreSchedulerStats LcoreScheduler::get_stats() const {
    LcoreSchedulerStats stats;

    std::vector<common::lcore_id> enabled = get_enabled_lcores();
    std::vector<common::lcore_id> allocated = get_allocated_lcores();

    stats.total_lcores = static_cast<uint16_t>(enabled.size());
    stats.enabled_lcores = stats.total_lcores;
    stats.allocated_lcores = static_cast<uint16_t>(allocated.size());
    stats.available_lcores = stats.enabled_lcores - stats.allocated_lcores;

    stats.total_tasks = static_cast<uint16_t>(lcore_tasks_.size());

    uint16_t running = 0;
    for (std::map<common::lcore_id, LcoreTask>::const_iterator it =
             lcore_tasks_.begin();
         it != lcore_tasks_.end(); ++it) {
        if (it->second.launched) {
            ++running;
        }
    }
    stats.running_tasks = running;

    return stats;
}


// ============================================================================
// 亲和性配置
// ============================================================================

common::socket_id LcoreScheduler::get_socket_id(common::lcore_id lcore_id) const {
    if (!is_valid_lcore(lcore_id)) {
        throw InvalidLcoreException("Invalid lcore ID: " +
                                     std::to_string(lcore_id));
    }

    return rte_lcore_to_socket_id(lcore_id);
}


// ============================================================================
// 配置管理
// ============================================================================

void LcoreScheduler::set_reserve_main_lcore(bool reserve) {
    config_.reserve_main_lcore = reserve;
}


bool LcoreScheduler::get_reserve_main_lcore() const {
    return config_.reserve_main_lcore;
}


void LcoreScheduler::set_enable_affinity(bool enable) {
    config_.enable_affinity = enable;
}


bool LcoreScheduler::get_enable_affinity() const {
    return config_.enable_affinity;
}


// ============================================================================
// 静态工具方法
// ============================================================================

bool LcoreScheduler::is_lcore_id_in_range(common::lcore_id lcore_id) {
    return lcore_id < RTE_MAX_LCORE;
}


// ============================================================================
// 内部辅助方法
// ============================================================================

void LcoreScheduler::initialize_lcore_state() {
    refresh_lcore_state();
}


void LcoreScheduler::refresh_lcore_state() {
    // 刷新 lcore 状态，移除不再启用的 lcore 的分配
    std::vector<common::lcore_id> to_release;

    for (std::map<common::lcore_id, std::string>::const_iterator it =
             lcore_allocation_.begin();
         it != lcore_allocation_.end(); ++it) {
        if (!is_lcore_enabled(it->first)) {
            to_release.push_back(it->first);
        }
    }

    for (std::vector<common::lcore_id>::const_iterator it = to_release.begin();
         it != to_release.end(); ++it) {
        try {
            release_lcore(*it);
        } catch (...) {
            // 忽略异常
        }
    }
}


common::lcore_id LcoreScheduler::allocate_lcore_internal(
    const std::string& task_name,
    common::lcore_id specific_lcore_id) {

    // 检查任务名是否已存在
    if (!task_name.empty()) {
        std::map<std::string, common::lcore_id>::const_iterator task_it =
            task_to_lcore_.find(task_name);
        if (task_it != task_to_lcore_.end()) {
            throw TaskExistsException("Task already exists: " + task_name);
        }
    }

    common::lcore_id lcore_id = common::INVALID_LCORE_ID;

    if (specific_lcore_id != common::INVALID_LCORE_ID) {
        // 分配指定的 lcore
        if (!is_valid_lcore(specific_lcore_id)) {
            throw InvalidLcoreException("Invalid lcore ID: " +
                                         std::to_string(specific_lcore_id));
        }

        if (!is_lcore_enabled(specific_lcore_id)) {
            throw LcoreAllocationException("Lcore not enabled: " +
                                            std::to_string(specific_lcore_id));
        }

        if (is_lcore_allocated(specific_lcore_id)) {
            throw LcoreAllocationException("Lcore already allocated: " +
                                            std::to_string(specific_lcore_id));
        }

        // 检查是否尝试分配主 lcore
        if (config_.reserve_main_lcore && is_main_lcore(specific_lcore_id)) {
            throw LcoreAllocationException("Main lcore is reserved");
        }

        lcore_id = specific_lcore_id;
    } else {
        // 自动分配可用的 lcore
        std::vector<common::lcore_id> available = get_available_lcores();
        if (available.empty()) {
            throw NoAvailableLcoreException("No available lcore");
        }
        lcore_id = available[0];
    }

    // 记录分配
    lcore_allocation_[lcore_id] = task_name;
    if (!task_name.empty()) {
        task_to_lcore_[task_name] = lcore_id;
    }

    return lcore_id;
}


int LcoreScheduler::lcore_task_wrapper(void* arg) {
    if (arg == nullptr) {
        return -1;
    }

    LcoreTask* task = static_cast<LcoreTask*>(arg);

    if (task->func) {
        return task->func(task->arg);
    }

    return -1;
}


} // namespace core
} // namespace l2fwd
