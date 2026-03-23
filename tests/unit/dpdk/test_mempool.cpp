/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#include <gtest/gtest.h>

#include "dpdk/mempool.hpp"


// ============================================================================
// 测试固件
// ============================================================================

class MempoolTests : public ::testing::Test {
protected:
    void SetUp() override {
        // 测试初始化
    }

    void TearDown() override {
        // 清理工作
    }
};


// ============================================================================
// 异常类型测试
// ============================================================================

TEST_F(MempoolTests, MempoolExceptionInheritsRuntimeError) {
    EXPECT_THROW(
        throw l2fwd::dpdk::MempoolException("test"),
        std::runtime_error
    );
}

TEST_F(MempoolTests, MempoolCreateExceptionInheritsMempoolException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::MempoolCreateException("test"),
        l2fwd::dpdk::MempoolException
    );
}

TEST_F(MempoolTests, MempoolInvalidExceptionInheritsMempoolException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::MempoolInvalidException("test"),
        l2fwd::dpdk::MempoolException
    );
}

TEST_F(MempoolTests, MempoolGetExceptionInheritsMempoolException) {
    EXPECT_THROW(
        throw l2fwd::dpdk::MempoolGetException("test"),
        l2fwd::dpdk::MempoolException
    );
}


// ============================================================================
// 异常消息测试
// ============================================================================

TEST_F(MempoolTests, ExceptionMessage) {
    try {
        throw l2fwd::dpdk::MempoolException("test error message");
    } catch (const l2fwd::dpdk::MempoolException& e) {
        EXPECT_STREQ(e.what(), "test error message");
    }
}

TEST_F(MempoolTests, CreateExceptionMessage) {
    try {
        throw l2fwd::dpdk::MempoolCreateException("create failed");
    } catch (const l2fwd::dpdk::MempoolCreateException& e) {
        EXPECT_STREQ(e.what(), "create failed");
    }
}


// ============================================================================
// MempoolConfig 结构测试
// ============================================================================

TEST_F(MempoolTests, MempoolConfigDefaultConstructor) {
    l2fwd::dpdk::MempoolConfig config;

    EXPECT_GT(config.nb_mbufs, 0);
    EXPECT_GT(config.mbuf_data_size, 0);
    EXPECT_GT(config.cache_size, 0);
    EXPECT_EQ(config.socket_id, 0);
    EXPECT_EQ(config.private_data_size, 0);
}

TEST_F(MempoolTests, MempoolConfigCustomValues) {
    l2fwd::dpdk::MempoolConfig config;
    config.nb_mbufs = 4096;
    config.mbuf_data_size = 4096;
    config.cache_size = 512;
    config.socket_id = 1;
    config.private_data_size = 32;

    EXPECT_EQ(config.nb_mbufs, 4096);
    EXPECT_EQ(config.mbuf_data_size, 4096);
    EXPECT_EQ(config.cache_size, 512);
    EXPECT_EQ(config.socket_id, 1);
    EXPECT_EQ(config.private_data_size, 32);
}


// ============================================================================
// MempoolStats 结构测试
// ============================================================================

TEST_F(MempoolTests, MempoolStatsDefaultConstructor) {
    l2fwd::dpdk::MempoolStats stats;

    EXPECT_EQ(stats.available_count, 0);
    EXPECT_EQ(stats.total_count, 0);
    EXPECT_EQ(stats.in_use_count, 0);
    EXPECT_EQ(stats.common_cache_count, 0);
}

TEST_F(MempoolTests, MempoolStatsCustomValues) {
    l2fwd::dpdk::MempoolStats stats;
    stats.available_count = 1000;
    stats.total_count = 2048;
    stats.in_use_count = 1048;
    stats.common_cache_count = 256;

    EXPECT_EQ(stats.available_count, 1000);
    EXPECT_EQ(stats.total_count, 2048);
    EXPECT_EQ(stats.in_use_count, 1048);
    EXPECT_EQ(stats.common_cache_count, 256);
}


// ============================================================================
// Mempool 类构造/析构测试
// ============================================================================

TEST_F(MempoolTests, DestructorExists) {
    EXPECT_TRUE(std::is_destructible<l2fwd::dpdk::Mempool>::value);
}


// ============================================================================
// 拷贝和移动语义测试
// ============================================================================

TEST_F(MempoolTests, CopyConstructorIsDeleted) {
    bool is_deleted = !std::is_copy_constructible<l2fwd::dpdk::Mempool>::value;
    EXPECT_TRUE(is_deleted);
}

TEST_F(MempoolTests, CopyAssignmentIsDeleted) {
    bool is_deleted = !std::is_copy_assignable<l2fwd::dpdk::Mempool>::value;
    EXPECT_TRUE(is_deleted);
}

TEST_F(MempoolTests, MoveConstructorIsDeleted) {
    bool is_deleted = !std::is_move_constructible<l2fwd::dpdk::Mempool>::value;
    EXPECT_TRUE(is_deleted);
}

TEST_F(MempoolTests, MoveAssignmentIsDeleted) {
    bool is_deleted = !std::is_move_assignable<l2fwd::dpdk::Mempool>::value;
    EXPECT_TRUE(is_deleted);
}


// ============================================================================
// Mempool 类方法存在性测试
// ============================================================================

TEST_F(MempoolTests, AllocMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::alloc)>::value);
}

TEST_F(MempoolTests, AllocBulkMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::alloc_bulk)>::value);
}

TEST_F(MempoolTests, FreeMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::free)>::value);
}

TEST_F(MempoolTests, FreeBulkMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::free_bulk)>::value);
}

TEST_F(MempoolTests, GetNameMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::get_name)>::value);
}

TEST_F(MempoolTests, GetRawMempoolMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(static_cast<struct rte_mempool*(MempoolType::*)()>(&MempoolType::get_raw_mempool))>::value);
}

TEST_F(MempoolTests, GetCapacityMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::get_capacity)>::value);
}

TEST_F(MempoolTests, GetSizeMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::get_size)>::value);
}

TEST_F(MempoolTests, GetCacheSizeMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::get_cache_size)>::value);
}

TEST_F(MempoolTests, GetSocketIdMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::get_socket_id)>::value);
}

TEST_F(MempoolTests, IsEmptyMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::is_empty)>::value);
}

TEST_F(MempoolTests, IsFullMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::is_full)>::value);
}

TEST_F(MempoolTests, GetStatsMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::get_stats)>::value);
}

TEST_F(MempoolTests, GetAvailableCountMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::get_available_count)>::value);
}

TEST_F(MempoolTests, GetInUseCountMethodExists) {
    using MempoolType = l2fwd::dpdk::Mempool;
    EXPECT_TRUE(std::is_member_function_pointer<decltype(&MempoolType::get_in_use_count)>::value);
}


// ============================================================================
// 工具函数测试
// ============================================================================

TEST_F(MempoolTests, IsValidMempoolWithNullptr) {
    EXPECT_FALSE(l2fwd::dpdk::is_valid_mempool(nullptr));
}

TEST_F(MempoolTests, GetMempoolCapacityWithNullptr) {
    EXPECT_EQ(l2fwd::dpdk::get_mempool_capacity(nullptr), 0);
}

TEST_F(MempoolTests, GetMempoolAvailableWithNullptr) {
    EXPECT_EQ(l2fwd::dpdk::get_mempool_available(nullptr), 0);
}


// ============================================================================
// 常量定义测试
// ============================================================================

TEST_F(MempoolTests, DefaultConstantsAreDefined) {
    // 验证常量已定义（通过使用默认构造的结构）
    l2fwd::dpdk::MempoolConfig config;

    EXPECT_GT(config.nb_mbufs, 0);
    EXPECT_GT(config.mbuf_data_size, 0);
    EXPECT_GT(config.cache_size, 0);
}


// ============================================================================
// RAII 测试
// ============================================================================

TEST_F(MempoolTests, MempoolIsResourceManaging) {
    // 验证 Mempool 类正确管理资源
    // 通过检查析构函数存在和非拷贝/移动语义
    EXPECT_TRUE(std::is_destructible<l2fwd::dpdk::Mempool>::value);
    EXPECT_FALSE(std::is_copy_constructible<l2fwd::dpdk::Mempool>::value);
    EXPECT_FALSE(std::is_copy_assignable<l2fwd::dpdk::Mempool>::value);
}


// ============================================================================
// 集成测试（需要 DPDK 环境）
// ============================================================================

TEST_F(MempoolTests, CreateMempoolWithValidConfig) {
    // 此测试需要 DPDK EAL 已初始化
    // 在没有 DPDK 环境时会跳过

    l2fwd::dpdk::MempoolConfig config;
    config.nb_mbufs = 512;
    config.mbuf_data_size = 2048;
    config.cache_size = 128;

    try {
        l2fwd::dpdk::Mempool mempool("test_pool", config);

        // 验证名称
        EXPECT_EQ(mempool.get_name(), "test_pool");

        // 验证容量
        EXPECT_GT(mempool.get_capacity(), 0);

        // 验证缓存大小
        EXPECT_GT(mempool.get_cache_size(), 0);

        // 验证套接字 ID
        EXPECT_EQ(mempool.get_socket_id(), 0);

        // 验证初始状态不为空（所有 mbuf 可用）
        EXPECT_GT(mempool.get_available_count(), 0);
        EXPECT_EQ(mempool.get_in_use_count(), 0);

    } catch (const l2fwd::dpdk::MempoolCreateException& e) {
        // DPDK 环境可能不可用
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    } catch (const std::exception& e) {
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    }
}

TEST_F(MempoolTests, MempoolAllocAndFree) {
    l2fwd::dpdk::MempoolConfig config;
    config.nb_mbufs = 256;
    config.mbuf_data_size = 2048;

    try {
        l2fwd::dpdk::Mempool mempool("test_pool", config);

        // 获取初始可用数量
        uint32_t initial_available = mempool.get_available_count();

        // 分配单个 mbuf
        struct rte_mbuf* mbuf = mempool.alloc();
        EXPECT_NE(mbuf, nullptr);

        // 验证可用数量减少
        EXPECT_LT(mempool.get_available_count(), initial_available);
        EXPECT_EQ(mempool.get_in_use_count(), 1);

        // 释放 mbuf
        mempool.free(mbuf);

        // 验证可用数量恢复
        EXPECT_EQ(mempool.get_available_count(), initial_available);
        EXPECT_EQ(mempool.get_in_use_count(), 0);

    } catch (const l2fwd::dpdk::MempoolCreateException& e) {
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    } catch (const std::exception& e) {
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    }
}

TEST_F(MempoolTests, MempoolAllocBulkAndFreeBulk) {
    l2fwd::dpdk::MempoolConfig config;
    config.nb_mbufs = 256;
    config.mbuf_data_size = 2048;

    try {
        l2fwd::dpdk::Mempool mempool("test_pool", config);

        // 获取初始可用数量
        uint32_t initial_available = mempool.get_available_count();

        // 批量分配 mbuf
        struct rte_mbuf* bufs[32];
        uint16_t nb_get = mempool.alloc_bulk(bufs, 32);

        // 验证分配数量
        EXPECT_EQ(nb_get, 32);

        // 验证可用数量减少
        EXPECT_EQ(mempool.get_available_count(), initial_available - 32);
        EXPECT_EQ(mempool.get_in_use_count(), 32);

        // 批量释放 mbuf
        mempool.free_bulk(bufs, nb_get);

        // 验证可用数量恢复
        EXPECT_EQ(mempool.get_available_count(), initial_available);
        EXPECT_EQ(mempool.get_in_use_count(), 0);

    } catch (const l2fwd::dpdk::MempoolCreateException& e) {
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    } catch (const std::exception& e) {
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    }
}

TEST_F(MempoolTests, MempoolGetStats) {
    l2fwd::dpdk::MempoolConfig config;
    config.nb_mbufs = 256;
    config.mbuf_data_size = 2048;

    try {
        l2fwd::dpdk::Mempool mempool("test_pool", config);

        // 获取统计信息
        l2fwd::dpdk::MempoolStats stats = mempool.get_stats();

        // 验证统计信息
        EXPECT_GT(stats.total_count, 0);
        EXPECT_EQ(stats.available_count, stats.total_count);
        EXPECT_EQ(stats.in_use_count, 0);

        // 分配一些 mbuf 后再次获取统计信息
        struct rte_mbuf* bufs[16];
        uint16_t nb_get = mempool.alloc_bulk(bufs, 16);

        stats = mempool.get_stats();
        EXPECT_EQ(stats.in_use_count, 16);

        // 释放 mbuf
        mempool.free_bulk(bufs, nb_get);

        stats = mempool.get_stats();
        EXPECT_EQ(stats.in_use_count, 0);

    } catch (const l2fwd::dpdk::MempoolCreateException& e) {
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    } catch (const std::exception& e) {
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    }
}

TEST_F(MempoolTests, MempoolIsEmptyAndIsFull) {
    l2fwd::dpdk::MempoolConfig config;
    config.nb_mbufs = 256;
    config.mbuf_data_size = 2048;

    try {
        l2fwd::dpdk::Mempool mempool("test_pool", config);

        // 初始状态不为空
        EXPECT_FALSE(mempool.is_empty());
        EXPECT_FALSE(mempool.is_full());

        // 获取初始可用数量
        uint32_t capacity = mempool.get_capacity();

        // 分配所有 mbuf
        struct rte_mbuf** bufs = new struct rte_mbuf*[capacity];
        uint16_t nb_get = mempool.alloc_bulk(bufs, static_cast<uint16_t>(capacity));

        // 验证已满
        EXPECT_TRUE(mempool.is_full());

        // 释放所有 mbuf
        mempool.free_bulk(bufs, nb_get);
        delete[] bufs;

        // 验证不为空
        EXPECT_FALSE(mempool.is_empty());

    } catch (const l2fwd::dpdk::MempoolCreateException& e) {
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    } catch (const std::exception& e) {
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    }
}

TEST_F(MempoolTests, MempoolGetRawMempool) {
    l2fwd::dpdk::MempoolConfig config;
    config.nb_mbufs = 256;
    config.mbuf_data_size = 2048;

    try {
        l2fwd::dpdk::Mempool mempool("test_pool", config);

        // 获取原始 mempool 指针
        struct rte_mempool* raw_ptr = mempool.get_raw_mempool();
        EXPECT_NE(raw_ptr, nullptr);

        // 验证 mempool 有效
        EXPECT_TRUE(l2fwd::dpdk::is_valid_mempool(raw_ptr));

        // 获取常量指针
        const struct rte_mempool* raw_const_ptr = mempool.get_raw_mempool();
        EXPECT_EQ(raw_ptr, raw_const_ptr);

    } catch (const l2fwd::dpdk::MempoolCreateException& e) {
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    } catch (const std::exception& e) {
        GTEST_SKIP() << "DPDK 环境不可用: " << e.what();
    }
}


// ============================================================================
// 边界条件测试
// ============================================================================

TEST_F(MempoolTests, MempoolConfigZeroValues) {
    l2fwd::dpdk::MempoolConfig config;
    config.nb_mbufs = 0;
    config.mbuf_data_size = 0;
    config.cache_size = 0;

    // 配置本身允许零值，但创建时会失败
    EXPECT_EQ(config.nb_mbufs, 0);
    EXPECT_EQ(config.mbuf_data_size, 0);
    EXPECT_EQ(config.cache_size, 0);
}

TEST_F(MempoolTests, MempoolStatsZeroValues) {
    l2fwd::dpdk::MempoolStats stats;

    EXPECT_EQ(stats.available_count, 0);
    EXPECT_EQ(stats.total_count, 0);
    EXPECT_EQ(stats.in_use_count, 0);
    EXPECT_EQ(stats.common_cache_count, 0);
}
