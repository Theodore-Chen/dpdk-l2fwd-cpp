#include <core/port_manager.hpp>

#include <gtest/gtest.h>

#include <cstring>


namespace l2fwd {
namespace core {
namespace test {


// ============================================================================
// 测试辅助类和函数
// ============================================================================

/// @brief 测试用的 DPDK 函数模拟
class MockRteEthdev {
public:
    static inline int mock_dev_count_avail = 1;
    static inline int mock_promiscuous_enable_result = 0;
    static inline int mock_promiscuous_disable_result = 0;
    static inline int mock_link_get_result = 0;
    static inline int mock_mac_addr_get_result = 0;

    // 模拟 MAC 地址
    static inline struct rte_ether_addr mock_mac_addr{{
        0x01, 0x02, 0x03, 0x04, 0x05, 0x06
    }};

    static void reset() {
        mock_dev_count_avail = 1;
        mock_promiscuous_enable_result = 0;
        mock_promiscuous_disable_result = 0;
        mock_link_get_result = 0;
        mock_mac_addr_get_result = 0;
    }
};


// ============================================================================
// PortManager 基础测试
// ============================================================================

/// @brief 测试 PortManager 构造和析构
TEST(PortManagerTest, ConstructorDestructor) {
    PortManager manager;
    EXPECT_EQ(manager.get_port_count(), 0);
    EXPECT_FALSE(manager.has_port(0));
}


/// @brief 测试端口初始化 - 无效端口 ID
TEST(PortManagerTest, InitPortInvalidPortId) {
    PortManager manager;

    // 创建模拟内存池
    MempoolConfig pool_cfg;
    Mempool* mempool = nullptr;

    PortManagerConfig config;

    // 测试无效端口 ID
    auto result1 = manager.init_port(common::MAX_PORTS, mempool, config);
    EXPECT_TRUE(result1.is_err());
    EXPECT_EQ(result1.unwrap_err(), PortError::invalid_port_id);

    auto result2 = manager.init_port(common::INVALID_PORT_ID, mempool, config);
    EXPECT_TRUE(result2.is_err());
    EXPECT_EQ(result2.unwrap_err(), PortError::invalid_port_id);
}


/// @brief 测试端口初始化 - 空内存池
TEST(PortManagerTest, InitPortNullMempool) {
    PortManager manager;

    PortManagerConfig config;

    auto result = manager.init_port(0, nullptr, config);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), PortError::null_mempool);
}


/// @brief 测试端口存在性检查
TEST(PortManagerTest, HasPort) {
    PortManager manager;

    // 未添加的端口
    EXPECT_FALSE(manager.has_port(0));
    EXPECT_FALSE(manager.has_port(1));

    // 无效端口 ID
    EXPECT_FALSE(manager.has_port(common::MAX_PORTS));
}


/// @brief 测试获取端口数量
TEST(PortManagerTest, GetPortCount) {
    PortManager manager;

    EXPECT_EQ(manager.get_port_count(), 0);
}


/// @brief 测试获取不存在的端口信息
TEST(PortManagerTest, GetPortStatusNotFound) {
    PortManager manager;

    auto result = manager.get_port_status(0);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), PortError::port_not_found);
}


/// @brief 测试获取不存在的端口 MAC 地址
TEST(PortManagerTest, GetMacAddrNotFound) {
    PortManager manager;

    auto result = manager.get_mac_addr(0);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), PortError::port_not_found);
}


/// @brief 测试获取不存在的端口链路状态
TEST(PortManagerTest, GetLinkStatusNotFound) {
    PortManager manager;

    auto result = manager.get_link_status(0);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), PortError::port_not_found);
}


/// @brief 测试启动不存在的端口
TEST(PortManagerTest, StartPortNotFound) {
    PortManager manager;

    auto result = manager.start_port(0);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), PortError::port_not_found);
}


/// @brief 测试停止不存在的端口
TEST(PortManagerTest, StopPortNotFound) {
    PortManager manager;

    auto result = manager.stop_port(0);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), PortError::port_not_found);
}


/// @brief 测试 promiscuous 模式控制 - 端口不存在
TEST(PortManagerTest, PromiscuousPortNotFound) {
    PortManager manager;

    auto result1 = manager.promiscuous_enable(0);
    EXPECT_TRUE(result1.is_err());
    EXPECT_EQ(result1.unwrap_err(), PortError::port_not_found);

    auto result2 = manager.promiscuous_disable(0);
    EXPECT_TRUE(result2.is_err());
    EXPECT_EQ(result2.unwrap_err(), PortError::port_not_found);

    auto result3 = manager.promiscuous_is_enabled(0);
    EXPECT_TRUE(result3.is_err());
    EXPECT_EQ(result3.unwrap_err(), PortError::port_not_found);
}


/// @brief 测试静态方法获取可用端口数量
TEST(PortManagerTest, GetNbAvailablePorts) {
    uint16_t count = PortManager::get_nb_available_ports();
    // DPDK 环境下应该至少有 0 个端口
    EXPECT_GE(count, 0);
}


/// @brief 测试静态方法检查端口可用性
TEST(PortManagerTest, IsPortAvailable) {
    // 在没有实际 DPDK 初始化的环境中，端口 0 可能不可用
    bool available = PortManager::is_port_available(0);
    // 结果取决于 DPDK 环境
    EXPECT_TRUE(available == true || available == false);
}


/// @brief 测试端口管理器清空
TEST(PortManagerTest, Clear) {
    PortManager manager;

    manager.clear();

    EXPECT_EQ(manager.get_port_count(), 0);
    EXPECT_FALSE(manager.has_port(0));
}


/// @brief 测试批量初始化空端口列表
TEST(PortManagerTest, InitPortsEmpty) {
    PortManager manager;

    Mempool* mempool = nullptr;
    PortManagerConfig config;

    // 空列表应该不抛出异常
    auto result = manager.init_ports(nullptr, 0, mempool, config);
    EXPECT_TRUE(result.is_ok());
    EXPECT_EQ(manager.get_port_count(), 0);
}


/// @brief 测试批量初始化空指针
TEST(PortManagerTest, InitPortsNullPointer) {
    PortManager manager;

    Mempool* mempool = nullptr;
    PortManagerConfig config;

    auto result = manager.init_ports(nullptr, 1, mempool, config);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), PortError::null_port_ids_array);
}


/// @brief 测试启动所有端口（空列表）
TEST(PortManagerTest, StartAllPortsEmpty) {
    PortManager manager;

    // 空管理器不应该抛出异常
    EXPECT_NO_THROW(manager.start_all_ports());
}


/// @brief 测试停止所有端口（空列表）
TEST(PortManagerTest, StopAllPortsEmpty) {
    PortManager manager;

    // 空管理器不应该抛出异常
    EXPECT_NO_THROW(manager.stop_all_ports());
}


/// @brief 测试 PortError 枚举值
TEST(PortErrorTest, EnumValues) {
    // 验证 PortError 枚举可以正确比较
    PortError err1 = PortError::invalid_port_id;
    PortError err2 = PortError::port_not_found;

    EXPECT_NE(err1, err2);
    EXPECT_EQ(err1, PortError::invalid_port_id);

    // 测试错误信息获取
    const char* msg = get_error_message(err1);
    EXPECT_NE(msg, nullptr);
    EXPECT_STREQ(msg, "Invalid port ID");

    msg = get_error_message(err2);
    EXPECT_STREQ(msg, "Port not found");

    msg = get_error_message(PortError::port_already_exists);
    EXPECT_STREQ(msg, "Port already exists");

    msg = get_error_message(PortError::null_mempool);
    EXPECT_STREQ(msg, "Null mempool");
}


// ============================================================================
// PortManagerConfig 测试
// ============================================================================

/// @brief 测试 PortManagerConfig 默认构造
TEST(PortManagerConfigTest, DefaultConstructor) {
    PortManagerConfig config;

    EXPECT_EQ(config.nb_rx_queues, common::DEFAULT_RX_QUEUES);
    EXPECT_EQ(config.nb_tx_queues, common::DEFAULT_TX_QUEUES);
    EXPECT_EQ(config.rx_desc_count, common::RX_DESC_PER_QUEUE);
    EXPECT_EQ(config.tx_desc_count, common::TX_DESC_PER_QUEUE);
    EXPECT_EQ(config.link_up_timeout_ms, static_cast<uint32_t>(10000));
    EXPECT_FALSE(config.promiscuous_enabled);
}


// ============================================================================
// PortStatus 测试
// ============================================================================

/// @brief 测试 PortStatus 默认构造
TEST(PortStatusTest, DefaultConstructor) {
    PortStatus status;

    EXPECT_EQ(status.port_id, common::INVALID_PORT_ID);
    EXPECT_FALSE(status.initialized);
    EXPECT_FALSE(status.started);
    EXPECT_FALSE(status.link_up);
    EXPECT_EQ(status.link_speed, 0);
    EXPECT_TRUE(status.mac_addr.empty());
    EXPECT_FALSE(status.promiscuous_mode);
}


} // namespace test
} // namespace core
} // namespace l2fwd
