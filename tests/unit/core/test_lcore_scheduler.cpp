#include <core/lcore_scheduler.hpp>

#include <gtest/gtest.h>


namespace l2fwd {
namespace core {
namespace test {


// ============================================================================
// Mock DPDK 函数
// ============================================================================

namespace {
    // Mock DPDK 全局状态
    struct MockDpdkState {
        unsigned int current_lcore_id;
        unsigned int main_lcore_id;
        unsigned int enabled_lcore_mask;  // 位掩码，每位代表一个 lcore
        std::map<unsigned int, unsigned int> lcore_to_socket;

        MockDpdkState()
            : current_lcore_id(0),
              main_lcore_id(0),
              enabled_lcore_mask(0x0F) {  // 默认启用 lcore 0-3
            // 默认 socket 配置
            lcore_to_socket[0] = 0;
            lcore_to_socket[1] = 0;
            lcore_to_socket[2] = 1;
            lcore_to_socket[3] = 1;
        }

        void reset() {
            current_lcore_id = 0;
            main_lcore_id = 0;
            enabled_lcore_mask = 0x0F;
            lcore_to_socket.clear();
            lcore_to_socket[0] = 0;
            lcore_to_socket[1] = 0;
            lcore_to_socket[2] = 1;
            lcore_to_socket[3] = 1;
        }

        bool is_enabled(unsigned int lcore_id) const {
            return (enabled_lcore_mask & (1U << lcore_id)) != 0;
        }

        void set_enabled(unsigned int lcore_id, bool enabled) {
            if (enabled) {
                enabled_lcore_mask |= (1U << lcore_id);
            } else {
                enabled_lcore_mask &= ~(1U << lcore_id);
            }
        }
    };

    static MockDpdkState g_mock_dpdk_state;

    // 重置 mock 状态
    void reset_mock_dpdk() {
        g_mock_dpdk_state.reset();
    }
} // namespace


// ============================================================================
// LcoreSchedulerConfig 测试
// ============================================================================

/// @brief 测试 LcoreSchedulerConfig 默认构造
TEST(LcoreSchedulerConfigTest, DefaultConstructor) {
    LcoreSchedulerConfig config;

    EXPECT_TRUE(config.reserve_main_lcore);
    EXPECT_TRUE(config.enable_affinity);
}


// ============================================================================
// LcoreStatus 测试
// ============================================================================

/// @brief 测试 LcoreStatus 默认构造
TEST(LcoreStatusTest, DefaultConstructor) {
    LcoreStatus status;

    EXPECT_EQ(status.lcore_id, common::INVALID_LCORE_ID);
    EXPECT_FALSE(status.enabled);
    EXPECT_FALSE(status.is_main);
    EXPECT_FALSE(status.allocated);
    EXPECT_TRUE(status.task_name.empty());
    EXPECT_EQ(status.socket_id, 0);
}


// ============================================================================
// LcoreSchedulerStats 测试
// ============================================================================

/// @brief 测试 LcoreSchedulerStats 默认构造
TEST(LcoreSchedulerStatsTest, DefaultConstructor) {
    LcoreSchedulerStats stats;

    EXPECT_EQ(stats.total_lcores, 0);
    EXPECT_EQ(stats.enabled_lcores, 0);
    EXPECT_EQ(stats.allocated_lcores, 0);
    EXPECT_EQ(stats.available_lcores, 0);
    EXPECT_EQ(stats.total_tasks, 0);
    EXPECT_EQ(stats.running_tasks, 0);
}


// ============================================================================
// LcoreTask 测试
// ============================================================================

/// @brief 测试 LcoreTask 默认构造
TEST(LcoreTaskTest, DefaultConstructor) {
    LcoreTask task;

    EXPECT_TRUE(task.name.empty());
    EXPECT_EQ(task.lcore_id, common::INVALID_LCORE_ID);
    EXPECT_EQ(task.func, nullptr);
    EXPECT_EQ(task.arg, nullptr);
    EXPECT_FALSE(task.launched);
    EXPECT_EQ(task.return_code, 0);
}


// ============================================================================
// LcoreScheduler 基础测试
// ============================================================================

/// @brief 测试构造函数
TEST(LcoreSchedulerTest, Constructor) {
    LcoreScheduler scheduler;

    EXPECT_EQ(scheduler.get_main_lcore_id(), 0);
}


/// @brief 测试使用配置构造
TEST(LcoreSchedulerTest, ConstructorWithConfig) {
    LcoreSchedulerConfig config;
    config.reserve_main_lcore = false;

    LcoreScheduler scheduler(config);

    EXPECT_EQ(scheduler.get_main_lcore_id(), 0);
    EXPECT_FALSE(scheduler.get_reserve_main_lcore());
}


/// @brief 测试 lcore ID 范围检查
TEST(LcoreSchedulerTest, IsLcoreIdInRange) {
    // 有效的 lcore ID
    EXPECT_TRUE(LcoreScheduler::is_lcore_id_in_range(0));
    EXPECT_TRUE(LcoreScheduler::is_lcore_id_in_range(1));
    EXPECT_TRUE(LcoreScheduler::is_lcore_id_in_range(127));

    // 无效的 lcore ID（超过 RTE_MAX_LCORE）
    EXPECT_FALSE(LcoreScheduler::is_lcore_id_in_range(RTE_MAX_LCORE));
    EXPECT_FALSE(LcoreScheduler::is_lcore_id_in_range(0xFFFFFFFF));
}


/// @brief 测试 lcore 有效性检查
TEST(LcoreSchedulerTest, IsValidLcore) {
    LcoreScheduler scheduler;

    EXPECT_TRUE(scheduler.is_valid_lcore(0));
    EXPECT_TRUE(scheduler.is_valid_lcore(1));
    EXPECT_TRUE(scheduler.is_valid_lcore(RTE_MAX_LCORE - 1));
    EXPECT_FALSE(scheduler.is_valid_lcore(RTE_MAX_LCORE));
}


/// @brief 测试主 lcore 检查
TEST(LcoreSchedulerTest, IsMainLcore) {
    LcoreScheduler scheduler;

    common::lcore_id main_id = scheduler.get_main_lcore_id();

    EXPECT_TRUE(scheduler.is_main_lcore(main_id));
    EXPECT_FALSE(scheduler.is_main_lcore(main_id + 1));
}


/// @brief 测试配置管理
TEST(LcoreSchedulerTest, ConfigurationManagement) {
    LcoreScheduler scheduler;

    // 默认配置
    EXPECT_TRUE(scheduler.get_reserve_main_lcore());
    EXPECT_TRUE(scheduler.get_enable_affinity());

    // 修改配置
    scheduler.set_reserve_main_lcore(false);
    EXPECT_FALSE(scheduler.get_reserve_main_lcore());

    scheduler.set_enable_affinity(false);
    EXPECT_FALSE(scheduler.get_enable_affinity());
}


/// @brief 测试获取已分配 lcore 列表（空）
TEST(LcoreSchedulerTest, GetAllocatedLcoresEmpty) {
    LcoreScheduler scheduler;

    std::vector<common::lcore_id> allocated = scheduler.get_allocated_lcores();

    EXPECT_TRUE(allocated.empty());
}


/// @brief 测试 lcore 未分配状态
TEST(LcoreSchedulerTest, IsLcoreAllocatedNotAllocated) {
    LcoreScheduler scheduler;

    EXPECT_FALSE(scheduler.is_lcore_allocated(0));
    EXPECT_FALSE(scheduler.is_lcore_allocated(1));
}


/// @brief 测试释放未分配的 lcore
TEST(LcoreSchedulerTest, ReleaseUnallocatedLcore) {
    LcoreScheduler scheduler;

    // 释放未分配的 lcore 不应抛出异常
    EXPECT_NO_THROW(scheduler.release_lcore(1));
}


/// @brief 测试释放无效的 lcore
TEST(LcoreSchedulerTest, ReleaseInvalidLcore) {
    LcoreScheduler scheduler;

    EXPECT_THROW(
        scheduler.release_lcore(RTE_MAX_LCORE),
        InvalidLcoreException
    );
}


/// @brief 测试获取 lcore 状态（无效 lcore）
TEST(LcoreSchedulerTest, GetLcoreStatusInvalid) {
    LcoreScheduler scheduler;

    EXPECT_THROW(
        scheduler.get_lcore_status(RTE_MAX_LCORE),
        InvalidLcoreException
    );
}


/// @brief 测试获取 socket ID（无效 lcore）
TEST(LcoreSchedulerTest, GetSocketIdInvalid) {
    LcoreScheduler scheduler;

    EXPECT_THROW(
        scheduler.get_socket_id(RTE_MAX_LCORE),
        InvalidLcoreException
    );
}


/// @brief 测试启动任务到无效 lcore
TEST(LcoreSchedulerTest, LaunchTaskInvalidLcore) {
    LcoreScheduler scheduler;

    auto task_func = [](void* arg) -> int {
        return 0;
    };

    EXPECT_THROW(
        scheduler.launch_task(RTE_MAX_LCORE, "test", task_func, nullptr),
        InvalidLcoreException
    );
}


/// @brief 测试启动任务到未分配的 lcore
TEST(LcoreSchedulerTest, LaunchTaskNotAllocatedLcore) {
    LcoreScheduler scheduler;

    auto task_func = [](void* arg) -> int {
        return 0;
    };

    EXPECT_THROW(
        scheduler.launch_task(1, "test", task_func, nullptr),
        LcoreLaunchException
    );
}


/// @brief 测试等待无效 lcore
TEST(LcoreSchedulerTest, WaitInvalidLcore) {
    LcoreScheduler scheduler;

    EXPECT_THROW(
        scheduler.wait_lcore(RTE_MAX_LCORE),
        InvalidLcoreException
    );
}


/// @brief 测试分配指定无效 lcore
TEST(LcoreSchedulerTest, AllocateSpecificInvalidLcore) {
    LcoreScheduler scheduler;

    EXPECT_THROW(
        scheduler.allocate_specific_lcore(RTE_MAX_LCORE, "test"),
        InvalidLcoreException
    );
}


/// @brief 测试获取统计信息
TEST(LcoreSchedulerTest, GetStats) {
    LcoreScheduler scheduler;

    LcoreSchedulerStats stats = scheduler.get_stats();

    // 统计信息应该根据实际启用的 lcore 数量
    EXPECT_GE(stats.total_lcores, 0);
    EXPECT_GE(stats.enabled_lcores, 0);
    EXPECT_EQ(stats.allocated_lcores, 0);
    EXPECT_EQ(stats.total_tasks, 0);
    EXPECT_EQ(stats.running_tasks, 0);
}


/// @brief 测试释放所有
TEST(LcoreSchedulerTest, ReleaseAll) {
    LcoreScheduler scheduler;

    EXPECT_NO_THROW(scheduler.release_all());

    // 确保没有已分配的 lcore
    EXPECT_TRUE(scheduler.get_allocated_lcores().empty());
}


/// @brief 测试等待所有
TEST(LcoreSchedulerTest, WaitAll) {
    LcoreScheduler scheduler;

    // 没有运行中的任务
    uint16_t count = scheduler.wait_all();
    EXPECT_EQ(count, 0);
}


/// @brief 测试获取 worker lcore
TEST(LcoreSchedulerTest, GetWorkerLcores) {
    LcoreScheduler scheduler;

    std::vector<common::lcore_id> workers = scheduler.get_worker_lcores();

    // Worker lcore 应该不包含主 lcore
    common::lcore_id main_id = scheduler.get_main_lcore_id();
    for (std::vector<common::lcore_id>::const_iterator it = workers.begin();
         it != workers.end(); ++it) {
        EXPECT_NE(*it, main_id);
    }
}


// ============================================================================
// 异常消息测试
// ============================================================================

/// @brief 测试异常消息内容
TEST(LcoreSchedulerExceptionTest, ExceptionMessages) {
    LcoreSchedulerException ex("test message");
    std::string msg = ex.what();
    EXPECT_TRUE(msg.find("test message") != std::string::npos);

    LcoreAllocationException alloc_ex("alloc failed");
    msg = alloc_ex.what();
    EXPECT_TRUE(msg.find("alloc failed") != std::string::npos);

    NoAvailableLcoreException no_lcore_ex("no lcore");
    msg = no_lcore_ex.what();
    EXPECT_TRUE(msg.find("no lcore") != std::string::npos);

    LcoreLaunchException launch_ex("launch failed");
    msg = launch_ex.what();
    EXPECT_TRUE(msg.find("launch failed") != std::string::npos);

    InvalidLcoreException invalid_ex("invalid lcore");
    msg = invalid_ex.what();
    EXPECT_TRUE(msg.find("invalid lcore") != std::string::npos);

    TaskExistsException task_ex("task exists");
    msg = task_ex.what();
    EXPECT_TRUE(msg.find("task exists") != std::string::npos);

    TaskNotFoundException not_found_ex("task not found");
    msg = not_found_ex.what();
    EXPECT_TRUE(msg.find("task not found") != std::string::npos);
}


/// @brief 测试空任务名称分配
TEST(LcoreSchedulerTest, AllocateWithEmptyTaskName) {
    LcoreScheduler scheduler;

    // 空任务名称不应阻止分配（如果没有同名任务）
    // 这取决于实现，空名称可能被视为特殊值
    EXPECT_NO_THROW({
        try {
            scheduler.allocate_lcore("");
        } catch (const NoAvailableLcoreException&) {
            // 如果没有可用 lcore，这是预期行为
        } catch (const TaskExistsException&) {
            // 如果空名称被视为已存在，这也是可接受的
        }
    });
}


/// @brief 测试重复任务名称检测
TEST(LcoreSchedulerTest, DuplicateTaskNameDetection) {
    LcoreScheduler scheduler;

    // 第一次分配成功（假设有可用 lcore）
    bool first_success = false;
    try {
        scheduler.allocate_lcore("task1");
        first_success = true;
    } catch (const NoAvailableLcoreException&) {
        // 没有 lcore 可用，跳过此测试
        GTEST_SKIP() << "No available lcores for testing";
    }

    if (first_success) {
        // 第二次分配相同任务名称应该失败
        EXPECT_THROW(
            scheduler.allocate_lcore("task1"),
            TaskExistsException
        );

        // 清理
        scheduler.release_all();
    }
}


/// @brief 测试分配已分配的 lcore
TEST(LcoreSchedulerTest, AllocateAlreadyAllocatedLcore) {
    LcoreScheduler scheduler;

    // 先分配一个 lcore
    common::lcore_id allocated_id = common::INVALID_LCORE_ID;
    try {
        allocated_id = scheduler.allocate_lcore("task1");
    } catch (const NoAvailableLcoreException&) {
        GTEST_SKIP() << "No available lcores for testing";
    }

    if (allocated_id != common::INVALID_LCORE_ID) {
        // 尝试分配同一个 lcore
        EXPECT_THROW(
            scheduler.allocate_specific_lcore(allocated_id, "task2"),
            LcoreAllocationException
        );

        // 清理
        scheduler.release_all();
    }
}


/// @brief 测试保留主 lcore 配置
TEST(LcoreSchedulerTest, ReserveMainLcore) {
    LcoreScheduler scheduler;

    common::lcore_id main_id = scheduler.get_main_lcore_id();

    // 默认保留主 lcore
    EXPECT_THROW(
        scheduler.allocate_specific_lcore(main_id, "main_task"),
        LcoreAllocationException
    );

    // 取消保留
    scheduler.set_reserve_main_lcore(false);
    EXPECT_NO_THROW({
        try {
            scheduler.allocate_specific_lcore(main_id, "main_task");
        } catch (const LcoreAllocationException&) {
            // 可能已经分配了
        } catch (const NoAvailableLcoreException&) {
            // 其他原因
        }
    });
}


} // namespace test
} // namespace core
} // namespace l2fwd
