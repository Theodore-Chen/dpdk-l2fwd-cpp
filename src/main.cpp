/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

// DPDK l2fwd C++ 重构项目 - 主入口

#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>
#include <vector>
#include <memory>
#include <sstream>

#include "cli/arg_parser.hpp"
#include "common/logger.hpp"
#include "common/result.hpp"
#include "core/lcore_scheduler.hpp"
#include "core/lcore_queue_conf.hpp"
#include "core/mempool_manager.hpp"
#include "core/port_manager.hpp"
#include "core/tx_buffer.hpp"
#include "dpdk/eal_init.hpp"
#include "forwarding/l2fwd_main_loop.hpp"
#include "signal/signal_handler.hpp"


// ============================================================================
// 返回码定义
// ============================================================================

namespace {
    constexpr int EXIT_CODE_SUCCESS = 0;
    constexpr int EXIT_CODE_ARG_PARSE_ERROR = 1;
    constexpr int EXIT_CODE_EAL_INIT_ERROR = 2;
    constexpr int EXIT_CODE_MEMPOOL_ERROR = 3;
    constexpr int EXIT_CODE_PORT_ERROR = 4;
    constexpr int EXIT_CODE_OTHER_ERROR = 5;
    constexpr uint64_t STATS_INTERVAL_MS = 1000;
    constexpr uint32_t TX_DRAIN_INTERVAL_US = 100;

    // 配置验证常量
    constexpr uint32_t MIN_STATS_PERIOD_MS = 100;        // 100ms
    constexpr uint32_t MAX_STATS_PERIOD_MS = 3600000;    // 1 小时
    constexpr uint16_t MAX_QUEUES_PER_LCORE = 16;
}


// ============================================================================
// 运行时配置验证错误
// ============================================================================

/// @brief 配置验证错误类型
enum class ConfigErrorCode {
    port_mask_zero,              ///< 端口掩码为 0
    queues_zero,                 ///< 队列数量为 0
    queues_too_many,             ///< 队列数量超过最大值
    stats_period_too_small,      ///< 统计周期过小
    stats_period_too_large       ///< 统计周期过大
};

/// @brief 配置验证错误
struct ConfigError {
    ConfigErrorCode code;
    std::string message;

    /// @brief 构造函数
    ConfigError(ConfigErrorCode c, std::string msg)
        : code(c), message(std::move(msg)) {}
};


// ============================================================================
// 配置验证函数
// ============================================================================

/// @brief 验证应用配置
/// @param port_mask 端口掩码
/// @param queues_per_lcore 每个 lcore 的队列数量
/// @param stats_period_ms 统计周期（毫秒）
/// @return 验证成功返回 ok()，失败返回 ConfigError
l2fwd::common::result<void, ConfigError> validate_config(
    uint32_t port_mask, uint16_t queues_per_lcore, uint32_t stats_period_ms) {

    // 验证端口掩码
    if (port_mask == 0) {
        return l2fwd::common::err<void>(
            ConfigError(ConfigErrorCode::port_mask_zero, "端口掩码不能为 0"));
    }

    // 验证队列数量
    if (queues_per_lcore == 0) {
        return l2fwd::common::err<void>(
            ConfigError(ConfigErrorCode::queues_zero, "队列数量不能为 0"));
    }
    if (queues_per_lcore > MAX_QUEUES_PER_LCORE) {
        return l2fwd::common::err<void>(
            ConfigError(ConfigErrorCode::queues_too_many,
                       "队列数量超过最大值: " + std::to_string(MAX_QUEUES_PER_LCORE)));
    }

    // 验证统计周期
    if (stats_period_ms < MIN_STATS_PERIOD_MS) {
        return l2fwd::common::err<void>(
            ConfigError(ConfigErrorCode::stats_period_too_small,
                       "统计周期过小: 最小值 " + std::to_string(MIN_STATS_PERIOD_MS) + " ms"));
    }
    if (stats_period_ms > MAX_STATS_PERIOD_MS) {
        return l2fwd::common::err<void>(
            ConfigError(ConfigErrorCode::stats_period_too_large,
                       "统计周期过大: 最大值 " + std::to_string(MAX_STATS_PERIOD_MS) + " ms"));
    }

    return l2fwd::common::ok<ConfigError>();
}


// ============================================================================
// 配置摘要生成函数
// ============================================================================

std::string get_config_summary(uint32_t port_mask, uint16_t queues_per_lcore,
                                uint32_t stats_period_ms, bool mac_updating) {
    std::ostringstream oss;

    // 统计启用端口数量
    uint32_t port_count = 0;
    uint32_t mask = port_mask;
    while (mask) {
        port_count += mask & 1;
        mask >>= 1;
    }

    oss << "端口数量: " << port_count << ", ";
    oss << "队列数/lcore: " << queues_per_lcore << ", ";
    oss << "统计周期: " << (stats_period_ms / 1000) << "s, ";
    oss << "MAC 更新: " << (mac_updating ? "启用" : "禁用");

    return oss.str();
}


// ============================================================================
// 端口掩码解析工具
// ============================================================================


// ============================================================================
// 端口掩码解析工具
// ============================================================================

std::vector<l2fwd::common::port_id> extract_enabled_ports(uint32_t port_mask) {
    std::vector<l2fwd::common::port_id> ports;
    for (l2fwd::common::port_id port_id = 0; port_id < l2fwd::common::MAX_PORTS; ++port_id) {
        if (port_mask & (1U << port_id)) {
            ports.push_back(port_id);
        }
    }
    return ports;
}


// ============================================================================
// 转发任务上下文
// ============================================================================

struct ForwardTaskContext {
    l2fwd::forwarding::L2fwdMainLoop* main_loop;
    ForwardTaskContext() : main_loop(nullptr) {}
};


// ============================================================================
// LcoreScheduler 错误类型
// ============================================================================

/// @brief lcore 调度错误
struct LcoreScheduleError {
    std::string message;
    explicit LcoreScheduleError(std::string msg) : message(std::move(msg)) {}
};


// ============================================================================
// 转发任务启动包装函数
// ============================================================================

/// @brief 安全启动转发任务（不抛出异常）
/// @param scheduler 调度器引用
/// @param func 任务函数
/// @param arg 任务参数
/// @return 成功返回 ok()，失败返回 LcoreScheduleError
l2fwd::common::result<void, LcoreScheduleError> safe_launch_on_workers(
    l2fwd::core::LcoreScheduler& scheduler, int (*func)(void*), void* arg) {
    try {
        scheduler.launch_on_workers(func, arg);
        return l2fwd::common::ok<LcoreScheduleError>();
    } catch (const std::exception& e) {
        return l2fwd::common::err<void>(LcoreScheduleError(e.what()));
    }
}


// ============================================================================
// 转发任务函数
// ============================================================================

int forward_task_func(void* arg) {
    if (arg == nullptr) {
        L2FWD_LOG_ERROR("%s", "Forward task: null context");
        return -1;
    }

    ForwardTaskContext* ctx = static_cast<ForwardTaskContext*>(arg);
    if (ctx->main_loop == nullptr) {
        L2FWD_LOG_ERROR("%s", "Forward task: null main_loop");
        return -1;
    }

    L2FWD_LOG_INFO("Forward task started on lcore %u", rte_lcore_id());
    ctx->main_loop->run();
    L2FWD_LOG_INFO("Forward task exiting on lcore %u", rte_lcore_id());

    return 0;
}


// ============================================================================
// 主函数
// ============================================================================

int main(int argc, char* argv[]) {
    L2FWD_LOG_INFO("%s", "DPDK l2fwd C++ 重构项目启动");

    // 1. 解析命令行参数
    l2fwd::cli::ArgParser arg_parser;
    auto parse_result = arg_parser.parse(argc, argv);
    if (parse_result.is_err()) {
        const l2fwd::cli::ArgParseError& error = parse_result.unwrap_err();
        L2FWD_LOG_ERROR("参数解析失败: %s", error.message.c_str());
        std::cerr << "错误: " << error.message << std::endl;
        arg_parser.print_help();
        return EXIT_CODE_ARG_PARSE_ERROR;
    }
    l2fwd::cli::AppConfig app_config = std::move(parse_result).unwrap();

    if (app_config.show_help || app_config.show_version) {
        if (app_config.show_help) arg_parser.print_help();
        else arg_parser.print_version();
        return EXIT_CODE_SUCCESS;
    }

    L2FWD_LOG_INFO("配置: portmask=%s, queues=%u, stats_period=%u",
                   app_config.portmask.c_str(),
                   app_config.n_queues,
                   app_config.stats_period);

    // 2. 初始化 EAL
    auto eal_result = l2fwd::dpdk::EalInitializer::create(app_config.eal_args);
    if (eal_result.is_err()) {
        const l2fwd::dpdk::EalError error = eal_result.unwrap_err();
        L2FWD_LOG_ERROR("EAL 初始化失败: %s", l2fwd::dpdk::get_error_message(error));
        return EXIT_CODE_EAL_INIT_ERROR;
    }
    l2fwd::dpdk::EalInitializer eal = std::move(eal_result).unwrap();
    L2FWD_LOG_INFO("EAL 初始化成功: %d lcores available", rte_lcore_count());

    // 3. 初始化信号处理
    l2fwd::signal::SignalHandler& signal_handler =
        l2fwd::signal::SignalHandler::instance();
    auto signal_result = signal_handler.init();
    if (signal_result.is_err()) {
        const l2fwd::signal::SignalError error = signal_result.unwrap_err();
        L2FWD_LOG_ERROR("信号处理器初始化失败: %s",
                       l2fwd::signal::SignalHandler::get_error_message(error).c_str());
        return EXIT_CODE_OTHER_ERROR;
    }

    // 4. 创建应用配置
    uint32_t port_mask = static_cast<uint32_t>(
        std::stoul(app_config.portmask, nullptr, 16));
    uint16_t queues_per_lcore = app_config.n_queues;
    uint32_t stats_period_ms = app_config.stats_period * 1000;
    bool mac_updating = !app_config.no_mac_updating;

    // 5. 验证配置
    auto validate_result = validate_config(port_mask, queues_per_lcore, stats_period_ms);
    if (validate_result.is_err()) {
        const ConfigError& error = validate_result.unwrap_err();
        L2FWD_LOG_ERROR("应用配置验证失败: %s", error.message.c_str());
        return EXIT_CODE_OTHER_ERROR;
    }
    L2FWD_LOG_INFO("应用配置: %s",
                   get_config_summary(port_mask, queues_per_lcore,
                                     stats_period_ms, mac_updating).c_str());

    // 6. 初始化内存池
    l2fwd::core::MempoolManager mempool_manager;

    l2fwd::core::MempoolManagerConfig pool_config;
    pool_config.nb_mbufs = l2fwd::common::MBUF_POOL_SIZE;
    pool_config.mbuf_data_size = l2fwd::common::DEFAULT_MBUF_SIZE;
    pool_config.cache_size = l2fwd::common::MBUF_CACHE_SIZE;
    pool_config.socket_id = l2fwd::common::SOCKET_ID_ANY;

    auto create_result = mempool_manager.create_mempool("mempool", pool_config);
    if (create_result.is_err()) {
        l2fwd::core::MempoolError error = create_result.unwrap_err();
        L2FWD_LOG_ERROR("内存池创建失败: %s",
                       l2fwd::core::get_error_message(error));
        return EXIT_CODE_MEMPOOL_ERROR;
    }
    L2FWD_LOG_INFO("%s", "内存池创建成功");

    // 7. 解析端口列表
    std::vector<l2fwd::common::port_id> port_ids =
        extract_enabled_ports(port_mask);

    if (port_ids.empty()) {
        L2FWD_LOG_ERROR("没有可用的端口（port_mask=0x%x)", port_mask);
        return EXIT_CODE_PORT_ERROR;
    }
    uint16_t port_count = static_cast<uint16_t>(port_ids.size());
    L2FWD_LOG_INFO("使用 %u 个端口", port_count);

    // 8. 初始化端口
    l2fwd::core::PortManager port_manager;

    l2fwd::core::PortManagerConfig port_config;
    port_config.nb_rx_queues = queues_per_lcore;
    port_config.nb_tx_queues = queues_per_lcore;
    port_config.rx_desc_count = l2fwd::common::RX_DESC_PER_QUEUE;
    port_config.tx_desc_count = l2fwd::common::TX_DESC_PER_QUEUE;
    port_config.promiscuous_enabled = true;

    l2fwd::core::Mempool* mempool = mempool_manager.get_mempool("mempool");
    if (mempool == nullptr) {
        L2FWD_LOG_ERROR("%s", "获取内存池失败");
        return EXIT_CODE_MEMPOOL_ERROR;
    }

    for (l2fwd::common::port_id port_id : port_ids) {
        auto bind_result = mempool_manager.bind_port(port_id, "mempool");
        if (bind_result.is_err()) {
            l2fwd::core::MempoolError error = bind_result.unwrap_err();
            L2FWD_LOG_ERROR("端口 %u 绑定内存池失败: %s", port_id,
                           l2fwd::core::get_error_message(error));
            return EXIT_CODE_PORT_ERROR;
        }
    }

    auto init_result = port_manager.init_ports(port_ids.data(), port_count, mempool, port_config);
    if (init_result.is_err()) {
        l2fwd::core::PortError error = init_result.unwrap_err();
        L2FWD_LOG_ERROR("端口初始化失败: %s", l2fwd::core::get_error_message(error));
        return EXIT_CODE_PORT_ERROR;
    }
    port_manager.start_all_ports();
    L2FWD_LOG_INFO("端口初始化成功: %u 个端口", port_count);

    // 9. 分配端口到 lcore
    alignas(l2fwd::core::LcoreQueueManager) unsigned char queue_manager_storage[
        sizeof(l2fwd::core::LcoreQueueManager)];
    l2fwd::core::LcoreQueueManager& queue_manager =
        *reinterpret_cast<l2fwd::core::LcoreQueueManager*>(queue_manager_storage);
    auto queue_mgr_result = l2fwd::core::LcoreQueueManager::create(queue_manager);
    if (queue_mgr_result.is_err()) {
        L2FWD_LOG_ERROR("%s", "LcoreQueueManager 创建失败");
        return EXIT_CODE_OTHER_ERROR;
    }

    auto set_queues_result = queue_manager.set_queues_per_lcore(queues_per_lcore);
    if (set_queues_result.is_err()) {
        L2FWD_LOG_ERROR("%s", "设置每 lcore 队列数失败");
        return EXIT_CODE_OTHER_ERROR;
    }
    queue_manager.assign_ports(port_ids);

    std::vector<l2fwd::common::lcore_id> configured_lcores =
        queue_manager.get_configured_lcores();

    if (configured_lcores.empty()) {
        L2FWD_LOG_ERROR("%s", "没有可用的 worker lcore");
        return EXIT_CODE_OTHER_ERROR;
    }
    L2FWD_LOG_INFO("配置了 %zu 个 lcore", configured_lcores.size());

    // 10. 创建 TX 缓冲区和主循环
    const l2fwd::core::LcoreQueueConf* lcore_conf_ptr =
        queue_manager.get_lcore_conf(configured_lcores[0]);
    if (lcore_conf_ptr == nullptr) {
        L2FWD_LOG_ERROR("%s", "获取 lcore 配置失败");
        return EXIT_CODE_OTHER_ERROR;
    }
    const l2fwd::core::LcoreQueueConf& lcore_conf = *lcore_conf_ptr;

    l2fwd::forwarding::SimplePortPairMapper simple_mapper(port_ids);
    l2fwd::forwarding::L2fwdMainLoop main_loop(simple_mapper, lcore_conf);
    main_loop.set_tx_drain_interval_us(TX_DRAIN_INTERVAL_US);
    main_loop.set_mac_updating_enabled(mac_updating);

    // 创建并设置 TX 缓冲区
    struct TxBufferStorage {
        alignas(l2fwd::core::TxBuffer) unsigned char data[sizeof(l2fwd::core::TxBuffer)];
    };
    std::vector<std::unique_ptr<TxBufferStorage>> tx_buffer_storage;

    for (l2fwd::common::port_id port_id : port_ids) {
        l2fwd::core::TxBufferConfig tx_config;
        tx_config.buffer_size = 512;

        auto storage = std::make_unique<TxBufferStorage>();
        l2fwd::core::TxBuffer* tx_buffer =
            reinterpret_cast<l2fwd::core::TxBuffer*>(storage->data);

        auto create_result = l2fwd::core::TxBuffer::create(
            port_id, 0, tx_config, *tx_buffer);
        if (create_result.is_err()) {
            L2FWD_LOG_ERROR("创建 TX 缓冲区失败 (端口 %u)", port_id);
            return EXIT_CODE_OTHER_ERROR;
        }
        main_loop.set_tx_buffer(port_id, tx_buffer);
        tx_buffer_storage.emplace_back(std::move(storage));
    }

    L2FWD_LOG_INFO("%s", "主循环配置完成");

    // 11. 启动转发任务
    l2fwd::core::LcoreScheduler scheduler;
    ForwardTaskContext forward_ctx;
    forward_ctx.main_loop = &main_loop;

    auto launch_result = safe_launch_on_workers(scheduler, forward_task_func, &forward_ctx);
    if (launch_result.is_err()) {
        const LcoreScheduleError& error = launch_result.unwrap_err();
        L2FWD_LOG_ERROR("转发任务启动失败: %s", error.message.c_str());
        return EXIT_CODE_OTHER_ERROR;
    }
    L2FWD_LOG_INFO("转发任务已启动");

    // 12. 主循环：等待关闭信号
    L2FWD_LOG_INFO("%s", "主循环启动，等待关闭信号...");
    while (!signal_handler.is_shutdown_requested()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(STATS_INTERVAL_MS));
    }

    // 13. 优雅关闭
    L2FWD_LOG_INFO("%s", "收到关闭信号，开始优雅关闭...");
    l2fwd::forwarding::L2fwdMainLoop::set_force_quit(true);
    scheduler.wait_all_workers();

    port_manager.stop_all_ports();

    L2FWD_LOG_INFO("%s", "DPDK l2fwd 正常退出");
    return EXIT_CODE_SUCCESS;
}
