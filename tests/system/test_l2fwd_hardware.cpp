// DPDK l2fwd C++ 重构项目 - 真实硬件系统测试
//
// 本文件包含需要真实网卡硬件的系统级测试用例。
// 使用 Mellanox ConnectX-4 Lx 网卡（08:00.0, 08:00.1）进行测试。
//
// 运行前需要先绑定网卡:
//   sudo ./scripts/bind_nic.sh bind

#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>  // readlink
#include <vector>

#include "core/lcore_queue_conf.hpp"
#include "core/mempool_manager.hpp"
#include "core/port_manager.hpp"
#include "dpdk/eal_init.hpp"
#include "forwarding/l2fwd_main_loop.hpp"

// DPDK 头文件
extern "C" {
#include <rte_ethdev.h>
#include <rte_lcore.h>
#include <rte_mbuf.h>
}


namespace {

// 测试结果常量
constexpr int TEST_PASS = 0;
constexpr int TEST_FAIL = 1;
constexpr int TEST_SKIP = 77;  // 自动测试跳过码

// 硬件配置
constexpr const char* PCI_PORT0 = "0000:08:00.0";
constexpr const char* PCI_PORT1 = "0000:08:00.1";

// 测试配置
constexpr const char* TEST_PROGRAM_NAME = "l2fwd_hardware_test";
constexpr uint16_t TEST_PORT_0 = 0;
constexpr uint16_t TEST_PORT_1 = 1;
constexpr uint32_t TEST_LINK_TIMEOUT_MS = 10000;


// ============================================================================
// 硬件检测函数
// ============================================================================

/// @brief 读取符号链接目标
/// @param path 符号链接路径
/// @return 链接目标，失败返回空字符串
std::string read_symlink_target(const char* path) {
    char buffer[256];
    ssize_t len = readlink(path, buffer, sizeof(buffer) - 1);
    if (len == -1) {
        return "";
    }
    buffer[len] = '\0';
    return std::string(buffer);
}

/// @brief 检查网卡是否可用（支持 Mellanox Verbs 模式和 VFIO 模式）
/// @return true 硬件可用，false 硬件不可用
bool check_hardware_available() {
    const char* driver_path0_str = "/sys/bus/pci/devices/0000:08:00.0/driver";
    const char* driver_path1_str = "/sys/bus/pci/devices/0000:08:00.1/driver";

    // 检查 Port 0 驱动（符号链接）
    std::string driver_target0 = read_symlink_target(driver_path0_str);
    if (driver_target0.empty()) {
        std::cout << "检测: 无法读取 " << driver_path0_str << " (网卡未绑定任何驱动)\n";
        return false;
    }

    // 检查 Port 1 驱动（符号链接）
    std::string driver_target1 = read_symlink_target(driver_path1_str);
    if (driver_target1.empty()) {
        std::cout << "检测: 无法读取 " << driver_path1_str << " (网卡未绑定任何驱动)\n";
        return false;
    }

    // Mellanox 网卡支持两种模式:
    // 1. Verbs 模式: mlx5_core 内核驱动（推荐）
    // 2. VFIO 模式: vfio-pci 驱动
    bool port0_ok = (driver_target0.find("mlx5_core") != std::string::npos ||
                     driver_target0.find("vfio-pci") != std::string::npos);
    bool port1_ok = (driver_target1.find("mlx5_core") != std::string::npos ||
                     driver_target1.find("vfio-pci") != std::string::npos);

    if (!port0_ok) {
        std::cout << "检测: Port 0 驱动不支持 DPDK (当前: " << driver_target0 << ")\n";
        std::cout << "       需要 mlx5_core (Verbs) 或 vfio-pci\n";
        return false;
    }

    if (!port1_ok) {
        std::cout << "检测: Port 1 驱动不支持 DPDK (当前: " << driver_target1 << ")\n";
        std::cout << "       需要 mlx5_core (Verbs) 或 vfio-pci\n";
        return false;
    }

    std::cout << "检测: Port 0 驱动: " << driver_target0 << "\n";
    std::cout << "检测: Port 1 驱动: " << driver_target1 << "\n";

    return true;
}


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
// 全局资源管理
// ============================================================================

// EAL 初始化器（全局，生命周期管理）
l2fwd::dpdk::EalInitializer* g_eal = nullptr;

// 内存池管理器
l2fwd::core::MempoolManager* g_mempool_mgr = nullptr;
l2fwd::core::Mempool* g_mempool = nullptr;

// 端口管理器
l2fwd::core::PortManager* g_port_mgr = nullptr;


/// @brief 初始化全局资源
bool init_global_resources() {
    // 1. 创建内存池管理器
    g_mempool_mgr = new l2fwd::core::MempoolManager();

    l2fwd::core::MempoolConfig mempool_config;
    mempool_config.nb_mbufs = 8192;
    mempool_config.mbuf_data_size = 2048;
    mempool_config.cache_size = 256;
    mempool_config.socket_id = l2fwd::common::SOCKET_ID_ANY;

    auto create_result = g_mempool_mgr->create_mempool("test_pool", mempool_config);
    if (create_result.is_err()) {
        std::cout << "错误: 内存池创建失败: "
                  << l2fwd::core::get_error_message(create_result.unwrap_err()) << "\n";
        return false;
    }
    g_mempool = g_mempool_mgr->get_mempool("test_pool");
    if (g_mempool == nullptr) {
        std::cout << "错误: 获取内存池失败\n";
        return false;
    }
    std::cout << "内存池创建成功\n";

    // 2. 创建端口管理器
    g_port_mgr = new l2fwd::core::PortManager();

    return true;
}


/// @brief 清理全局资源
void cleanup_global_resources() {
    if (g_port_mgr) {
        g_port_mgr->stop_all_ports();
        g_port_mgr->clear();
        delete g_port_mgr;
        g_port_mgr = nullptr;
    }

    if (g_mempool_mgr) {
        delete g_mempool_mgr;
        g_mempool_mgr = nullptr;
        g_mempool = nullptr;
    }
}


// ============================================================================
// 测试用例 1: 端口初始化测试
// ============================================================================

bool test_port_initialization_real() {
    print_test_header("端口初始化测试（真实硬件）");

    // 检查可用端口数量
    uint16_t nb_ports = l2fwd::core::PortManager::get_nb_available_ports();
    std::cout << "可用端口数量: " << nb_ports << "\n";

    if (nb_ports < 2) {
        std::cout << "错误: 需要至少 2 个端口，当前只有 " << nb_ports << " 个\n";
        print_test_result("端口初始化测试", false);
        return false;
    }

    // 配置端口
    l2fwd::core::PortManagerConfig config;
    config.nb_rx_queues = 1;
    config.nb_tx_queues = 1;
    config.rx_desc_count = 1024;
    config.tx_desc_count = 1024;
    config.link_up_timeout_ms = TEST_LINK_TIMEOUT_MS;
    config.promiscuous_enabled = true;

    // 初始化 Port 0
    auto init_result0 = g_port_mgr->init_port(
        TEST_PORT_0, g_mempool, config);
    if (init_result0.is_err()) {
        std::cout << "错误: Port 0 初始化失败: "
                  << l2fwd::core::get_error_message(init_result0.unwrap_err()) << "\n";
        print_test_result("端口初始化测试", false);
        return false;
    }
    std::cout << "Port 0 初始化成功\n";

    // 初始化 Port 1
    auto init_result1 = g_port_mgr->init_port(
        TEST_PORT_1, g_mempool, config);
    if (init_result1.is_err()) {
        std::cout << "错误: Port 1 初始化失败: "
                  << l2fwd::core::get_error_message(init_result1.unwrap_err()) << "\n";
        print_test_result("端口初始化测试", false);
        return false;
    }
    std::cout << "Port 1 初始化成功\n";

    // 获取并验证 MAC 地址
    auto mac_result0 = g_port_mgr->get_mac_addr(TEST_PORT_0);
    if (mac_result0.is_err()) {
        std::cout << "错误: 获取 Port 0 MAC 地址失败\n";
        print_test_result("端口初始化测试", false);
        return false;
    }
    l2fwd::core::MacAddr mac0 = mac_result0.unwrap();
    std::cout << "Port 0 MAC 地址: " << mac0.to_string() << "\n";

    auto mac_result1 = g_port_mgr->get_mac_addr(TEST_PORT_1);
    if (mac_result1.is_err()) {
        std::cout << "错误: 获取 Port 1 MAC 地址失败\n";
        print_test_result("端口初始化测试", false);
        return false;
    }
    l2fwd::core::MacAddr mac1 = mac_result1.unwrap();
    std::cout << "Port 1 MAC 地址: " << mac1.to_string() << "\n";

    // 启动端口
    auto start_result0 = g_port_mgr->start_port(TEST_PORT_0);
    if (start_result0.is_err()) {
        std::cout << "错误: Port 0 启动失败: "
                  << l2fwd::core::get_error_message(start_result0.unwrap_err()) << "\n";
        print_test_result("端口初始化测试", false);
        return false;
    }
    std::cout << "Port 0 启动成功\n";

    auto start_result1 = g_port_mgr->start_port(TEST_PORT_1);
    if (start_result1.is_err()) {
        std::cout << "错误: Port 1 启动失败: "
                  << l2fwd::core::get_error_message(start_result1.unwrap_err()) << "\n";
        print_test_result("端口初始化测试", false);
        return false;
    }
    std::cout << "Port 1 启动成功\n";

    // 等待链路启动
    std::cout << "等待链路启动...\n";
    bool link_up0 = l2fwd::core::PortManager::wait_link_up(
        TEST_PORT_0, TEST_LINK_TIMEOUT_MS);
    bool link_up1 = l2fwd::core::PortManager::wait_link_up(
        TEST_PORT_1, TEST_LINK_TIMEOUT_MS);

    if (!link_up0) {
        std::cout << "警告: Port 0 链路未启动（可能是光纤未连接）\n";
    } else {
        std::cout << "Port 0 链路已启动\n";
    }

    if (!link_up1) {
        std::cout << "警告: Port 1 链路未启动（可能是光纤未连接）\n";
    } else {
        std::cout << "Port 1 链路已启动\n";
    }

    // 获取链路状态
    auto link_status0 = g_port_mgr->get_link_status(TEST_PORT_0);
    if (link_status0.is_ok()) {
        l2fwd::core::LinkStatus status0 = link_status0.unwrap();
        std::cout << "Port 0 链路状态: "
                  << "up=" << (status0.link_up ? "yes" : "no")
                  << ", speed=" << status0.link_speed << " Mbps"
                  << ", duplex=" << (status0.link_full_duplex ? "full" : "half")
                  << "\n";
    }

    auto link_status1 = g_port_mgr->get_link_status(TEST_PORT_1);
    if (link_status1.is_ok()) {
        l2fwd::core::LinkStatus status1 = link_status1.unwrap();
        std::cout << "Port 1 链路状态: "
                  << "up=" << (status1.link_up ? "yes" : "no")
                  << ", speed=" << status1.link_speed << " Mbps"
                  << ", duplex=" << (status1.link_full_duplex ? "full" : "half")
                  << "\n";
    }

    print_test_result("端口初始化测试", true);
    return true;
}


// ============================================================================
// 测试用例 2: 端口对转发测试
// ============================================================================

bool test_port_pair_forwarding() {
    print_test_header("端口对转发测试");

    // 使用 SimplePortPairMapper（与 l2fwd_main_loop 兼容）
    std::vector<l2fwd::common::port_id> ports = {TEST_PORT_0, TEST_PORT_1};
    l2fwd::forwarding::SimplePortPairMapper simple_mapper(ports);

    // 验证映射
    l2fwd::common::port_id dst0 = simple_mapper.get_dst_port(TEST_PORT_0);
    l2fwd::common::port_id dst1 = simple_mapper.get_dst_port(TEST_PORT_1);

    std::cout << "SimplePortPairMapper 映射:\n";
    std::cout << "  Port " << TEST_PORT_0 << " -> Port " << dst0 << "\n";
    std::cout << "  Port " << TEST_PORT_1 << " -> Port " << dst1 << "\n";

    if (dst0 != TEST_PORT_1) {
        std::cout << "错误: Port 0 应该映射到 Port 1，实际映射到 Port " << dst0 << "\n";
        print_test_result("端口对转发测试", false);
        return false;
    }

    if (dst1 != TEST_PORT_0) {
        std::cout << "错误: Port 1 应该映射到 Port 0，实际映射到 Port " << dst1 << "\n";
        print_test_result("端口对转发测试", false);
        return false;
    }

    std::cout << "端口对映射验证成功\n";
    print_test_result("端口对转发测试", true);
    return true;
}


// ============================================================================
// 测试用例 3: MAC 地址更新测试
// ============================================================================

bool test_mac_address_update() {
    print_test_header("MAC 地址更新测试");

    // 注意: 此测试需要流量生成器或光纤回环才能完全验证
    // 在没有外部流量的情况下，我们只验证接口可用性

    // 获取端口 MAC 地址
    auto mac_result0 = g_port_mgr->get_mac_addr(TEST_PORT_0);
    if (mac_result0.is_err()) {
        std::cout << "错误: 获取 Port 0 MAC 地址失败\n";
        print_test_result("MAC 地址更新测试", false);
        return false;
    }
    l2fwd::core::MacAddr mac0 = mac_result0.unwrap();

    auto mac_result1 = g_port_mgr->get_mac_addr(TEST_PORT_1);
    if (mac_result1.is_err()) {
        std::cout << "错误: 获取 Port 1 MAC 地址失败\n";
        print_test_result("MAC 地址更新测试", false);
        return false;
    }
    l2fwd::core::MacAddr mac1 = mac_result1.unwrap();

    std::cout << "Port 0 MAC: " << mac0.to_string() << "\n";
    std::cout << "Port 1 MAC: " << mac1.to_string() << "\n";

    // 验证 MAC 地址非零
    if (mac0.is_zero() || mac1.is_zero()) {
        std::cout << "错误: MAC 地址为零\n";
        print_test_result("MAC 地址更新测试", false);
        return false;
    }

    // 验证两个端口 MAC 地址不同
    if (mac0 == mac1) {
        std::cout << "错误: 两个端口 MAC 地址相同\n";
        print_test_result("MAC 地址更新测试", false);
        return false;
    }

    std::cout << "MAC 地址验证成功\n";

    // 注意: 完整的 MAC 地址更新测试需要发送/接收数据包
    // 这里我们只验证接口可用，不进行实际数据包测试
    std::cout << "注意: 完整 MAC 更新测试需要流量生成器\n";

    print_test_result("MAC 地址更新测试", true);
    return true;
}


// ============================================================================
// 测试用例 4: 统计收集测试
// ============================================================================

bool test_statistics_collection() {
    print_test_header("统计收集测试");

    // 创建 lcore 队列配置（直接使用结构体）
    l2fwd::core::LcoreQueueConf lcore_conf;
    auto add_result0 = lcore_conf.add_port(TEST_PORT_0);
    auto add_result1 = lcore_conf.add_port(TEST_PORT_1);

    if (add_result0.is_err() || add_result1.is_err()) {
        std::cout << "错误: 添加端口到 LcoreQueueConf 失败\n";
        print_test_result("统计收集测试", false);
        return false;
    }

    std::cout << "LcoreQueueConf 配置成功，端口数量: "
              << lcore_conf.get_port_count() << "\n";

    // 创建统计结构
    l2fwd::forwarding::PortStats stats0;
    l2fwd::forwarding::PortStats stats1;

    // 验证统计初始化
    l2fwd::forwarding::PortStats::Snapshot snap0 = stats0.get_snapshot();
    l2fwd::forwarding::PortStats::Snapshot snap1 = stats1.get_snapshot();

    std::cout << "Port 0 统计初始化: rx=" << snap0.rx_packets
              << ", tx=" << snap0.tx_packets << "\n";
    std::cout << "Port 1 统计初始化: rx=" << snap1.rx_packets
              << ", tx=" << snap1.tx_packets << "\n";

    // 验证初始值为 0
    if (snap0.rx_packets != 0 || snap0.tx_packets != 0 ||
        snap1.rx_packets != 0 || snap1.tx_packets != 0) {
        std::cout << "错误: 统计初始值应为 0\n";
        print_test_result("统计收集测试", false);
        return false;
    }

    // 测试统计更新
    stats0.rx_packets.store(100, std::memory_order_relaxed);
    stats0.tx_packets.store(50, std::memory_order_relaxed);

    snap0 = stats0.get_snapshot();
    if (snap0.rx_packets != 100 || snap0.tx_packets != 50) {
        std::cout << "错误: 统计更新失败\n";
        print_test_result("统计收集测试", false);
        return false;
    }

    std::cout << "统计更新测试成功\n";

    // 测试统计重置
    stats0.reset();
    snap0 = stats0.get_snapshot();
    if (snap0.rx_packets != 0 || snap0.tx_packets != 0) {
        std::cout << "错误: 统计重置失败\n";
        print_test_result("统计收集测试", false);
        return false;
    }

    std::cout << "统计重置测试成功\n";
    print_test_result("统计收集测试", true);
    return true;
}


// ============================================================================
// 主测试入口
// ============================================================================

int run_all_tests() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════════════╗\n";
    std::cout << "║  DPDK l2fwd C++ 重构项目 - 真实硬件系统测试          ║\n";
    std::cout << "║  网卡: Mellanox ConnectX-4 Lx (08:00.0, 08:00.1)     ║\n";
    std::cout << "╚════════════════════════════════════════════════════════╝\n";

    // 检查硬件可用性
    if (!check_hardware_available()) {
        std::cout << "\n";
        std::cout << "╔════════════════════════════════════════════════════════╗\n";
        std::cout << "║  SKIP: 硬件不可用                                      ║\n";
        std::cout << "╠════════════════════════════════════════════════════════╣\n";
        std::cout << "║  请先绑定网卡到 vfio-pci:                              ║\n";
        std::cout << "║    sudo ./scripts/bind_nic.sh bind                     ║\n";
        std::cout << "╚════════════════════════════════════════════════════════╝\n";
        return TEST_SKIP;
    }

    std::cout << "\n硬件检测通过，开始初始化...\n";

    // 初始化 EAL
    std::vector<std::string> eal_args = {
        TEST_PROGRAM_NAME,
        "-l", "2-3",
        "-n", "4",
        "-a", PCI_PORT0,
        "-a", PCI_PORT1
    };

    auto eal_result = l2fwd::dpdk::EalInitializer::create(eal_args);
    if (eal_result.is_err()) {
        std::cout << "错误: EAL 初始化失败: "
                  << l2fwd::dpdk::get_error_message(eal_result.unwrap_err()) << "\n";
        return TEST_FAIL;
    }
    g_eal = new l2fwd::dpdk::EalInitializer(std::move(eal_result).unwrap());
    std::cout << "EAL 初始化成功\n";

    // 初始化全局资源
    if (!init_global_resources()) {
        delete g_eal;
        return TEST_FAIL;
    }

    // 运行所有测试
    int passed = 0;
    int total = 0;

    struct TestCase {
        std::string name;
        bool (*func)();
    };

    std::vector<TestCase> tests = {
        {"端口初始化", test_port_initialization_real},
        {"端口对转发", test_port_pair_forwarding},
        {"MAC 地址更新", test_mac_address_update},
        {"统计收集", test_statistics_collection}
    };

    for (const auto& test : tests) {
        total++;
        if (test.func()) {
            passed++;
        }
    }

    // 清理资源
    cleanup_global_resources();
    delete g_eal;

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
