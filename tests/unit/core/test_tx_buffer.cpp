#include <core/tx_buffer.hpp>

#include <gtest/gtest.h>

#include <cstring>


namespace l2fwd {
namespace core {
namespace test {


// ============================================================================
// 测试辅助宏
// ============================================================================

/// @brief 辅助宏：创建 TxBuffer 实例
#define CREATE_TX_BUFFER(var_name, port_id, queue_id, config) \
    alignas(l2fwd::core::TxBuffer) unsigned char var_name##_storage[sizeof(l2fwd::core::TxBuffer)]; \
    l2fwd::core::TxBuffer& var_name = *reinterpret_cast<l2fwd::core::TxBuffer*>(var_name##_storage); \
    { auto _create_result = l2fwd::core::TxBuffer::create(port_id, queue_id, config, var_name); ASSERT_TRUE(_create_result.is_ok()); }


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
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

    EXPECT_EQ(tx_buffer.get_port_id(), static_cast<common::port_id>(0));
    EXPECT_EQ(tx_buffer.get_queue_id(), static_cast<common::queue_id>(0));
    EXPECT_EQ(tx_buffer.get_buffer_size(), static_cast<uint16_t>(32));
    EXPECT_EQ(tx_buffer.get_count(), static_cast<uint16_t>(0));
}


/// @brief 测试工厂方法 - 无效端口 ID
TEST(TxBufferTest, CreateInvalidPortId) {
    TxBufferConfig config;
    alignas(TxBuffer) unsigned char storage[sizeof(TxBuffer)];
    TxBuffer& tx_buffer = *reinterpret_cast<TxBuffer*>(storage);

    auto result = TxBuffer::create(common::MAX_PORTS, 0, config, tx_buffer);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), TxBufferError::invalid_port_id);
}


/// @brief 测试工厂方法 - 无效队列 ID
TEST(TxBufferTest, CreateInvalidQueueId) {
    TxBufferConfig config;
    alignas(TxBuffer) unsigned char storage[sizeof(TxBuffer)];
    TxBuffer& tx_buffer = *reinterpret_cast<TxBuffer*>(storage);

    auto result = TxBuffer::create(0, common::MAX_TX_QUEUES, config, tx_buffer);
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), TxBufferError::invalid_queue_id);
}


/// @brief 测试工厂方法 - 无效缓冲区大小
TEST(TxBufferTest, CreateInvalidBufferSize) {
    TxBufferConfig config;
    alignas(TxBuffer) unsigned char storage[sizeof(TxBuffer)];
    TxBuffer& tx_buffer = *reinterpret_cast<TxBuffer*>(storage);

    config.buffer_size = 0;
    auto result1 = TxBuffer::create(0, 0, config, tx_buffer);
    EXPECT_TRUE(result1.is_err());
    EXPECT_EQ(result1.unwrap_err(), TxBufferError::invalid_config);

    config.buffer_size = 1000;  // 超过 MAX_TX_BUFFER_SIZE
    auto result2 = TxBuffer::create(0, 0, config, tx_buffer);
    EXPECT_TRUE(result2.is_err());
    EXPECT_EQ(result2.unwrap_err(), TxBufferError::invalid_config);
}


/// @brief 测试发送空指针
TEST(TxBufferTest, SendNullPointer) {
    TxBufferConfig config;
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

    EXPECT_EQ(tx_buffer.send(static_cast<struct rte_mbuf*>(nullptr)), false);
    EXPECT_EQ(tx_buffer.send(static_cast<struct rte_mbuf**>(nullptr), 1), 0);
    EXPECT_EQ(tx_buffer.send(static_cast<struct rte_mbuf**>(nullptr), 0), 0);
}


/// @brief 测试发送零个数据包
TEST(TxBufferTest, SendZeroPackets) {
    TxBufferConfig config;
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

    struct rte_mbuf* pkts[1] = {nullptr};
    EXPECT_EQ(tx_buffer.send(pkts, 0), 0);
}


/// @brief 测试获取缓冲区数量
TEST(TxBufferTest, GetCount) {
    TxBufferConfig config;
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

    EXPECT_EQ(tx_buffer.get_count(), static_cast<uint16_t>(0));
}


/// @brief 测试获取端口和队列 ID
TEST(TxBufferTest, GetPortQueueId) {
    TxBufferConfig config;
    CREATE_TX_BUFFER(tx_buffer, 1, 2, config);

    EXPECT_EQ(tx_buffer.get_port_id(), static_cast<common::port_id>(1));
    EXPECT_EQ(tx_buffer.get_queue_id(), static_cast<common::queue_id>(2));
}


/// @brief 测试获取缓冲区大小
TEST(TxBufferTest, GetBufferSize) {
    TxBufferConfig config;
    config.buffer_size = 64;
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

    EXPECT_EQ(tx_buffer.get_buffer_size(), static_cast<uint16_t>(64));
}


/// @brief 测试获取刷新间隔
TEST(TxBufferTest, GetFlushInterval) {
    TxBufferConfig config;
    config.flush_interval_cycles = 5000;
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

    EXPECT_EQ(tx_buffer.get_flush_interval(), static_cast<uint64_t>(5000));
}


/// @brief 测试设置刷新间隔
TEST(TxBufferTest, SetFlushInterval) {
    TxBufferConfig config;
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

    auto result = tx_buffer.set_flush_interval(10000);
    ASSERT_TRUE(result.is_ok());
    EXPECT_EQ(tx_buffer.get_flush_interval(), static_cast<uint64_t>(10000));
}


/// @brief 测试设置无效刷新间隔
TEST(TxBufferTest, SetFlushIntervalInvalid) {
    TxBufferConfig config;
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

    auto result1 = tx_buffer.set_flush_interval(50);  // 小于 MIN_FLUSH_INTERVAL_CYCLES
    EXPECT_TRUE(result1.is_err());
    EXPECT_EQ(result1.unwrap_err(), TxBufferError::invalid_flush_interval);

    auto result2 = tx_buffer.set_flush_interval(400000000);  // 大于 MAX_FLUSH_INTERVAL_CYCLES
    EXPECT_TRUE(result2.is_err());
    EXPECT_EQ(result2.unwrap_err(), TxBufferError::invalid_flush_interval);
}


/// @brief 测试获取状态信息
TEST(TxBufferTest, GetStatus) {
    TxBufferConfig config;
    config.buffer_size = 64;
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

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
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

    tx_buffer.clear();

    EXPECT_EQ(tx_buffer.get_count(), static_cast<uint16_t>(0));

    TxBufferStatus status = tx_buffer.get_status();
    EXPECT_TRUE(status.is_empty);
    EXPECT_FALSE(status.is_full);
}


/// @brief 测试重置统计信息
TEST(TxBufferTest, ResetStats) {
    TxBufferConfig config;
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

    tx_buffer.reset_stats();

    TxBufferStatus status = tx_buffer.get_status();
    EXPECT_EQ(status.total_tx_packets, static_cast<common::packet_count>(0));
    EXPECT_EQ(status.total_flush_count, static_cast<common::packet_count>(0));
}


/// @brief 测试刷新空缓冲区
TEST(TxBufferTest, FlushEmpty) {
    TxBufferConfig config;
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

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
    CREATE_TX_BUFFER(tx_buffer, 0, 0, config);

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
