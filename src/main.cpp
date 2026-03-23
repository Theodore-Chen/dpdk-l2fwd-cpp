// DPDK l2fwd C++ 重构项目 - 主入口
//
// 整合所有模块，实现完整的 l2fwd 应用功能

#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <thread>
#include <vector>
#include <exception>

#include "cli/arg_parser.hpp"
#include "common/logger.hpp"
#include "config/runtime_config.hpp"
#include "core/lcore_scheduler.hpp"
#include "core/mempool_manager.hpp"
#include "core/port_manager.hpp"
#include "dpdk/eal_init.hpp"
#include "forwarding/l2_forwarder.hpp"
#include "signal/signal_handler.hpp"
#include "stats/stats_printer.hpp"


// ============================================================================
// 返回码定义
// ============================================================================

namespace {
    /// @brief 成功退出
    constexpr int EXIT_CODE_SUCCESS = 0;

    /// @brief 参数解析错误
    constexpr int EXIT_CODE_ARG_PARSE_ERROR = 1;

    /// @brief EAL 初始化失败
    constexpr int EXIT_CODE_EAL_INIT_ERROR = 2;

    /// @brief 内存池初始化失败
    constexpr int EXIT_CODE_MEMPOOL_ERROR = 3;

    /// @brief 端口初始化失败
    constexpr int EXIT_CODE_PORT_ERROR = 4;

    /// @brief 其他错误
    constexpr int EXIT_CODE_OTHER_ERROR = 5;
} // namespace


// ============================================================================
// Lcore 任务上下文
// ============================================================================

/// @brief 转发任务的上下文数据
struct ForwardTaskContext {
    /// @brief L2 转发器指针
    l2fwd::forwarding::L2Forwarder* forwarder;

    /// @brief 是否启用 MAC 地址更新
    bool mac_updating;

    /// @brief MAC 老化周期（秒）
    uint32_t mac_aging_time;

    /// @brief 默认构造函数
    ForwardTaskContext()
        : forwarder(nullptr),
          mac_updating(true),
          mac_aging_time(300) {}
};


// ============================================================================
// 转发任务函数
// ============================================================================

/// @brief lcore 转发任务函数
/// @param arg 任务参数（ForwardTaskContext 指针）
/// @return 任务返回码，0 表示成功
int forward_task_func(void* arg) {
    if (arg == nullptr) {
        L2FWD_LOG_ERROR("%s", "Forward task: null context");
        return -1;
    }

    ForwardTaskContext* ctx = static_cast<ForwardTaskContext*>(arg);
    l2fwd::forwarding::L2Forwarder* forwarder = ctx->forwarder;

    if (forwarder == nullptr) {
        L2FWD_LOG_ERROR("%s", "Forward task: null forwarder");
        return -1;
    }

    L2FWD_LOG_INFO("Forward task started on lcore %u",
                   rte_lcore_id());

    // 获取转发端口列表
    std::vector<l2fwd::common::port_id> port_ids;
    l2fwd::common::port_id ports[l2fwd::common::MAX_PORTS];
    uint16_t port_count = forwarder->get_port_list(ports, l2fwd::common::MAX_PORTS);

    for (uint16_t i = 0; i < port_count; ++i) {
        port_ids.push_back(ports[i]);
    }

    // 上次 MAC 老化时间
    uint64_t last_aging_time = rte_rdtsc();

    // MAC 老化周期（转换为 TSC 周期）
    uint64_t aging_cycles = ctx->mac_aging_time * rte_get_timer_hz();

    // 转发主循环
    while (!l2fwd::signal::SignalHandler::instance().is_shutdown_requested()) {
        l2fwd::forwarding::ForwardResult result;

        // 转发每个端口的数据包
        for (l2fwd::common::port_id port_id : port_ids) {
            forwarder->forward_packets(port_id, result);
        }

        // 检查是否需要进行 MAC 老化
        uint64_t current_time = rte_rdtsc();
        if (ctx->mac_updating && (current_time - last_aging_time) >= aging_cycles) {
            uint32_t aged_count = forwarder->age_mac_entries();
            if (aged_count > 0) {
                L2FWD_LOG_DEBUG("Aged %u MAC entries", aged_count);
            }
            last_aging_time = current_time;
        }
    }

    L2FWD_LOG_INFO("Forward task exiting on lcore %u", rte_lcore_id());

    return 0;
}


// ============================================================================
// 端口掩码解析
// ============================================================================

/// @brief 从端口掩码字符串解析启用的端口列表
/// @param portmask 端口掩码字符串（如 "0x3"）
/// @param port_ids 输出端口 ID 数组
/// @param max_ports 数组最大容量
/// @return 实际端口数量
uint16_t parse_port_mask(const std::string& portmask,
                         l2fwd::common::port_id* port_ids,
                         uint16_t max_ports) {
    // 将十六进制字符串转换为整数
    uint32_t mask = 0;
    try {
        size_t pos = 0;
        if (portmask.size() >= 2 && portmask[0] == '0' &&
            (portmask[1] == 'x' || portmask[1] == 'X')) {
            mask = static_cast<uint32_t>(std::stoul(portmask, &pos, 16));
        } else {
            mask = static_cast<uint32_t>(std::stoul(portmask, &pos, 10));
        }
    } catch (const std::exception& e) {
        L2FWD_LOG_ERROR("Invalid port mask: %s", portmask.c_str());
        return 0;
    }

    // 提取设置的位对应的端口 ID
    uint16_t count = 0;
    for (uint16_t port_id = 0; port_id < l2fwd::common::MAX_PORTS; ++port_id) {
        if (mask & (1U << port_id)) {
            if (count < max_ports) {
                port_ids[count] = port_id;
                ++count;
            }
        }
    }

    return count;
}


// ============================================================================
// 主函数
// ============================================================================

int main(int argc, char* argv[]) {
    // 设置日志级别为 INFO
    l2fwd::common::set_log_level(l2fwd::common::LogLevel::INFO);

    L2FWD_LOG_INFO("%s", "DPDK l2fwd C++ 重构项目启动");

    try {
        // =====================================================================
        // 1. 解析命令行参数
        // =====================================================================

        l2fwd::cli::ArgParser arg_parser;
        l2fwd::cli::AppConfig app_config;

        try {
            app_config = arg_parser.parse(argc, argv);
        } catch (const l2fwd::cli::ArgParseException& e) {
            L2FWD_LOG_ERROR("参数解析失败: %s", e.what());
            std::cerr << "错误: " << e.what() << std::endl;
            std::cerr << std::endl;
            arg_parser.print_help();
            return EXIT_CODE_ARG_PARSE_ERROR;
        }

        // 处理帮助和版本信息
        if (app_config.show_help) {
            arg_parser.print_help();
            return EXIT_CODE_SUCCESS;
        }

        if (app_config.show_version) {
            arg_parser.print_version();
            return EXIT_CODE_SUCCESS;
        }

        L2FWD_LOG_INFO("配置: portmask=%s, queues=%u, stats_period=%u",
                       app_config.portmask.c_str(),
                       app_config.n_queues,
                       app_config.stats_period);


        // =====================================================================
        // 2. 初始化 EAL
        // =====================================================================

        l2fwd::dpdk::EalInitializer eal(app_config.eal_args);

        if (!eal.is_initialized()) {
            L2FWD_LOG_ERROR("%s", "EAL 初始化失败");
            return EXIT_CODE_EAL_INIT_ERROR;
        }

        L2FWD_LOG_INFO("EAL 初始化成功: %d lcores available",
                       rte_lcore_count());


        // =====================================================================
        // 3. 初始化信号处理
        // =====================================================================

        l2fwd::signal::SignalHandler& signal_handler =
            l2fwd::signal::SignalHandler::instance();

        try {
            signal_handler.init();
        } catch (const l2fwd::signal::RegistrationException& e) {
            L2FWD_LOG_ERROR("信号处理器初始化失败: %s", e.what());
            return EXIT_CODE_OTHER_ERROR;
        }

        L2FWD_LOG_INFO("%s", "信号处理器初始化成功");


        // =====================================================================
        // 4. 创建运行时配置
        // =====================================================================

        l2fwd::config::RuntimeConfig runtime_config;

        try {
            // 解析端口掩码
            uint32_t port_mask = static_cast<uint32_t>(
                std::stoul(app_config.portmask, nullptr, 16));
            runtime_config.set_port_mask(port_mask);
            runtime_config.set_queue_count(app_config.n_queues);
            runtime_config.set_stats_period(app_config.stats_period);
            runtime_config.set_mac_updating(!app_config.no_mac_updating);
            runtime_config.validate_or_throw();
        } catch (const l2fwd::config::ValidationException& e) {
            L2FWD_LOG_ERROR("运行时配置验证失败: %s", e.what());
            return EXIT_CODE_OTHER_ERROR;
        }

        L2FWD_LOG_INFO("运行时配置: port_mask=0x%x, queues=%u, stats_period=%u, mac_updating=%d",
                       runtime_config.get_port_mask(),
                       runtime_config.get_queue_count(),
                       runtime_config.get_stats_period(),
                       runtime_config.get_mac_updating());


        // =====================================================================
        // 5. 初始化内存池管理器
        // =====================================================================

        l2fwd::core::MempoolManager mempool_manager;

        // 创建内存池配置
        l2fwd::core::MempoolManagerConfig pool_config;
        pool_config.nb_mbufs = l2fwd::common::MBUF_POOL_SIZE;
        pool_config.mbuf_data_size = l2fwd::common::DEFAULT_MBUF_SIZE;
        pool_config.cache_size = l2fwd::common::MBUF_CACHE_SIZE;
        pool_config.socket_id = l2fwd::common::SOCKET_ID_ANY;

        try {
            // 创建共享内存池
            std::string pool_name = mempool_manager.create_mempool("mempool", pool_config);
            L2FWD_LOG_INFO("内存池创建成功: %s", pool_name.c_str());
        } catch (const l2fwd::core::MempoolManagerException& e) {
            L2FWD_LOG_ERROR("内存池创建失败: %s", e.what());
            return EXIT_CODE_MEMPOOL_ERROR;
        }


        // =====================================================================
        // 6. 解析端口列表
        // =====================================================================

        l2fwd::common::port_id port_ids[l2fwd::common::MAX_PORTS];
        uint16_t port_count = parse_port_mask(app_config.portmask, port_ids,
                                              l2fwd::common::MAX_PORTS);

        if (port_count == 0) {
            L2FWD_LOG_ERROR("没有可用的端口（portmask=%s）", app_config.portmask.c_str());
            return EXIT_CODE_PORT_ERROR;
        }

        L2FWD_LOG_INFO("使用 %u 个端口", port_count);


        // =====================================================================
        // 7. 初始化端口管理器
        // =====================================================================

        l2fwd::core::PortManager port_manager;

        // 创建端口配置
        l2fwd::core::PortManagerConfig port_config;
        port_config.nb_rx_queues = runtime_config.get_queue_count();
        port_config.nb_tx_queues = runtime_config.get_queue_count();
        port_config.rx_desc_count = l2fwd::common::RX_DESC_PER_QUEUE;
        port_config.tx_desc_count = l2fwd::common::TX_DESC_PER_QUEUE;
        port_config.promiscuous_enabled = true;

        // 获取共享内存池
        l2fwd::dpdk::Mempool* mempool = mempool_manager.get_mempool("mempool");
        if (mempool == nullptr) {
            L2FWD_LOG_ERROR("%s", "获取内存池失败");
            return EXIT_CODE_MEMPOOL_ERROR;
        }

        // 绑定端口到内存池
        for (uint16_t i = 0; i < port_count; ++i) {
            try {
                mempool_manager.bind_port(port_ids[i], "mempool");
            } catch (const l2fwd::core::PortAlreadyBoundException& e) {
                L2FWD_LOG_ERROR("端口 %u 绑定内存池失败: %s", port_ids[i], e.what());
                return EXIT_CODE_PORT_ERROR;
            }
        }

        // 初始化所有端口
        try {
            port_manager.init_ports(port_ids, port_count, mempool, port_config);
            L2FWD_LOG_INFO("端口初始化成功: %u 个端口", port_count);
        } catch (const l2fwd::core::PortInitException& e) {
            L2FWD_LOG_ERROR("端口初始化失败: %s", e.what());
            return EXIT_CODE_PORT_ERROR;
        }

        // 启动所有端口
        try {
            port_manager.start_all_ports();
            L2FWD_LOG_INFO("%s", "所有端口已启动");
        } catch (const l2fwd::core::PortManagerException& e) {
            L2FWD_LOG_ERROR("端口启动失败: %s", e.what());
            return EXIT_CODE_PORT_ERROR;
        }

        // 启用 promiscuous 模式
        for (uint16_t i = 0; i < port_count; ++i) {
            try {
                port_manager.promiscuous_enable(port_ids[i]);
            } catch (const l2fwd::core::PortNotFoundException& e) {
                L2FWD_LOG_WARN("端口 %u 启用 promiscuous 模式失败: %s",
                               port_ids[i], e.what());
            }
        }


        // =====================================================================
        // 8. 创建 L2 转发器
        // =====================================================================

        l2fwd::forwarding::L2ForwarderConfig forwarder_config;
        forwarder_config.rx_burst_size = 32;
        forwarder_config.mac_aging_time = l2fwd::common::MAC_AGING_TIME;
        forwarder_config.mac_learning_enabled = true;
        forwarder_config.mac_aging_enabled = runtime_config.get_mac_updating();

        l2fwd::forwarding::L2Forwarder forwarder(port_manager, forwarder_config);

        // 添加端口到转发器
        for (uint16_t i = 0; i < port_count; ++i) {
            try {
                forwarder.add_port(port_ids[i]);
                L2FWD_LOG_INFO("端口 %u 已添加到转发器", port_ids[i]);
            } catch (const l2fwd::forwarding::L2ForwarderException& e) {
                L2FWD_LOG_ERROR("添加端口 %u 到转发器失败: %s", port_ids[i], e.what());
                return EXIT_CODE_PORT_ERROR;
            }
        }


        // =====================================================================
        // 9. 初始化 lcore 调度器
        // =====================================================================

        l2fwd::core::LcoreSchedulerConfig scheduler_config;
        scheduler_config.reserve_main_lcore = true;
        scheduler_config.enable_affinity = true;

        l2fwd::core::LcoreScheduler scheduler(scheduler_config);

        // 获取可用的工作 lcore
        std::vector<l2fwd::common::lcore_id> worker_lcores =
            scheduler.get_worker_lcores();

        if (worker_lcores.empty()) {
            L2FWD_LOG_ERROR("%s", "没有可用的 worker lcore");
            return EXIT_CODE_OTHER_ERROR;
        }

        L2FWD_LOG_INFO("可用 worker lcore 数量: %zu", worker_lcores.size());


        // =====================================================================
        // 10. 创建统计打印器
        // =====================================================================

        l2fwd::stats::StatsPrinter stats_printer(
            true, runtime_config.get_stats_period());

        // 存储上一次的统计信息（用于计算差值）
        std::vector<uint64_t> prev_rx_pkts(port_count, 0);
        std::vector<uint64_t> prev_tx_pkts(port_count, 0);
        std::vector<uint64_t> prev_tx_drop(port_count, 0);


        // =====================================================================
        // 11. 启动转发任务
        // =====================================================================

        // 创建转发任务上下文
        ForwardTaskContext forward_ctx;
        forward_ctx.forwarder = &forwarder;
        forward_ctx.mac_updating = runtime_config.get_mac_updating();
        forward_ctx.mac_aging_time = l2fwd::common::MAC_AGING_TIME;

        // 在第一个 worker lcore 上启动转发任务
        l2fwd::common::lcore_id forward_lcore = worker_lcores[0];
        scheduler.allocate_specific_lcore(forward_lcore, "forward_task");

        try {
            scheduler.launch_task(forward_lcore, "forward_task",
                                 forward_task_func, &forward_ctx);
            L2FWD_LOG_INFO("转发任务已启动在 lcore %u", forward_lcore);
        } catch (const l2fwd::core::LcoreLaunchException& e) {
            L2FWD_LOG_ERROR("转发任务启动失败: %s", e.what());
            return EXIT_CODE_OTHER_ERROR;
        }


        // =====================================================================
        // 12. 主循环：等待关闭信号
        // =====================================================================

        L2FWD_LOG_INFO("%s", "主循环启动，等待关闭信号...");

        while (!signal_handler.is_shutdown_requested()) {
            // 打印统计信息
            if (stats_printer.should_print()) {
                // 打印表头
                std::cout << "\n==================== Port Statistics ====================\n";
                printf("%-8s %-20s %-20s %-20s\n",
                       "Port", "RX Packets", "TX Packets", "TX Dropped");
                std::cout << "----------------------------------------------------------\n";

                for (uint16_t i = 0; i < port_count; ++i) {
                    const l2fwd::forwarding::PortStats& stats =
                        forwarder.get_port_stats(port_ids[i]);

                    // 获取当前统计值
                    uint64_t rx_pkts = stats.get_rx_packets();
                    uint64_t tx_pkts = stats.get_tx_packets();
                    uint64_t tx_drop = stats.get_tx_dropped();

                    // 打印统计信息
                    printf("%-8u %-20lu %-20lu %-20lu\n",
                           port_ids[i], rx_pkts, tx_pkts, tx_drop);

                    // 更新上一次统计
                    prev_rx_pkts[i] = rx_pkts;
                    prev_tx_pkts[i] = tx_pkts;
                    prev_tx_drop[i] = tx_drop;
                }

                std::cout << "==========================================================\n" << std::endl;
            }

            // 休眠 1 秒
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }


        // =====================================================================
        // 13. 优雅关闭
        // =====================================================================

        L2FWD_LOG_INFO("%s", "收到关闭信号，开始优雅关闭...");

        // 等待转发任务完成
        int ret = scheduler.wait_lcore(forward_lcore);
        if (ret != 0) {
            L2FWD_LOG_WARN("转发任务退出码: %d", ret);
        }

        // 停止所有端口
        try {
            port_manager.stop_all_ports();
            L2FWD_LOG_INFO("%s", "所有端口已停止");
        } catch (const l2fwd::core::PortManagerException& e) {
            L2FWD_LOG_ERROR("停止端口失败: %s", e.what());
        }

        // 清理资源（RAII 自动处理）
        L2FWD_LOG_INFO("%s", "资源清理完成");

        L2FWD_LOG_INFO("%s", "DPDK l2fwd 正常退出");

        return EXIT_CODE_SUCCESS;

    } catch (const std::exception& e) {
        L2FWD_LOG_ERROR("未捕获的异常: %s", e.what());
        return EXIT_CODE_OTHER_ERROR;
    } catch (...) {
        L2FWD_LOG_ERROR("%s", "未捕获的未知异常");
        return EXIT_CODE_OTHER_ERROR;
    }
}
