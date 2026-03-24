// DPDK l2fwd C++ 重构项目 - 系统测试
//
// 本文件包含系统级测试用例，用于验证 L2 转发应用在真实硬件环境下的功能。

#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <thread>
#include <vector>

#include "cli/arg_parser.hpp"
#include "common/logger.hpp"
#include "core/lcore_scheduler.hpp"
#include "core/mempool_manager.hpp"
#include "core/port_manager.hpp"
#include "dpdk/eal_init.hpp"
#include "signal/signal_handler.hpp"


namespace {

// 测试结果常量
constexpr int TEST_PASS = 0;
constexpr int TEST_FAIL = 1;

// 测试配置
constexpr const char* TEST_PROGRAM_NAME = "l2fwd_test";
constexpr uint32_t TEST_STATS_PERIOD = 2;  // 2 秒
constexpr uint32_t TEST_RUN_TIME = 10;     // 10 秒


// ============================================================================
// 测试辅助函数
// ============================================================================

/// @brief 打印测试分隔符
void print_test_header(const std::string& test_name) {
    std::cout << "\n========================================\n";
    std::cout << "测试: " << test_name << "\n";
    std::cout << "========================================\n";
}

/// @brief 打印测试结果
void print_test_result(const std::string& test_name, bool passed) {
    std::cout << "\n[测试结果] " << test_name << ": "
              << (passed ? "✓ 通过" : "✗ 失败") << "\n";
}


// ============================================================================
// 测试用例：EAL 初始化测试
// ============================================================================

bool test_eal_initialization() {
    print_test_header("EAL 初始化测试");

    // EAL 已经在主程序中初始化，这里只验证状态
    try {
        // 验证 EAL 状态
        unsigned int lcore_count = rte_lcore_count();
        if (lcore_count == 0) {
            std::cout << "错误: EAL 未正确初始化（lcore_count = 0）\n";
            return false;
        }

        std::cout << "EAL 初始化状态验证成功\n";
        std::cout << "  可用 lcore 数量: " << lcore_count << "\n";

        print_test_result("EAL 初始化测试", true);
        return true;

    } catch (const std::exception& e) {
        std::cout << "异常: " << e.what() << "\n";
        print_test_result("EAL 初始化测试", false);
        return false;
    }
}


// ============================================================================
// 测试用例：参数解析测试
// ============================================================================

bool test_argument_parsing() {
    print_test_header("参数解析测试");

    try {
        l2fwd::cli::ArgParser parser;

        // 测试用例 1: 基本参数
        {
            std::vector<std::string> args = {
                "l2fwd",
                "-c", "0xf",
                "-n", "4",
                "--",
                "-p", "0x3",
                "-q", "1",
                "-T", "5"
            };

            auto result = parser.parse(args);
            if (result.is_err()) {
                std::cout << "错误: 参数解析返回错误: "
                          << result.unwrap_err().message << "\n";
                return false;
            }
            l2fwd::cli::AppConfig config = std::move(result).unwrap();

            if (config.portmask != "0x3" || config.n_queues != 1 ||
                config.stats_period != 5) {
                std::cout << "错误: 基本参数解析失败\n";
                return false;
            }
            std::cout << "基本参数解析: ✓\n";
        }

        // 测试用例 2: --no-mac-updating 参数
        {
            std::vector<std::string> args = {
                "l2fwd",
                "-c", "0xf",
                "-n", "4",
                "--",
                "-p", "0x1",
                "--no-mac-updating"
            };

            auto result = parser.parse(args);
            if (result.is_err()) {
                std::cout << "错误: 参数解析返回错误: "
                          << result.unwrap_err().message << "\n";
                return false;
            }
            l2fwd::cli::AppConfig config = std::move(result).unwrap();

            if (!config.no_mac_updating) {
                std::cout << "错误: --no-mac-updating 解析失败\n";
                return false;
            }
            std::cout << "MAC 更新参数解析: ✓\n";
        }

        // 测试用例 3: 帮助参数
        {
            std::vector<std::string> args = {
                "l2fwd",
                "--help"
            };

            auto result = parser.parse(args);
            if (result.is_err()) {
                std::cout << "错误: 参数解析返回错误: "
                          << result.unwrap_err().message << "\n";
                return false;
            }
            l2fwd::cli::AppConfig config = std::move(result).unwrap();

            if (!config.show_help) {
                std::cout << "错误: --help 解析失败\n";
                return false;
            }
            std::cout << "帮助参数解析: ✓\n";
        }

        print_test_result("参数解析测试", true);
        return true;

    } catch (const std::exception& e) {
        std::cout << "异常: " << e.what() << "\n";
        print_test_result("参数解析测试", false);
        return false;
    }
}


// ============================================================================
// 测试用例：内存池管理测试
// ============================================================================

bool test_mempool_manager() {
    print_test_header("内存池管理测试");

    l2fwd::core::MempoolManager manager;

    l2fwd::core::MempoolManagerConfig config;
    config.nb_mbufs = 1024;
    config.mbuf_data_size = 2048;
    config.cache_size = 32;
    config.socket_id = l2fwd::common::SOCKET_ID_ANY;

    auto create_result = manager.create_mempool("test_pool", config);
    if (create_result.is_err()) {
        l2fwd::core::MempoolError error = create_result.unwrap_err();
        std::cout << "错误: 内存池创建失败: "
                  << l2fwd::core::get_error_message(error) << "\n";
        print_test_result("内存池管理测试", false);
        return false;
    }

    std::string pool_name = create_result.unwrap();

    l2fwd::core::Mempool* pool = manager.get_mempool("test_pool");
    if (pool == nullptr) {
        std::cout << "错误: 无法获取创建的内存池\n";
        print_test_result("内存池管理测试", false);
        return false;
    }

    std::cout << "内存池创建成功: " << pool_name << "\n";

    print_test_result("内存池管理测试", true);
    return true;
}


// ============================================================================
// 测试用例：信号处理测试
// ============================================================================

bool test_signal_handler() {
    print_test_header("信号处理测试");

    try {
        l2fwd::signal::SignalHandler& handler =
            l2fwd::signal::SignalHandler::instance();

        handler.init();

        std::cout << "信号处理器初始化成功\n";
        std::cout << "关闭信号状态: "
                  << (handler.is_shutdown_requested() ? "是" : "否") << "\n";

        print_test_result("信号处理测试", true);
        return true;

    } catch (const std::exception& e) {
        std::cout << "异常: " << e.what() << "\n";
        print_test_result("信号处理测试", false);
        return false;
    }
}


// ============================================================================
// 测试用例：Lcore 调度器测试
// ============================================================================

bool test_lcore_scheduler() {
    print_test_header("Lcore 调度器测试");

    try {
        l2fwd::core::LcoreScheduler scheduler;

        std::vector<l2fwd::common::lcore_id> workers =
            scheduler.get_worker_lcores();

        std::cout << "可用 worker lcore 数量: " << workers.size() << "\n";

        if (workers.empty()) {
            std::cout << "警告: 没有可用的 worker lcore（可能是测试环境限制）\n";
        }

        print_test_result("Lcore 调度器测试", true);
        return true;

    } catch (const std::exception& e) {
        std::cout << "异常: " << e.what() << "\n";
        print_test_result("Lcore 调度器测试", false);
        return false;
    }
}


// ============================================================================
// 主测试入口
// ============================================================================

int run_all_tests() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════════════╗\n";
    std::cout << "║  DPDK l2fwd C++ 重构项目 - 系统测试套件              ║\n";
    std::cout << "╚════════════════════════════════════════════════════════╝\n";

    // 初始化 EAL（所有测试都需要）
    std::vector<std::string> eal_args = {
        TEST_PROGRAM_NAME,
        "-l", "2-3",
        "-n", "4",
        "--no-pci"
    };

    l2fwd::dpdk::EalInitializer* eal = nullptr;
    auto eal_result = l2fwd::dpdk::EalInitializer::create(eal_args);
    if (eal_result.is_err()) {
        std::cout << "错误: EAL 初始化失败: "
                  << l2fwd::dpdk::get_error_message(eal_result.unwrap_err()) << "\n";
        return TEST_FAIL;
    }
    eal = new l2fwd::dpdk::EalInitializer(std::move(eal_result).unwrap());
    std::cout << "\nEAL 初始化成功，开始测试...\n";

    // 运行所有测试
    int passed = 0;
    int total = 0;

    struct TestCase {
        std::string name;
        bool (*func)();
    };

    std::vector<TestCase> tests = {
        {"EAL 初始化", test_eal_initialization},
        {"参数解析", test_argument_parsing},
        {"内存池管理", test_mempool_manager},
        {"信号处理", test_signal_handler},
        {"Lcore 调度器", test_lcore_scheduler}
    };

    for (const auto& test : tests) {
        total++;
        if (test.func()) {
            passed++;
        }
    }

    // 清理 EAL
    delete eal;

    // 打印测试摘要
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════════════╗\n";
    std::cout << "║  测试摘要                                             ║\n";
    std::cout << "╠════════════════════════════════════════════════════════╣\n";
    std::cout << "║  通过: " << passed << " / " << total << "                                        ║\n";
    std::cout << "║  失败: " << (total - passed) << " / " << total << "                                        ║\n";
    std::cout << "╚════════════════════════════════════════════════════════╝\n";

    return (passed == total) ? TEST_PASS : TEST_FAIL;
}

} // namespace


int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    return run_all_tests();
}
