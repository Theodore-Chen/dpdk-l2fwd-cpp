#include <core/tx_buffer.hpp>

#include <gtest/gtest.h>

#include <cstring>


namespace l2fwd {
namespace core {
namespace test {


// ============================================================================
// 测试辅助类和函数
// ============================================================================

/// @brief 测试用的 DPDK 函数模拟
class MockRteEthdevTx {
public:
    static inline uint16_t mock_tx_burst_count = 0;
    static inline uint16_t mock_tx_burst_result = 0;
    static inline struct rte_mbuf* mock_tx_pkts[512];
    static inline uint16_t mock_tx_nb_pkts = 0;
    static inline common::port_id mock_last_port_id = 0;
    static inline common::queue_id mock_last_queue_id = 0;

    static void reset() {
        mock_tx_burst_count = 0;
        mock_tx_burst_result = 0;
        mock_tx_nb_pkts = 0;
        mock_last_port_id = 0;
        mock_last_queue_id = 0;
        for (std::size_t i = 0; i < 512; ++i) {
            mock_tx_pkts[i] = nullptr;
        }
    }

    static void setup_tx_burst(uint16_t result) {
        mock_tx_burst_result = result;
    }
};


// ============================================================================
// TxBufferConfig 测试
// ============================================================================

/// @brief 测试 TxBufferConfig 默认构造
TEST(TxBufferConfigTest, DefaultConstructor) {
    TxBufferConfig config;

    EXPECT_EQ(config.buffer_size, static_cast<uint16_t>(32));
    EXPECT_EQ(config.flush_interval_cycles, static_cast<uint64_t>(3000));
}


// ============================================================================
// TxBuffer 基础测试
// ============================================================================

/// @brief 测试 TxBuffer 构造和析构
TEST(TxBufferTest, ConstructorDestructor) {
    TxBufferConfig config;
    TxBuffer tx_buffer(0, 0, config);

    EXPECT_EQ(tx_buffer.get_port_id(), static_cast<common::port_id>(0));
    EXPECT_EQ(tx_buffer.get_queue_id(), static_cast<common::queue_id>(0));
    EXPECT_EQ(tx_buffer.get_buffer_size(), static_cast<uint16_t>(32));
    EXPECT_EQ(tx_buffer.get_count(), static_cast<uint16_t>(0));
}


/// @brief 测试构造函数 - 无效端口 ID
TEST(TxBufferTest, ConstructorInvalidPortId) {
    TxBufferConfig config;

    EXPECT_THROW(
        TxBuffer tx_buffer(common::MAX_PORTS, 0, config),
        TxBufferConfigInvalidException
    );
}


/// @brief 测试构造函数 - 无效队列 ID
TEST(TxBufferTest, ConstructorInvalidQueueId) {
    TxBufferConfig config;

    EXPECT_THROW(
        TxBuffer tx_buffer(0, common::MAX_TX_QUEUES, config),
        TxBufferConfigInvalidException
    );
}


/// @brief 测试构造函数 - 无效缓冲区大小
TEST(TxBufferTest, ConstructorInvalidBufferSize) {
    TxBufferConfig config;
    config.buffer_size = 0;

    EXPECT_THROW(
        TxBuffer tx_buffer(0, 0, config),
        TxBufferConfigInvalidException
    );

    config.buffer_size = 1000;  // 超过 MAX_TX_BUFFER_SIZE
    EXPECT_THROW(
        TxBuffer tx_buffer(0, 0, config),
        TxBufferConfigInvalidException
    );
}


/// @brief 测试发送空指针
TEST(TxBufferTest, SendNullPointer) {
    TxBufferConfig config;
    TxBuffer tx_buffer(0, 0, config);

    EXPECT_EQ(tx_buffer.send(static_cast<struct rte_mbuf*>(nullptr)), false);
    EXPECT_EQ(tx_buffer.send(static_cast<struct rte_mbuf**>(nullptr), 1), 0);
    EXPECT_EQ(tx_buffer.send(static_cast<struct rte_mbuf**>(nullptr), 0), 0);
}


/// @brief 测试发送零个数据包
TEST(TxBufferTest, SendZeroPackets) {
    TxBufferConfig config;
    TxBuffer tx_buffer(0, 0, config);

    struct rte_mbuf* pkts[1] = {nullptr};
    EXPECT_EQ(tx_buffer.send(pkts, 0), 0);
}


/// @brief 测试获取缓冲区数量
TEST(TxBufferTest, GetCount) {
    TxBufferConfig config;
    TxBuffer tx_buffer(0, 0, config);

    EXPECT_EQ(tx_buffer.get_count(), static_cast<uint16_t>(0));
}


/// @brief 测试获取端口和队列 ID
TEST(TxBufferTest, GetPortQueueId) {
    TxBufferConfig config;
    TxBuffer tx_buffer(1, 2, config);

    EXPECT_EQ(tx_buffer.get_port_id(), static_cast<common::port_id>(1));
    EXPECT_EQ(tx_buffer.get_queue_id(), static_cast<common::queue_id>(2));
}


/// @brief 测试获取缓冲区大小
TEST(TxBufferTest, GetBufferSize) {
    TxBufferConfig config;
    config.buffer_size = 64;
    TxBuffer tx_buffer(0, 0, config);

    EXPECT_EQ(tx_buffer.get_buffer_size(), static_cast<uint16_t>(64));
}


/// @brief 测试获取刷新间隔
TEST(TxBufferTest, GetFlushInterval) {
    TxBufferConfig config;
    config.flush_interval_cycles = 5000;
    TxBuffer tx_buffer(0, 0, config);

    EXPECT_EQ(tx_buffer.get_flush_interval(), static_cast<uint64_t>(5000));
}


/// @brief 测试设置刷新间隔
TEST(TxBufferTest, SetFlushInterval) {
    TxBufferConfig config;
    TxBuffer tx_buffer(0, 0, config);

    tx_buffer.set_flush_interval(10000);
    EXPECT_EQ(tx_buffer.get_flush_interval(), static_cast<uint64_t>(10000));
}


/// @brief 测试设置无效刷新间隔
TEST(TxBufferTest, SetFlushIntervalInvalid) {
    TxBufferConfig config;
    TxBuffer tx_buffer(0, 0, config);

    EXPECT_THROW(
        tx_buffer.set_flush_interval(50),  // 小于 MIN_FLUSH_INTERVAL_CYCLES
        TxBufferConfigInvalidException
    );

    EXPECT_THROW(
        tx_buffer.set_flush_interval(400000000),  // 大于 MAX_FLUSH_INTERVAL_CYCLES
        TxBufferConfigInvalidException
    );
}


/// @brief 测试获取状态信息
TEST(TxBufferTest, GetStatus) {
    TxBufferConfig config;
    config.buffer_size = 64;
    TxBuffer tx_buffer(0, 0, config);

    TxBufferStatus status = tx_buffer.get_status();

    EXPECT_EQ(status.port_id, static_cast<common::port_id>(0));
    EXPECT_EQ(status.queue_id, static_cast<common::queue_id>(0));
    EXPECT_EQ(status.buffer_size, static_cast<uint16_t>(64));
    EXPECT_EQ(status.current_count, static_cast<uint16_t>(0));
    EXPECT_TRUE(status.is_empty);
    EXPECT_FALSE(status.is_full);
    EXPECT_GE(status.last_flush_timestamp, static_cast<common::cycle_count>(0));
    EXPECT_EQ(status.total_tx_packets, static_cast<common::packet_count>(0));
    EXPECT_EQ(status.total_flush_count, static_cast<common::packet_count>(0));
}


/// @brief 测试清空缓冲区
TEST(TxBufferTest, Clear) {
    TxBufferConfig config;
    TxBuffer tx_buffer(0, 0, config);

    tx_buffer.clear();

    EXPECT_EQ(tx_buffer.get_count(), static_cast<uint16_t>(0));

    TxBufferStatus status = tx_buffer.get_status();
    EXPECT_TRUE(status.is_empty);
    EXPECT_FALSE(status.is_full);
}


/// @brief 测试重置统计信息
TEST(TxBufferTest, ResetStats) {
    TxBufferConfig config;
    TxBuffer tx_buffer(0, 0, config);

    tx_buffer.reset_stats();

    TxBufferStatus status = tx_buffer.get_status();
    EXPECT_EQ(status.total_tx_packets, static_cast<common::packet_count>(0));
    EXPECT_EQ(status.total_flush_count, static_cast<common::packet_count>(0));
}


/// @brief 测试刷新空缓冲区
TEST(TxBufferTest, FlushEmpty) {
    TxBufferConfig config;
    TxBuffer tx_buffer(0, 0, config);

    uint16_t nb_tx = tx_buffer.flush();

    EXPECT_EQ(nb_tx, static_cast<uint16_t>(0));
    EXPECT_EQ(tx_buffer.get_count(), static_cast<uint16_t>(0));
}


/// @brief 测试配置验证
TEST(TxBufferTest, ValidateConfig) {
    TxBufferConfig config;

    // 有效配置
    EXPECT_TRUE(TxBuffer::validate_config(config));

    // 无效缓冲区大小
    config.buffer_size = 0;
    EXPECT_FALSE(TxBuffer::validate_config(config));

    config.buffer_size = 1000;  // 超过 MAX_TX_BUFFER_SIZE
    EXPECT_FALSE(TxBuffer::validate_config(config));

    // 恢复有效缓冲区大小
    config.buffer_size = 32;

    // 无效刷新间隔
    config.flush_interval_cycles = 50;  // 小于 MIN_FLUSH_INTERVAL_CYCLES
    EXPECT_FALSE(TxBuffer::validate_config(config));

    config.flush_interval_cycles = 400000000;  // 大于 MAX_FLUSH_INTERVAL_CYCLES
    EXPECT_FALSE(TxBuffer::validate_config(config));
}


/// @brief 测试 needs_flush
TEST(TxBufferTest, NeedsFlush) {
    TxBufferConfig config;
    // 使用足够大的间隔（在有效范围内），确保刚创建时不需要刷新
    config.flush_interval_cycles = 200000000;  // 2亿周期，在有效范围内
    TxBuffer tx_buffer(0, 0, config);

    // 刚创建，不需要刷新
    EXPECT_FALSE(tx_buffer.needs_flush());
}


// ============================================================================
// TxBufferStatus 测试
// ============================================================================

/// @brief 测试 TxBufferStatus 默认构造
TEST(TxBufferStatusTest, DefaultConstructor) {
    TxBufferStatus status;

    EXPECT_EQ(status.port_id, common::INVALID_PORT_ID);
    EXPECT_EQ(status.queue_id, common::INVALID_QUEUE_ID);
    EXPECT_EQ(status.buffer_size, static_cast<uint16_t>(0));
    EXPECT_EQ(status.current_count, static_cast<uint16_t>(0));
    EXPECT_TRUE(status.is_empty);
    EXPECT_FALSE(status.is_full);
    EXPECT_EQ(status.last_flush_timestamp, static_cast<common::cycle_count>(0));
    EXPECT_EQ(status.total_tx_packets, static_cast<common::packet_count>(0));
    EXPECT_EQ(status.total_flush_count, static_cast<common::packet_count>(0));
}


} // namespace test
} // namespace core
} // namespace l2fwd

