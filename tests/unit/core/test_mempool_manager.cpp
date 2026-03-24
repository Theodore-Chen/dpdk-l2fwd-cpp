#include <core/mempool_manager.hpp>

#include <gtest/gtest.h>


namespace l2fwd {
namespace core {
namespace test {


// ============================================================================
// MempoolManager 基础测试
// ============================================================================

/// @brief 测试 MempoolManager 构造和析构
TEST(MempoolManagerTest, ConstructorDestructor) {
    MempoolManager manager;
    EXPECT_EQ(manager.get_mempool_count(), 0);
    EXPECT_TRUE(manager.is_empty());
    EXPECT_FALSE(manager.has_mempool("test_pool"));
}


/// @brief 测试内存池名称验证
TEST(MempoolManagerTest, ValidateName) {
    // 有效名称
    EXPECT_TRUE(MempoolManager::validate_name("mempool"));
    EXPECT_TRUE(MempoolManager::validate_name("mempool_0"));
    EXPECT_TRUE(MempoolManager::validate_name("Mempool0"));
    EXPECT_TRUE(MempoolManager::validate_name("abc123"));
    EXPECT_TRUE(MempoolManager::validate_name("_test"));

    // 无效名称
    EXPECT_FALSE(MempoolManager::validate_name(""));
    EXPECT_FALSE(MempoolManager::validate_name("mempool-with-dash"));
    EXPECT_FALSE(MempoolManager::validate_name("mempool.with.dot"));
    EXPECT_FALSE(MempoolManager::validate_name("mempool with space"));
    EXPECT_FALSE(MempoolManager::validate_name("mempool@special"));
}


/// @brief 测试内存池配置验证
TEST(MempoolManagerTest, ValidateConfig) {
    MempoolConfig config;

    // 有效配置
    config.nb_mbufs = 2048;  // 2 的幂次方
    config.mbuf_data_size = 2048;
    config.cache_size = 256;
    EXPECT_TRUE(MempoolManager::validate_config(config));

    config.nb_mbufs = 4096;
    config.cache_size = 512;
    EXPECT_TRUE(MempoolManager::validate_config(config));

    // 无效配置 - mbuf 数量太小
    config.nb_mbufs = 64;  // 小于 MIN_NB_MBUFS
    EXPECT_FALSE(MempoolManager::validate_config(config));

    // 无效配置 - mbuf 数量太大
    config.nb_mbufs = 2 * 1024 * 1024;
    EXPECT_FALSE(MempoolManager::validate_config(config));

    // 无效配置 - 非 2 的幂次方
    config.nb_mbufs = 2047;
    EXPECT_FALSE(MempoolManager::validate_config(config));

    config.nb_mbufs = 3000;
    EXPECT_FALSE(MempoolManager::validate_config(config));

    // 无效配置 - 数据区大小为 0
    config.nb_mbufs = 2048;
    config.mbuf_data_size = 0;
    EXPECT_FALSE(MempoolManager::validate_config(config));

    // 无效配置 - 缓存大小太大
    config.mbuf_data_size = 2048;
    config.cache_size = 1024;  // 大于 MAX_CACHE_SIZE
    EXPECT_FALSE(MempoolManager::validate_config(config));

    // 无效配置 - 缓存大小超过 mbuf 数量的一半
    config.nb_mbufs = 512;
    config.cache_size = 300;  // > 512 / 2
    EXPECT_FALSE(MempoolManager::validate_config(config));
}


/// @brief 测试获取内存池数量
TEST(MempoolManagerTest, GetMempoolCount) {
    MempoolManager manager;

    EXPECT_EQ(manager.get_mempool_count(), 0);
}


/// @brief 测试检查内存池是否存在
TEST(MempoolManagerTest, HasMempool) {
    MempoolManager manager;

    EXPECT_FALSE(manager.has_mempool("test_pool"));
    EXPECT_FALSE(manager.has_mempool(""));
}


/// @brief 测试获取不存在的内存池
TEST(MempoolManagerTest, GetMempoolNotFound) {
    MempoolManager manager;

    EXPECT_EQ(manager.get_mempool("nonexistent"), nullptr);
    EXPECT_EQ(manager.get_mempool(""), nullptr);
}


/// @brief 测试销毁不存在的内存池
TEST(MempoolManagerTest, DestroyMempoolNotFound) {
    MempoolManager manager;

    auto result = manager.destroy_mempool("nonexistent");
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), l2fwd::core::MempoolError::not_found);
}


// ============================================================================
// 端口绑定测试
// ============================================================================

/// @brief 测试端口绑定检查
TEST(MempoolManagerTest, IsPortBound) {
    MempoolManager manager;

    EXPECT_FALSE(manager.is_port_bound(0));
    EXPECT_FALSE(manager.is_port_bound(1));
    EXPECT_FALSE(manager.is_port_bound(common::MAX_PORTS));
}


/// @brief 测试获取端口内存池
TEST(MempoolManagerTest, GetPortMempool) {
    MempoolManager manager;

    EXPECT_EQ(manager.get_port_mempool(0), nullptr);
    EXPECT_EQ(manager.get_port_mempool(1), nullptr);
}


/// @brief 测试解绑端口
TEST(MempoolManagerTest, UnbindPort) {
    MempoolManager manager;

    // 解绑未绑定的端口不应该抛出异常
    EXPECT_NO_THROW(manager.unbind_port(0));
    EXPECT_NO_THROW(manager.unbind_port(common::MAX_PORTS));
}


/// @brief 测试绑定端口到不存在的内存池
TEST(MempoolManagerTest, BindPortMempoolNotFound) {
    MempoolManager manager;

    auto result = manager.bind_port(0, "nonexistent");
    EXPECT_TRUE(result.is_err());
    EXPECT_EQ(result.unwrap_err(), l2fwd::core::MempoolError::mempool_not_found);
}


/// @brief 测试无效端口 ID
TEST(MempoolManagerTest, InvalidPortId) {
    MempoolManager manager;

    auto result1 = manager.bind_port(common::MAX_PORTS, "test");
    EXPECT_TRUE(result1.is_err());
    EXPECT_EQ(result1.unwrap_err(), l2fwd::core::MempoolError::invalid_port_id);

    auto result2 = manager.bind_port(common::INVALID_PORT_ID, "test");
    EXPECT_TRUE(result2.is_err());
    EXPECT_EQ(result2.unwrap_err(), l2fwd::core::MempoolError::invalid_port_id);
}


// ============================================================================
// 内存池管理测试
// ============================================================================

/// @brief 测试清空管理器
TEST(MempoolManagerTest, Clear) {
    MempoolManager manager;

    manager.clear();

    EXPECT_EQ(manager.get_mempool_count(), 0);
    EXPECT_TRUE(manager.is_empty());
}


/// @brief 测试销毁所有内存池
TEST(MempoolManagerTest, DestroyAll) {
    MempoolManager manager;

    manager.destroy_all();

    EXPECT_EQ(manager.get_mempool_count(), 0);
    EXPECT_TRUE(manager.is_empty());
    EXPECT_FALSE(manager.is_port_bound(0));
}


// ============================================================================
// MempoolConfig 测试
// ============================================================================

/// @brief 测试 MempoolConfig 默认构造
TEST(MempoolConfigTest, DefaultConstructor) {
    MempoolConfig config;

    EXPECT_EQ(config.nb_mbufs, common::MBUF_POOL_SIZE);
    EXPECT_EQ(config.mbuf_data_size, common::DEFAULT_MBUF_SIZE);
    EXPECT_EQ(config.cache_size, common::MBUF_CACHE_SIZE);
    EXPECT_EQ(config.socket_id, static_cast<uint32_t>(common::SOCKET_ID_ANY));
}


} // namespace test
} // namespace core
} // namespace l2fwd
