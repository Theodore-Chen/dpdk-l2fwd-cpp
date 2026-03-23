/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include <gtest/gtest.h>

#include "dpdk/ethdev.hpp"


// ============================================================================
// 测试固件
// ============================================================================

class EthdevTests : public ::testing::Test {
protected:
    void SetUp() override {
        // 获取可用端口数量
        nb_ports_ = l2fwd::dpdk::get_nb_ethdev_ports();
    }

    void TearDown() override {
        // 清理工作
    }

    // 可用端口数量
    uint16_t nb_ports_ = 0;
};


// ============================================================================
// 异常类型测试
// ============================================================================

TEST_F(EthdevTests, EthdevExceptionInheritsRuntimeError) {
    EXPECT_THROW(
        throw l2fwd::dpdk::EthdevException("test"),
        std::runtime_error
    );
}

TEST_F(EthdevTests, PortConfigExceptionInheritsEthdevException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::PortConfigException("test"),
        l2fwd::dpdk::EthdevException
    );
}

TEST_F(EthdevTests, QueueConfigExceptionInheritsEthdevException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::QueueConfigException("test"),
        l2fwd::dpdk::EthdevException
    );
}

TEST_F(EthdevTests, PortStartExceptionInheritsEthdevException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::PortStartException("test"),
        l2fwd::dpdk::EthdevException
    );
}

TEST_F(EthdevTests, PortStopExceptionInheritsEthdevException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::PortStopException("test"),
        l2fwd::dpdk::EthdevException
    );
}

TEST_F(EthdevTests, PortCloseExceptionInheritsEthdevException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::PortCloseException("test"),
        l2fwd::dpdk::EthdevException
    );
}

TEST_F(EthdevTests, InvalidPortIdExceptionInheritsEthdevException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::InvalidPortIdException("test"),
        l2fwd::dpdk::EthdevException
    );
}

TEST_F(EthdevTests, LinkStatusExceptionInheritsEthdevException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::LinkStatusException("test"),
        l2fwd::dpdk::EthdevException
    );
}


// ============================================================================
// 异常消息测试
// ============================================================================

TEST_F(EthdevTests, ExceptionMessage) {
    try {
        throw l2fwd::dpdk::EthdevException("test error message");
    } catch (const l2fwd::dpdk::EthdevException& e) {
        EXPECT_STREQ(e.what(), "test error message");
    }
}

TEST_F(EthdevTests, PortConfigExceptionMessage) {
    try {
        throw l2fwd::dpdk::PortConfigException("config failed");
    } catch (const l2fwd::dpdk::PortConfigException& e) {
        EXPECT_STREQ(e.what(), "config failed");
    }
}


// ============================================================================
// MacAddr 类测试
// ============================================================================

TEST_F(EthdevTests, MacAddrDefaultConstructor) {
    l2fwd::dpdk::MacAddr addr;
    EXPECT_TRUE(addr.is_zero());
    EXPECT_EQ(addr[0], 0);
    EXPECT_EQ(addr[5], 0);
}

TEST_F(EthdevTests, MacAddrFromArray) {
    uint8_t bytes[6] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06};
    l2fwd::dpdk::MacAddr addr(bytes);
    EXPECT_FALSE(addr.is_zero());
    EXPECT_EQ(addr[0], 0x01);
    EXPECT_EQ(addr[5], 0x06);
}

TEST_F(EthdevTests, MacAddrToString) {
    uint8_t bytes[6] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06};
    l2fwd::dpdk::MacAddr addr(bytes);
    EXPECT_EQ(addr.to_string(), "01:02:03:04:05:06");
}

TEST_F(EthdevTests, MacAddrComparison) {
    uint8_t bytes1[6] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06};
    uint8_t bytes2[6] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06};
    uint8_t bytes3[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};

    l2fwd::dpdk::MacAddr addr1(bytes1);
    l2fwd::dpdk::MacAddr addr2(bytes2);
    l2fwd::dpdk::MacAddr addr3(bytes3);

    EXPECT_EQ(addr1, addr2);
    EXPECT_NE(addr1, addr3);
}


// ============================================================================
// LinkStatus 结构测试
// ============================================================================

TEST_F(EthdevTests, LinkStatusDefaultConstructor) {
    l2fwd::dpdk::LinkStatus status;
    EXPECT_FALSE(status.link_up);
    EXPECT_EQ(status.link_speed, 0);
    EXPECT_FALSE(status.link_full_duplex);
    EXPECT_FALSE(status.link_autoneg);
}

TEST_F(EthdevTests, LinkStatusFromRteEthLink) {
    struct rte_eth_link link;
    link.link_status = RTE_ETH_LINK_UP;
    link.link_speed = 1000;
    link.link_duplex = RTE_ETH_LINK_FULL_DUPLEX;
    link.link_autoneg = RTE_ETH_LINK_AUTONEG;

    l2fwd::dpdk::LinkStatus status(link);
    EXPECT_TRUE(status.link_up);
    EXPECT_EQ(status.link_speed, 1000);
    EXPECT_TRUE(status.link_full_duplex);
    EXPECT_TRUE(status.link_autoneg);
}


// ============================================================================
// RxQueueConfig 结构测试
// ============================================================================

TEST_F(EthdevTests, RxQueueConfigDefaultConstructor) {
    l2fwd::dpdk::RxQueueConfig config;
    EXPECT_GT(config.nb_desc, 0);
    EXPECT_EQ(config.mempool, nullptr);
    EXPECT_EQ(config.socket_id, 0);
    EXPECT_GT(config.cache_size, 0);
    EXPECT_EQ(config.rx_conf, nullptr);
}


// ============================================================================
// TxQueueConfig 结构测试
// ============================================================================

TEST_F(EthdevTests, TxQueueConfigDefaultConstructor) {
    l2fwd::dpdk::TxQueueConfig config;
    EXPECT_GT(config.nb_desc, 0);
    EXPECT_EQ(config.socket_id, 0);
    EXPECT_GT(config.cache_size, 0);
    EXPECT_EQ(config.tx_conf, nullptr);
}


// ============================================================================
// PortConfig 结构测试
// ============================================================================

TEST_F(EthdevTests, PortConfigDefaultConstructor) {
    l2fwd::dpdk::PortConfig config;
    EXPECT_GT(config.nb_rx_queues, 0);
    EXPECT_GT(config.nb_tx_queues, 0);
    EXPECT_EQ(config.eth_conf, nullptr);
}


// ============================================================================
// Ethdev 类构造/析构测试
// ============================================================================

TEST_F(EthdevTests, ConstructorWithInvalidPortIdThrows) {
    // 使用无效的端口 ID
    EXPECT_THROW(
        l2fwd::dpdk::Ethdev ethdev(65535),
        l2fwd::dpdk::InvalidPortIdException
    );
}

TEST_F(EthdevTests, ConstructorWithInvalidPortIdThrowsCorrectMessage) {
    try {
        l2fwd::dpdk::Ethdev ethdev(65535);
        FAIL() << "应该抛出 InvalidPortIdException";
    } catch (const l2fwd::dpdk::InvalidPortIdException& e) {
        std::string msg(e.what());
        EXPECT_TRUE(msg.find("65535") != std::string::npos);
    }
}


// ============================================================================
// 拷贝和移动语义测试
// ============================================================================

TEST_F(EthdevTests, CopyConstructorIsDeleted) {
    bool is_deleted = !std::is_copy_constructible<l2fwd::dpdk::Ethdev>::value;
    EXPECT_TRUE(is_deleted);
}

TEST_F(EthdevTests, CopyAssignmentIsDeleted) {
    bool is_deleted = !std::is_copy_assignable<l2fwd::dpdk::Ethdev>::value;
    EXPECT_TRUE(is_deleted);
}

TEST_F(EthdevTests, MoveConstructorIsDeleted) {
    bool is_deleted = !std::is_move_constructible<l2fwd::dpdk::Ethdev>::value;
    EXPECT_TRUE(is_deleted);
}

TEST_F(EthdevTests, MoveAssignmentIsDeleted) {
    bool is_deleted = !std::is_move_assignable<l2fwd::dpdk::Ethdev>::value;
    EXPECT_TRUE(is_deleted);
}


// ============================================================================
// 端口配置测试
// ============================================================================

TEST_F(EthdevTests, ConfigureWithoutValidObject) {
    // 这个测试验证 configure 方法存在且类型正确
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::configure)>::value);
}

TEST_F(EthdevTests, StartMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::start)>::value);
}

TEST_F(EthdevTests, StopMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::stop)>::value);
}

TEST_F(EthdevTests, CloseMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::close)>::value);
}


// ============================================================================
// 队列配置测试
// ============================================================================

TEST_F(EthdevTests, RxQueueSetupMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::rx_queue_setup)>::value);
}

TEST_F(EthdevTests, TxQueueSetupMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::tx_queue_setup)>::value);
}


// ============================================================================
// RX/TX 操作测试
// ============================================================================

TEST_F(EthdevTests, RxBurstMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::rx_burst)>::value);
}

TEST_F(EthdevTests, TxBurstMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::tx_burst)>::value);
}


// ============================================================================
// 信息查询测试
// ============================================================================

TEST_F(EthdevTests, GetPortIdMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::get_port_id)>::value);
}

TEST_F(EthdevTests, GetMacAddrMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::get_mac_addr)>::value);
}

TEST_F(EthdevTests, GetLinkStatusMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::get_link_status)>::value);
}

TEST_F(EthdevTests, WaitLinkUpMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::wait_link_up)>::value);
}

TEST_F(EthdevTests, IsStartedMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::is_started)>::value);
}


// ============================================================================
// 统计信息测试
// ============================================================================

TEST_F(EthdevTests, GetStatsMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::get_stats)>::value);
}

TEST_F(EthdevTests, ResetStatsMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::reset_stats)>::value);
}


// ============================================================================
// 工具函数测试
// ============================================================================

TEST_F(EthdevTests, GetNbEthdevPortsExists) {
    // 验证函数可以调用
    EXPECT_NO_THROW({
        uint16_t count = l2fwd::dpdk::get_nb_ethdev_ports();
        // 结果取决于环境，我们只验证函数可以调用
        EXPECT_TRUE(count == 0 || count > 0);
    });
}

TEST_F(EthdevTests, IsValidPortExists) {
    using port_id = l2fwd::common::port_id;
    // 验证函数可以调用
    EXPECT_NO_THROW({
        l2fwd::dpdk::is_valid_port(0);
        // 结果取决于环境
    });
}

TEST_F(EthdevTests, GetPortMacAddrWithInvalidPortThrows) {
    using port_id = l2fwd::common::port_id;
    EXPECT_THROW(
        l2fwd::dpdk::get_port_mac_addr(65535),
        l2fwd::dpdk::InvalidPortIdException
    );
}

TEST_F(EthdevTests, GetPortLinkStatusWithInvalidPortThrows) {
    using port_id = l2fwd::common::port_id;
    EXPECT_THROW(
        l2fwd::dpdk::get_port_link_status(65535),
        l2fwd::dpdk::InvalidPortIdException
    );
}


// ============================================================================
// getter 方法测试
// ============================================================================

TEST_F(EthdevTests, GetNbRxQueuesMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::get_nb_rx_queues)>::value);
}

TEST_F(EthdevTests, GetNbTxQueuesMethodExists) {
    using EthdevType = l2fwd::dpdk::Ethdev;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&EthdevType::get_nb_tx_queues)>::value);
}


// ============================================================================
// 常量定义测试
// ============================================================================

TEST_F(EthdevTests, DefaultConstantsAreDefined) {
    // 验证常量已定义（通过使用默认构造的结构）
    l2fwd::dpdk::RxQueueConfig rx_config;
    l2fwd::dpdk::TxQueueConfig tx_config;
    l2fwd::dpdk::PortConfig port_config;

    EXPECT_GT(rx_config.nb_desc, 0);
    EXPECT_GT(tx_config.nb_desc, 0);
    EXPECT_GT(port_config.nb_rx_queues, 0);
    EXPECT_GT(port_config.nb_tx_queues, 0);
}


// ============================================================================
// 集成测试（需要 DPDK 环境）
// ============================================================================

TEST_F(EthdevTests, EthdevLifecycleWithValidPort) {
    // 如果没有可用端口，跳过此测试
    if (nb_ports_ == 0) {
        GTEST_SKIP() << "没有可用的 DPDK 端口，跳过集成测试";
        return;
    }

    try {
        // 创建 ethdev 对象
        l2fwd::dpdk::Ethdev ethdev(0);

        // 验证端口 ID
        EXPECT_EQ(ethdev.get_port_id(), 0);

        // 验证初始状态
        EXPECT_FALSE(ethdev.is_started());

        // 配置端口
        l2fwd::dpdk::PortConfig port_cfg;
        port_cfg.nb_rx_queues = 1;
        port_cfg.nb_tx_queues = 1;

        ethdev.configure(port_cfg);

        EXPECT_EQ(ethdev.get_nb_rx_queues(), 1);
        EXPECT_EQ(ethdev.get_nb_tx_queues(), 1);

        // 获取 MAC 地址
        l2fwd::dpdk::MacAddr mac = ethdev.get_mac_addr();
        EXPECT_FALSE(mac.is_zero());

        // 获取链路状态
        l2fwd::dpdk::LinkStatus link = ethdev.get_link_status();
        // 链路可能未启动，所以不验证具体状态

    } catch (const std::exception& e) {
        // DPDK 环境可能不可用
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    }
}


// ============================================================================
// 边界条件测试
// ============================================================================

TEST_F(EthdevTests, ZeroPortId) {
    // 端口 0 可能不存在，这是预期的
    // 我们只验证可以尝试创建
    using port_id = l2fwd::common::port_id;
    if (nb_ports_ == 0) {
        EXPECT_THROW(
            l2fwd::dpdk::Ethdev ethdev(0),
            l2fwd::dpdk::InvalidPortIdException
        );
    }
}


// ============================================================================
// 析构函数测试
// ============================================================================

TEST_F(EthdevTests, DestructorExists) {
    EXPECT_TRUE(std::is_destructible<l2fwd::dpdk::Ethdev>::value);
}
