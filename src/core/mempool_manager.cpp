#include "core/mempool_manager.hpp"

#include <cstdio>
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
      name_(name) {
    // 生成唯一名称
    static uint32_t pool_id = 0;
    std::string pool_name = make_pool_name(name, pool_id++);

    // 创建内存池
    mempool_ = rte_pktmbuf_pool_create_by_ops(
        pool_name.c_str(),
        config.nb_mbufs,
        config.cache_size,
        0,  // private_data_size
        config.mbuf_data_size,
        static_cast<int>(config.socket_id),
        "ring_mp_mc"
    );

    // 创建失败时终止程序（参数应在调用前验证）
    if (mempool_ == nullptr) {
        // 记录错误后终止
        std::fprintf(stderr,
            "创建内存池 '%s' 失败 "
            "(nb_mbufs: %u, mbuf_data_size: %u, cache_size: %u, socket_id: %u)\n",
            name_.c_str(),
            config.nb_mbufs,
            config.mbuf_data_size,
            config.cache_size,
            config.socket_id
        );
        std::terminate();
    }
}


Mempool::~Mempool() {
    if (mempool_ != nullptr) {
        // 释放内存池
        rte_mempool_free(mempool_);
        mempool_ = nullptr;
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
      next_mempool_id_(0) {
    // 端口映射默认为空字符串
    port_to_mempool_.fill("");
}


MempoolManager::~MempoolManager() {
    destroy_all();
}


// ----------------------------------------------------------------------------
// 内存池创建和销毁
// ----------------------------------------------------------------------------

common::result<std::string, MempoolError> MempoolManager::create_mempool(
    const std::string& name,
    const MempoolConfig& config) {
    // 验证名称
    if (!validate_name(name)) {
        return common::err<std::string>(MempoolError::invalid_name);
    }

    // 检查是否已存在
    if (has_mempool(name)) {
        return common::err<std::string>(MempoolError::already_exists);
    }

    // 验证配置
    if (!validate_config(config)) {
        return common::err<std::string>(MempoolError::invalid_config);
    }

    // 创建内存池（参数已验证，失败时终止）
    std::unique_ptr<Mempool> mempool(new Mempool(name, config));
    mempools_[name] = std::move(mempool);

    return common::ok<std::string, MempoolError>(name);
}


common::result<std::string, MempoolError> MempoolManager::create_mempool(
    const MempoolConfig& config) {
    // 验证配置
    if (!validate_config(config)) {
        return common::err<std::string>(MempoolError::invalid_config);
    }

    // 生成唯一名称
    std::string name = generate_unique_name();

    // 创建内存池
    return create_mempool(name, config);
}


common::result<void, MempoolError> MempoolManager::destroy_mempool(
    const std::string& name) {
    // 检查是否存在
    if (!has_mempool(name)) {
        return common::err<void, MempoolError>(MempoolError::not_found);
    }

    // 解绑所有使用此内存池的端口
    for (std::size_t i = 0; i < common::MAX_PORTS; ++i) {
        if (port_to_mempool_[i] == name) {
            port_to_mempool_[i] = "";
        }
    }

    // 删除内存池
    mempools_.erase(name);

    return common::ok<MempoolError>();
}


void MempoolManager::destroy_all() {
    // 清空所有映射
    port_to_mempool_.fill("");
    mempools_.clear();
    next_mempool_id_ = 0;
}


// ----------------------------------------------------------------------------
// 端口绑定管理
// ----------------------------------------------------------------------------

common::result<void, MempoolError> MempoolManager::bind_port(
    common::port_id port_id,
    const std::string& mempool_name) {
    // 检查端口 ID 是否有效
    if (!is_valid_port_id(port_id)) {
        return common::err<void, MempoolError>(MempoolError::invalid_port_id);
    }

    // 检查内存池是否存在
    if (!has_mempool(mempool_name)) {
        return common::err<void, MempoolError>(MempoolError::mempool_not_found);
    }

    std::size_t port_idx = static_cast<std::size_t>(port_id);

    // 检查端口是否已绑定到其他内存池
    if (!port_to_mempool_[port_idx].empty() &&
        port_to_mempool_[port_idx] != mempool_name) {
        return common::err<void, MempoolError>(MempoolError::port_already_bound);
    }

    // 绑定端口（如果尚未绑定）
    if (port_to_mempool_[port_idx].empty()) {
        port_to_mempool_[port_idx] = mempool_name;
    }

    return common::ok<MempoolError>();
}


void MempoolManager::unbind_port(common::port_id port_id) {
    // 检查端口 ID 是否有效
    if (!is_valid_port_id(port_id)) {
        return;
    }

    port_to_mempool_[static_cast<std::size_t>(port_id)] = "";
}


Mempool* MempoolManager::get_port_mempool(common::port_id port_id) {
    if (!is_valid_port_id(port_id)) {
        return nullptr;
    }

    const std::string& mempool_name = port_to_mempool_[static_cast<std::size_t>(port_id)];
    if (mempool_name.empty()) {
        return nullptr;
    }

    return get_mempool(mempool_name);
}


const Mempool* MempoolManager::get_port_mempool(common::port_id port_id) const {
    if (!is_valid_port_id(port_id)) {
        return nullptr;
    }

    const std::string& mempool_name = port_to_mempool_[static_cast<std::size_t>(port_id)];
    if (mempool_name.empty()) {
        return nullptr;
    }

    return get_mempool(mempool_name);
}


bool MempoolManager::is_port_bound(common::port_id port_id) const {
    if (!is_valid_port_id(port_id)) {
        return false;
    }

    return !port_to_mempool_[static_cast<std::size_t>(port_id)].empty();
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


// ----------------------------------------------------------------------------
// 配置验证
// ----------------------------------------------------------------------------

bool MempoolManager::validate_config(const MempoolConfig& config) {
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


bool MempoolManager::is_valid_port_id(common::port_id port_id) {
    return port_id < common::MAX_PORTS;
}


} // namespace core
} // namespace l2fwd
