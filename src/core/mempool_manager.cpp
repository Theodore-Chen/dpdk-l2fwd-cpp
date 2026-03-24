#include "core/mempool_manager.hpp"

#include <cstdio>
#include <cstring>
#include <sstream>


namespace l2fwd {
namespace core {


// ============================================================================
// Mempool 类内部辅助函数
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
// Mempool 类实现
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
// Mempool 工具函数实现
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


// ============================================================================
// MempoolManager 类实现
// ============================================================================

// ----------------------------------------------------------------------------
// 构造函数和析构函数
// ----------------------------------------------------------------------------

MempoolManager::MempoolManager()
    : port_to_mempool_(),
      mempool_to_ports_(),
      name_counter_(0),
      next_mempool_id_(0) {
    // 初始化端口映射为空字符串
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        port_to_mempool_[i] = "";
    }
}


MempoolManager::~MempoolManager() {
    destroy_all();
}


// ----------------------------------------------------------------------------
// 内存池创建和销毁
// ----------------------------------------------------------------------------

std::string MempoolManager::create_mempool(const std::string& name,
                                           const MempoolManagerConfig& config) {
    // 验证名称
    if (!validate_name(name)) {
        throw MempoolConfigInvalidException(
            "Invalid mempool name: " + name
        );
    }

    // 检查是否已存在
    if (has_mempool(name)) {
        throw MempoolExistsException(
            "Mempool already exists: " + name
        );
    }

    // 验证配置
    if (!validate_config(config)) {
        throw MempoolConfigInvalidException(
            "Invalid mempool configuration"
        );
    }

    // 转换为 Mempool 配置
    MempoolConfig pool_config;
    pool_config.nb_mbufs = config.nb_mbufs;
    pool_config.mbuf_data_size = config.mbuf_data_size;
    pool_config.cache_size = config.cache_size;
    pool_config.socket_id = config.socket_id;
    pool_config.private_data_size = 0;

    // 创建内存池
    try {
        std::unique_ptr<Mempool> mempool(
            new Mempool(name, pool_config)
        );
        mempools_[name] = std::move(mempool);
    } catch (const MempoolCreateException& e) {
        throw MempoolManagerCreateException(
            "Failed to create mempool: " + std::string(e.what())
        );
    }

    // 初始化端口集合
    mempool_to_ports_[name] = std::set<common::port_id>();

    return name;
}


std::string MempoolManager::create_mempool(const MempoolManagerConfig& config) {
    // 验证配置
    if (!validate_config(config)) {
        throw MempoolConfigInvalidException(
            "Invalid mempool configuration"
        );
    }

    // 生成唯一名称
    std::string name = generate_unique_name();

    // 创建内存池
    return create_mempool(name, config);
}


void MempoolManager::destroy_mempool(const std::string& name) {
    // 检查是否存在
    if (!has_mempool(name)) {
        throw MempoolNotFoundException(
            "Mempool not found: " + name
        );
    }

    // 解绑所有端口
    const std::set<common::port_id>& ports = mempool_to_ports_[name];
    for (const auto& port_id : ports) {
        if (is_valid_port_id(port_id)) {
            port_to_mempool_[static_cast<std::size_t>(port_id)] = "";
        }
    }

    // 删除内存池到端口的映射
    mempool_to_ports_.erase(name);

    // 删除内存池
    mempools_.erase(name);
}


void MempoolManager::destroy_all() {
    // 清空所有映射
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        port_to_mempool_[i] = "";
    }

    mempool_to_ports_.clear();
    mempools_.clear();

    name_counter_ = 0;
    next_mempool_id_ = 0;
}


// ----------------------------------------------------------------------------
// 端口绑定管理
// ----------------------------------------------------------------------------

void MempoolManager::bind_port(common::port_id port_id,
                               const std::string& mempool_name) {
    // 检查端口 ID 是否有效
    if (!is_valid_port_id(port_id)) {
        throw MempoolManagerException(
            "Invalid port ID: " + std::to_string(port_id)
        );
    }

    // 检查内存池是否存在
    if (!has_mempool(mempool_name)) {
        throw MempoolNotFoundException(
            "Mempool not found: " + mempool_name
        );
    }

    std::size_t port_idx = static_cast<std::size_t>(port_id);

    // 检查端口是否已绑定到其他内存池
    if (!port_to_mempool_[port_idx].empty() &&
        port_to_mempool_[port_idx] != mempool_name) {
        throw PortAlreadyBoundException(
            "Port " + std::to_string(port_id) +
            " already bound to mempool: " + port_to_mempool_[port_idx]
        );
    }

    // 绑定端口（如果尚未绑定）
    if (port_to_mempool_[port_idx].empty()) {
        port_to_mempool_[port_idx] = mempool_name;
        mempool_to_ports_[mempool_name].insert(port_id);
    }
}


void MempoolManager::unbind_port(common::port_id port_id) {
    // 检查端口 ID 是否有效
    if (!is_valid_port_id(port_id)) {
        return;
    }

    std::size_t port_idx = static_cast<std::size_t>(port_id);
    const std::string& mempool_name = port_to_mempool_[port_idx];

    if (!mempool_name.empty()) {
        // 从内存池的端口集合中移除
        mempool_to_ports_[mempool_name].erase(port_id);
        port_to_mempool_[port_idx] = "";
    }
}


Mempool* MempoolManager::get_port_mempool(common::port_id port_id) {
    if (!is_valid_port_id(port_id)) {
        return nullptr;
    }

    std::string mempool_name = get_port_mempool_name(port_id);
    if (mempool_name.empty()) {
        return nullptr;
    }

    return get_mempool(mempool_name);
}


const Mempool* MempoolManager::get_port_mempool(common::port_id port_id) const {
    if (!is_valid_port_id(port_id)) {
        return nullptr;
    }

    std::string mempool_name = get_port_mempool_name(port_id);
    if (mempool_name.empty()) {
        return nullptr;
    }

    return get_mempool(mempool_name);
}


bool MempoolManager::is_port_bound(common::port_id port_id) const {
    if (!is_valid_port_id(port_id)) {
        return false;
    }

    return !get_port_mempool_name(port_id).empty();
}


uint16_t MempoolManager::get_bound_port_count(const std::string& mempool_name) const {
    auto it = mempool_to_ports_.find(mempool_name);
    if (it == mempool_to_ports_.end()) {
        return 0;
    }

    return static_cast<uint16_t>(it->second.size());
}


// ----------------------------------------------------------------------------
// 内存池查询
// ----------------------------------------------------------------------------

Mempool* MempoolManager::get_mempool(const std::string& name) {
    auto it = mempools_.find(name);
    if (it == mempools_.end()) {
        return nullptr;
    }
    return it->second.get();
}


const Mempool* MempoolManager::get_mempool(const std::string& name) const {
    auto it = mempools_.find(name);
    if (it == mempools_.end()) {
        return nullptr;
    }
    return it->second.get();
}


bool MempoolManager::has_mempool(const std::string& name) const {
    return mempools_.find(name) != mempools_.end();
}


uint16_t MempoolManager::get_mempool_count() const {
    return static_cast<uint16_t>(mempools_.size());
}


std::vector<std::string> MempoolManager::get_mempool_names() const {
    std::vector<std::string> names;
    names.reserve(mempools_.size());

    for (const auto& pair : mempools_) {
        names.push_back(pair.first);
    }

    return names;
}


// ----------------------------------------------------------------------------
// 状态信息查询
// ----------------------------------------------------------------------------

MempoolPoolStatus MempoolManager::get_pool_status(const std::string& name) const {
    // 检查是否存在
    if (!has_mempool(name)) {
        throw MempoolNotFoundException(
            "Mempool not found: " + name
        );
    }

    MempoolPoolStatus status;
    status.name = name;

    const Mempool* pool = get_mempool(name);
    if (pool != nullptr) {
        status.valid = true;
        status.capacity = pool->get_capacity();
        status.available_count = pool->get_available_count();
        status.in_use_count = pool->get_in_use_count();
        status.cache_size = pool->get_cache_size();
        status.socket_id = pool->get_socket_id();
    } else {
        status.valid = false;
    }

    status.bound_port_count = get_bound_port_count(name);

    return status;
}


MempoolUsageStats MempoolManager::get_usage_stats() const {
    MempoolUsageStats stats;

    stats.total_pools = static_cast<uint16_t>(mempools_.size());

    for (const auto& pair : mempools_) {
        const Mempool* pool = pair.second.get();

        if (pool != nullptr) {
            stats.valid_pools++;
            stats.total_capacity += pool->get_capacity();
            stats.total_available += pool->get_available_count();
            stats.total_in_use += pool->get_in_use_count();
        }
    }

    // 统计绑定的端口总数
    for (const auto& pair : mempool_to_ports_) {
        stats.total_bound_ports += static_cast<uint16_t>(pair.second.size());
    }

    return stats;
}


MempoolConfig MempoolManager::get_mempool_config(const std::string& name) const {
    // 检查是否存在
    if (!has_mempool(name)) {
        throw MempoolNotFoundException(
            "Mempool not found: " + name
        );
    }

    const Mempool* pool = get_mempool(name);
    if (pool == nullptr) {
        MempoolConfig config;
        return config;
    }

    // 从内存池获取配置（通过查询其属性）
    MempoolConfig config;
    config.nb_mbufs = pool->get_capacity();
    config.mbuf_data_size = common::DEFAULT_MBUF_SIZE;  // 默认值
    config.cache_size = pool->get_cache_size();
    config.socket_id = pool->get_socket_id();
    config.private_data_size = 0;

    return config;
}


// ----------------------------------------------------------------------------
// 配置验证
// ----------------------------------------------------------------------------

bool MempoolManager::validate_config(const MempoolManagerConfig& config) {
    // 检查 mbuf 数量
    if (config.nb_mbufs < MIN_NB_MBUFS || config.nb_mbufs > MAX_NB_MBUFS) {
        return false;
    }

    // 检查是否为 2 的幂次方（DPDK 要求）
    uint32_t nb_mbufs = config.nb_mbufs;
    if ((nb_mbufs & (nb_mbufs - 1)) != 0) {
        return false;
    }

    // 检查 mbuf 数据区大小
    if (config.mbuf_data_size == 0) {
        return false;
    }

    // 检查缓存大小
    if (config.cache_size < MIN_CACHE_SIZE || config.cache_size > MAX_CACHE_SIZE) {
        return false;
    }

    // 缓存大小不能超过 mbuf 数量的一半
    if (config.cache_size > config.nb_mbufs / 2) {
        return false;
    }

    return true;
}


bool MempoolManager::validate_name(const std::string& name) {
    // 检查名称是否为空
    if (name.empty()) {
        return false;
    }

    // 检查名称长度
    if (name.length() > MEMPOOL_NAME_MAX_LEN) {
        return false;
    }

    // 检查名称是否只包含有效字符（字母、数字、下划线）
    for (char c : name) {
        if (!((c >= 'a' && c <= 'z') ||
              (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') ||
              c == '_')) {
            return false;
        }
    }

    return true;
}


// ----------------------------------------------------------------------------
// 内存池管理
// ----------------------------------------------------------------------------

void MempoolManager::clear() {
    destroy_all();
}


bool MempoolManager::is_empty() const {
    return mempools_.empty();
}


// ----------------------------------------------------------------------------
// 内部辅助方法
// ----------------------------------------------------------------------------

std::string MempoolManager::generate_unique_name() {
    std::string name;

    do {
        std::ostringstream oss;
        oss << DEFAULT_MEMPOOL_NAME_PREFIX << "_" << next_mempool_id_;
        name = oss.str();
        ++next_mempool_id_;
    } while (has_mempool(name));

    return name;
}


bool MempoolManager::is_valid_port_id(common::port_id port_id) const {
    return port_id < common::MAX_PORTS;
}


std::string MempoolManager::get_port_mempool_name(common::port_id port_id) const {
    if (!is_valid_port_id(port_id)) {
        return "";
    }

    return port_to_mempool_[static_cast<std::size_t>(port_id)];
}


} // namespace core
} // namespace l2fwd
