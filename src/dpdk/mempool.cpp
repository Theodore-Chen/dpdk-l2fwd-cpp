#include "dpdk/mempool.hpp"

#include <cstdio>
#include <cstring>


namespace l2fwd {
namespace dpdk {


// ============================================================================
// 辅助函数
// ============================================================================

namespace {
    /// @brief 生成内存池名称
    /// @param base_name 基础名称
    /// @param unique_id 唯一 ID
    /// @return 格式化的名称
    std::string make_pool_name(const std::string& base_name, uint32_t unique_id) {
        char name[MEMPOOL_NAME_MAX_LEN];
        int ret = snprintf(name, sizeof(name), "%s_%u",
                          base_name.c_str(), unique_id);
        if (ret < 0 || static_cast<std::size_t>(ret) >= sizeof(name)) {
            // 名称过长，使用简化版本
            snprintf(name, sizeof(name), "mp_%u", unique_id);
        }
        return std::string(name);
    }

    /// @brief 检查内存池是否有效
    /// @param mempool 内存池指针
    /// @return true 有效，false 无效
    bool is_mempool_valid(const struct rte_mempool* mempool) {
        if (mempool == nullptr) {
            return false;
        }

        // 检查名称和大小
        if (mempool->size == 0) {
            return false;
        }

        // 检查 ops_index 是否有效
        if (mempool->ops_index < 0) {
            return false;
        }

        return true;
    }
} // namespace


// ============================================================================
// 构造函数和析构函数实现
// ============================================================================

Mempool::Mempool(const std::string& name, const MempoolConfig& config)
    : mempool_(nullptr),
      name_(name),
      config_(config),
      released_(false) {
    // 生成唯一名称
    static uint32_t pool_id = 0;
    std::string pool_name = make_pool_name(name, pool_id++);

    // 创建内存池
    mempool_ = rte_pktmbuf_pool_create_by_ops(
        pool_name.c_str(),
        config_.nb_mbufs,
        config_.cache_size,
        config_.private_data_size,
        config_.mbuf_data_size,
        static_cast<int>(config_.socket_id),
        "ring_mp_mc"
    );

    if (mempool_ == nullptr) {
        throw MempoolCreateException(
            "创建内存池 '" + name_ + "' 失败" +
            " (nb_mbufs: " + std::to_string(config_.nb_mbufs) +
            ", mbuf_data_size: " + std::to_string(config_.mbuf_data_size) +
            ", cache_size: " + std::to_string(config_.cache_size) +
            ", socket_id: " + std::to_string(config_.socket_id) + ")"
        );
    }
}


Mempool::~Mempool() {
    if (!released_ && mempool_ != nullptr) {
        // 释放内存池
        rte_mempool_free(mempool_);
        released_ = true;
    }
}


// ============================================================================
// mbuf 获取/释放操作实现
// ============================================================================

struct rte_mbuf* Mempool::alloc() {
    if (released_) {
        return nullptr;
    }

    struct rte_mbuf* mbuf = nullptr;
    int ret = rte_mempool_get(mempool_, reinterpret_cast<void**>(&mbuf));

    if (ret != 0) {
        return nullptr;
    }

    return mbuf;
}


uint16_t Mempool::alloc_bulk(struct rte_mbuf** bufs, uint16_t count) {
    if (released_) {
        return 0;
    }

    if (bufs == nullptr || count == 0) {
        return 0;
    }

    int ret = rte_pktmbuf_alloc_bulk(mempool_, bufs, count);

    if (ret != 0) {
        return 0;
    }

    return count;
}


void Mempool::free(struct rte_mbuf* mbuf) {
    if (released_) {
        return;
    }

    if (mbuf != nullptr) {
        rte_pktmbuf_free(mbuf);
    }
}


void Mempool::free_bulk(struct rte_mbuf** bufs, uint16_t count) {
    if (released_) {
        return;
    }

    if (bufs == nullptr || count == 0) {
        return;
    }

    for (uint16_t i = 0; i < count; ++i) {
        if (bufs[i] != nullptr) {
            rte_pktmbuf_free(bufs[i]);
            bufs[i] = nullptr;
        }
    }
}


// ============================================================================
// 信息查询实现
// ============================================================================

std::string Mempool::get_name() const {
    return name_;
}


struct rte_mempool* Mempool::get_raw_mempool() {
    return mempool_;
}


const struct rte_mempool* Mempool::get_raw_mempool() const {
    return mempool_;
}


uint32_t Mempool::get_capacity() const {
    if (!is_mempool_valid(mempool_)) {
        return 0;
    }

    return mempool_->size;
}


uint32_t Mempool::get_size() const {
    if (!is_mempool_valid(mempool_)) {
        return 0;
    }

    return mempool_->size;
}


uint32_t Mempool::get_cache_size() const {
    if (!is_mempool_valid(mempool_)) {
        return 0;
    }

    return mempool_->cache_size;
}


uint32_t Mempool::get_socket_id() const {
    if (!is_mempool_valid(mempool_)) {
        return 0;
    }

    return static_cast<uint32_t>(mempool_->socket_id);
}


bool Mempool::is_empty() const {
    if (!is_mempool_valid(mempool_)) {
        return true;
    }

    return rte_mempool_in_use_count(mempool_) == 0;
}


bool Mempool::is_full() const {
    if (!is_mempool_valid(mempool_)) {
        return false;
    }

    return rte_mempool_avail_count(mempool_) == 0;
}


// ============================================================================
// 统计信息实现
// ============================================================================

MempoolStats Mempool::get_stats() const {
    MempoolStats stats;

    if (!is_mempool_valid(mempool_)) {
        return stats;
    }

    stats.available_count = rte_mempool_avail_count(mempool_);
    stats.total_count = mempool_->size;
    stats.in_use_count = rte_mempool_in_use_count(mempool_);
    stats.common_cache_count = mempool_->cache_size;

    return stats;
}


uint32_t Mempool::get_available_count() const {
    if (!is_mempool_valid(mempool_)) {
        return 0;
    }

    return rte_mempool_avail_count(mempool_);
}


uint32_t Mempool::get_in_use_count() const {
    if (!is_mempool_valid(mempool_)) {
        return 0;
    }

    return rte_mempool_in_use_count(mempool_);
}


// ============================================================================
// 工具函数实现
// ============================================================================

bool is_valid_mempool(const struct rte_mempool* mempool) {
    if (mempool == nullptr) {
        return false;
    }

    // 检查大小和 ops_index
    if (mempool->size == 0) {
        return false;
    }

    if (mempool->ops_index < 0) {
        return false;
    }

    return true;
}


uint32_t get_mempool_capacity(const struct rte_mempool* mempool) {
    if (!is_valid_mempool(mempool)) {
        return 0;
    }

    return mempool->size;
}


uint32_t get_mempool_available(const struct rte_mempool* mempool) {
    if (!is_valid_mempool(mempool)) {
        return 0;
    }

    return rte_mempool_avail_count(mempool);
}


} // namespace dpdk
} // namespace l2fwd
