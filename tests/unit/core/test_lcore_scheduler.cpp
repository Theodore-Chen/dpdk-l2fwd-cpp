#include <core/lcore_scheduler.hpp>
#include <gtest/gtest.h>
#include <thread>
#include <atomic>
#include <chrono>


namespace l2fwd {
namespace core {
namespace test {


// ============================================================================
// LcoreScheduler 基础测试
// ============================================================================

/// @brief 测试构造函数
TEST(LcoreSchedulerTest, Constructor) {
    LcoreScheduler scheduler;
    // 默认构造应该成功
    SUCCEED();
}


/// @brief 测试获取主 lcore
TEST(LcoreSchedulerTest, GetMainLcore) {
    LcoreScheduler scheduler;

    common::lcore_id main_id = scheduler.get_main_lcore();
    EXPECT_LT(main_id, RTE_MAX_LCORE);
}


/// @brief 测试获取 worker lcore
TEST(LcoreSchedulerTest, GetWorkerLcores) {
    LcoreScheduler scheduler;

    std::vector<common::lcore_id> workers = scheduler.get_worker_lcores();

    // Worker lcore 应该不包含主 lcore
    common::lcore_id main_id = scheduler.get_main_lcore();
    for (std::vector<common::lcore_id>::const_iterator it = workers.begin();
         it != workers.end(); ++it) {
        EXPECT_NE(*it, main_id);
    }
}


/// @brief 测试简单的任务启动和等待
TEST(LcoreSchedulerTest, LaunchAndWait) {
    LcoreScheduler scheduler;

    std::vector<common::lcore_id> workers = scheduler.get_worker_lcores();

    if (workers.empty()) {
        GTEST_SKIP() << "没有可用的 worker lcore";
    }

    // 使用原子计数器
    std::atomic<int> counter{0};

    auto task_func = [](void* arg) -> int {
        std::atomic<int>* counter_ptr = static_cast<std::atomic<int>*>(arg);
        counter_ptr->fetch_add(1);
        return 0;
    };

    scheduler.launch_on_workers(task_func, &counter);
    uint32_t completed = scheduler.wait_all_workers();

    EXPECT_EQ(completed, workers.size());
    EXPECT_EQ(counter.load(), static_cast<int>(workers.size()));
}


/// @brief 测试空 worker 列表时的行为
TEST(LcoreSchedulerTest, NoWorkers) {
    LcoreScheduler scheduler;

    std::vector<common::lcore_id> workers = scheduler.get_worker_lcores();

    if (!workers.empty()) {
        GTEST_SKIP() << "存在可用的 worker lcore";
    }

    std::atomic<int> counter{0};

    auto task_func = [](void* arg) -> int {
        std::atomic<int>* counter_ptr = static_cast<std::atomic<int>*>(arg);
        counter_ptr->fetch_add(1);
        return 0;
    };

    // 即使没有 worker，也不应该抛出异常
    EXPECT_NO_THROW({
        scheduler.launch_on_workers(task_func, &counter);
        scheduler.wait_all_workers();
    });

    EXPECT_EQ(counter.load(), 0);
}


/// @brief 测试任务返回值
TEST(LcoreSchedulerTest, TaskReturnValue) {
    LcoreScheduler scheduler;

    std::vector<common::lcore_id> workers = scheduler.get_worker_lcores();

    if (workers.empty()) {
        GTEST_SKIP() << "没有可用的 worker lcore";
    }

    std::atomic<int> success_count{0};

    auto task_func = [](void* arg) -> int {
        std::atomic<int>* counter_ptr = static_cast<std::atomic<int>*>(arg);
        counter_ptr->fetch_add(1);
        return 42;  // 返回一个测试值
    };

    scheduler.launch_on_workers(task_func, &success_count);
    scheduler.wait_all_workers();

    EXPECT_EQ(success_count.load(), static_cast<int>(workers.size()));
}


/// @brief 测试多次启动任务
TEST(LcoreSchedulerTest, MultipleLaunches) {
    LcoreScheduler scheduler;

    std::vector<common::lcore_id> workers = scheduler.get_worker_lcores();

    if (workers.empty()) {
        GTEST_SKIP() << "没有可用的 worker lcore";
    }

    // 第一次启动
    std::atomic<int> counter1{0};
    auto task_func = [](void* arg) -> int {
        std::atomic<int>* counter_ptr = static_cast<std::atomic<int>*>(arg);
        counter_ptr->fetch_add(1);
        return 0;
    };

    scheduler.launch_on_workers(task_func, &counter1);
    scheduler.wait_all_workers();

    int first_count = counter1.load();
    EXPECT_EQ(first_count, static_cast<int>(workers.size()));

    // 第二次启动
    std::atomic<int> counter2{0};
    scheduler.launch_on_workers(task_func, &counter2);
    scheduler.wait_all_workers();

    EXPECT_EQ(counter2.load(), static_cast<int>(workers.size()));
}


} // namespace test
} // namespace core
} // namespace l2fwd
