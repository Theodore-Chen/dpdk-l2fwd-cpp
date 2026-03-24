#ifndef L2FWD_CORE_MEMPOOL_MANAGER_HPP
#define L2FWD_CORE_MEMPOOL_MANAGER_HPP


#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "common/types.hpp"
#include "common/constants.hpp"

// DPDK mempool 头文件
extern "C" {
#include <rte_mempool.h>
#include <rte_mbuf.h>
}


// 取消 DPDK 宏定义，避免与 common::SOCKET_ID_ANY 常量冲突
#ifdef SOCKET_ID_ANY
#undef SOCKET_ID_ANY
#endif


namespace l2fwd {
namespace core {


// ============================================================================
// 常量定义
// ============================================================================

namespace {
    /// @brief 默认 mbuf 数量
    constexpr uint32_t DEFAULT_NB_MBUFS = 2048;

    /// @brief 默认 mbuf 数据区大小
    constexpr uint32_t DEFAULT_MBUF_DATA_SIZE = RTE_MBUF_DEFAULT_BUF_SIZE;

    /// @brief 默认缓存大小
    constexpr uint32_t DEFAULT_CACHE_SIZE = 256;

    /// @brief 内存池名称最大长度
    constexpr std::size_t MEMPOOL_NAME_MAX_LEN = 32;

    /// @brief 默认套接字 ID
    constexpr uint32_t DEFAULT_SOCKET_ID = 0;

    /// @brief 私有数据大小
    constexpr uint32_t PRIVATE_DATA_SIZE = 0;

    /// @brief 默认内存池名称前缀
    constexpr const char* DEFAULT_MEMPOOL_NAME_PREFIX = "mempool";

    /// @brief 最大内存池数量
    constexpr uint16_t MAX_MEMPOOLS = 64;

    /// @brief 最小 mbuf 数量
    constexpr uint32_t MIN_NB_MBUFS = 128;

    /// @brief 最大 mbuf 数量
    constexpr uint32_t MAX_NB_MBUFS = 1024 * 1024;

    /// @brief 最小缓存大小
    constexpr uint32_t MIN_CACHE_SIZE = 0;

    /// @brief 最大缓存大小
    constexpr uint32_t MAX_CACHE_SIZE = 512;
} // namespace


// ============================================================================
// 异常类型定义
// ============================================================================

/// @brief 内存池异常基类
class MempoolException : public std::runtime_error {
public:
    explicit MempoolException(const std::string& msg)
        : std::runtime_error(msg) {}
};


/// @brief 内存池创建失败异常
class MempoolCreateException : public MempoolException {
public:
    explicit MempoolCreateException(const std::string& msg)
        : MempoolException(msg) {}
};


/// @brief 内存池管理器异常基类
class MempoolManagerException : public std::runtime_error {
public:
    explicit MempoolManagerException(const std::string& msg)
        : std::runtime_error(msg) {}
};


/// @brief 内存池管理器创建失败异常
class MempoolManagerCreateException : public MempoolManagerException {
public:
    explicit MempoolManagerCreateException(const std::string& msg)
        : MempoolManagerException(msg) {}
};


/// @brief 内存池已存在异常
class MempoolExistsException : public MempoolManagerException {
public:
    explicit MempoolExistsException(const std::string& msg)
        : MempoolManagerException(msg) {}
};


/// @brief 内存池不存在异常
class MempoolNotFoundException : public MempoolManagerException {
public:
    explicit MempoolNotFoundException(const std::string& msg)
        : MempoolManagerException(msg) {}
};


/// @brief 内存池配置无效异常
class MempoolConfigInvalidException : public MempoolManagerException {
public:
    explicit MempoolConfigInvalidException(const std::string& msg)
        : MempoolManagerException(msg) {}
};


/// @brief 端口已绑定异常
class PortAlreadyBoundException : public MempoolManagerException {
public:
    explicit PortAlreadyBoundException(const std::string& msg)
        : MempoolManagerException(msg) {}
};


// ============================================================================
// 内存池配置结构
// ============================================================================

/// @brief 内存池配置
struct MempoolConfig {
    /// @brief mbuf 数量
    uint32_t nb_mbufs;

    /// @brief mbuf 数据区大小
    uint32_t mbuf_data_size;

    /// @brief 缓存大小
    uint32_t cache_size;

    /// @brief 套接字 ID
    uint32_t socket_id;

    /// @brief 私有数据大小
    uint16_t private_data_size;

    /// @brief 默认构造函数
    MempoolConfig()
        : nb_mbufs(DEFAULT_NB_MBUFS),
          mbuf_data_size(DEFAULT_MBUF_DATA_SIZE),
          cache_size(DEFAULT_CACHE_SIZE),
          socket_id(DEFAULT_SOCKET_ID),
          private_data_size(PRIVATE_DATA_SIZE) {}
};


// ============================================================================
// 内存池统计结构
// ============================================================================

/// @brief 内存池统计信息
struct MempoolStats {
    /// @brief 池中可用对象数量
    uint32_t available_count;

    /// @brief 池中对象总数
    uint32_t total_count;

    /// @brief 池中已用对象数量
    uint32_t in_use_count;

    /// @brief 缓存中可用对象数量
    uint32_t common_cache_count;

    /// @brief 默认构造函数
    MempoolStats()
        : available_count(0),
          total_count(0),
          in_use_count(0),
          common_cache_count(0) {}
};


// ============================================================================
// Mempool 类
// ============================================================================

/// @brief DPDK 内存池封装类
///
/// 功能：
/// - 封装 DPDK mempool API
/// - 提供类型安全的内存池创建接口
/// - 提供获取/释放 mbuf 接口
/// - 支持内存池统计信息查询
/// - RAII 风格自动管理资源
class Mempool {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 构造函数
    /// @param name 内存池名称
    /// @param config 内存池配置
    /// @throws MempoolCreateException 创建失败
    Mempool(const std::string& name, const MempoolConfig& config);

    /// @brief 禁止拷贝
    Mempool(const Mempool&) = delete;

    /// @brief 禁止拷贝赋值
    Mempool& operator=(const Mempool&) = delete;

    /// @brief 禁止移动
    Mempool(Mempool&&) = delete;

    /// @brief 禁止移动赋值
    Mempool& operator=(Mempool&&) = delete;

    /// @brief 析构函数
    /// 自动释放内存池
    ~Mempool();


    // ========================================================================
    // mbuf 获取/释放操作
    // ========================================================================

    /// @brief 获取单个 mbuf
    /// @return mbuf 指针，失败返回 nullptr
    struct rte_mbuf* alloc();

    /// @brief 批量获取 mbuf
    /// @param bufs 输出的 mbuf 数组
    /// @param count 要获取的数量
    /// @return 实际获取的数量
    uint16_t alloc_bulk(struct rte_mbuf** bufs, uint16_t count);

    /// @brief 释放单个 mbuf
    /// @param mbuf 要释放的 mbuf
    void free(struct rte_mbuf* mbuf);

    /// @brief 批量释放 mbuf
    /// @param bufs 要释放的 mbuf 数组
    /// @param count 要释放的数量
    void free_bulk(struct rte_mbuf** bufs, uint16_t count);


    // ========================================================================
    // 信息查询
    // ========================================================================

    /// @brief 获取内存池名称
    /// @return 内存池名称
    std::string get_name() const;

    /// @brief 获取 DPDK 内存池指针
    /// @return DPDK 内存池指针
    struct rte_mempool* get_raw_mempool();

    /// @brief 获取 DPDK 内存池指针（常量）
    /// @return DPDK 内存池指针
    const struct rte_mempool* get_raw_mempool() const;

    /// @brief 获取内存池容量
    /// @return 内存池容量
    uint32_t get_capacity() const;

    /// @brief 获取内存池大小
    /// @return 内存池大小
    uint32_t get_size() const;

    /// @brief 获取缓存大小
    /// @return 缓存大小
    uint32_t get_cache_size() const;

    /// @brief 获取套接字 ID
    /// @return 套接字 ID
    uint32_t get_socket_id() const;

    /// @brief 检查内存池是否为空
    /// @return true 为空，false 不为空
    bool is_empty() const;

    /// @brief 检查内存池是否已满
    /// @return true 已满，false 未满
    bool is_full() const;


    // ========================================================================
    // 统计信息
    // ========================================================================

    /// @brief 获取内存池统计信息
    /// @return 统计信息
    MempoolStats get_stats() const;

    /// @brief 获取可用对象数量
    /// @return 可用对象数量
    uint32_t get_available_count() const;

    /// @brief 获取已用对象数量
    /// @return 已用对象数量
    uint32_t get_in_use_count() const;


private:
    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief DPDK 内存池指针
    struct rte_mempool* mempool_;

    /// @brief 内存池名称
    std::string name_;

    /// @brief 内存池配置
    MempoolConfig config_;

    /// @brief 内存池是否已释放
    bool released_;
};


// ============================================================================
// Mempool 工具函数
// ============================================================================

/// @brief 检查内存池是否有效
/// @param mempool 内存池指针
/// @return true 有效，false 无效
bool is_valid_mempool(const struct rte_mempool* mempool);

/// @brief 获取内存池容量
/// @param mempool 内存池指针
/// @return 容量，无效时返回 0
uint32_t get_mempool_capacity(const struct rte_mempool* mempool);

/// @brief 获取内存池可用数量
/// @param mempool 内存池指针
/// @return 可用数量，无效时返回 0
uint32_t get_mempool_available(const struct rte_mempool* mempool);


// ============================================================================
// 内存池管理器配置结构
// ============================================================================

/// @brief 内存池管理器配置参数
struct MempoolManagerConfig {
    /// @brief mbuf 数量
    uint32_t nb_mbufs;

    /// @brief mbuf 数据区大小
    uint32_t mbuf_data_size;

    /// @brief 缓存大小
    uint32_t cache_size;

    /// @brief 套接字 ID
    uint32_t socket_id;

    /// @brief 默认构造函数
    MempoolManagerConfig()
        : nb_mbufs(common::MBUF_POOL_SIZE),
          mbuf_data_size(common::DEFAULT_MBUF_SIZE),
          cache_size(common::MBUF_CACHE_SIZE),
          socket_id(common::SOCKET_ID_ANY) {}
};


/// @brief 内存池状态信息
struct MempoolPoolStatus {
    /// @brief 内存池名称
    std::string name;

    /// @brief 内存池是否有效
    bool valid;

    /// @brief 内存池容量
    uint32_t capacity;

    /// @brief 可用对象数量
    uint32_t available_count;

    /// @brief 已用对象数量
    uint32_t in_use_count;

    /// @brief 缓存大小
    uint32_t cache_size;

    /// @brief 套接字 ID
    uint32_t socket_id;

    /// @brief 绑定的端口数量
    uint16_t bound_port_count;

    /// @brief 默认构造函数
    MempoolPoolStatus()
        : name(""),
          valid(false),
          capacity(0),
          available_count(0),
          in_use_count(0),
          cache_size(0),
          socket_id(0),
          bound_port_count(0) {}
};


/// @brief 内存池使用统计
struct MempoolUsageStats {
    /// @brief 总内存池数量
    uint16_t total_pools;

    /// @brief 有效内存池数量
    uint16_t valid_pools;

    /// @brief 总容量（所有池的对象总数）
    uint64_t total_capacity;

    /// @brief 总可用对象数量
    uint64_t total_available;

    /// @brief 总已用对象数量
    uint64_t total_in_use;

    /// @brief 绑定端口的总数量
    uint16_t total_bound_ports;

    /// @brief 默认构造函数
    MempoolUsageStats()
        : total_pools(0),
          valid_pools(0),
          total_capacity(0),
          total_available(0),
          total_in_use(0),
          total_bound_ports(0) {}
};


// ============================================================================
// MempoolManager 类
// ============================================================================

/// @brief 内存池管理器类
///
/// 功能：
/// - 管理多个内存池的创建和销毁
/// - 支持多端口共享内存池
/// - 提供内存池配置验证
/// - 提供内存使用统计接口
/// - 管理端口与内存池的绑定关系
///
/// 使用示例：
/// @code
/// // 创建内存池管理器
/// l2fwd::core::MempoolManager pool_manager;
///
/// // 创建共享内存池
/// l2fwd::core::MempoolManagerConfig config;
/// config.nb_mbufs = 8192;
/// std::string pool_name = pool_manager.create_mempool("shared_pool", config);
///
/// // 绑定端口到内存池
/// pool_manager.bind_port(0, "shared_pool");
/// pool_manager.bind_port(1, "shared_pool");
///
/// // 获取内存池
/// l2fwd::core::Mempool* pool = pool_manager.get_mempool("shared_pool");
///
/// // 获取统计信息
/// l2fwd::core::MempoolUsageStats stats = pool_manager.get_usage_stats();
///
/// // 获取端口对应的内存池
/// l2fwd::core::Mempool* port_pool = pool_manager.get_port_mempool(0);
/// @endcode
class MempoolManager {
public:
    // ========================================================================
    // 构造函数和析构函数
    // ========================================================================

    /// @brief 构造函数
    MempoolManager();

    /// @brief 禁止拷贝
    MempoolManager(const MempoolManager&) = delete;

    /// @brief 禁止拷贝赋值
    MempoolManager& operator=(const MempoolManager&) = delete;

    /// @brief 禁止移动
    MempoolManager(MempoolManager&&) = delete;

    /// @brief 禁止移动赋值
    MempoolManager& operator=(MempoolManager&&) = delete;

    /// @brief 析构函数
    ~MempoolManager();


    // ========================================================================
    // 内存池创建和销毁
    // ========================================================================

    /// @brief 创建内存池
    /// @param name 内存池名称
    /// @param config 内存池配置
    /// @return 实际创建的内存池名称
    /// @throws MempoolExistsException 内存池已存在
    /// @throws MempoolConfigInvalidException 配置无效
    /// @throws MempoolManagerCreateException 创建失败
    std::string create_mempool(const std::string& name,
                               const MempoolManagerConfig& config);

    /// @brief 创建内存池（自动生成名称）
    /// @param config 内存池配置
    /// @return 创建的内存池名称
    /// @throws MempoolManagerCreateException 创建失败
    /// @throws MempoolConfigInvalidException 配置无效
    std::string create_mempool(const MempoolManagerConfig& config);

    /// @brief 销毁指定内存池
    /// @param name 内存池名称
    /// @throws MempoolNotFoundException 内存池不存在
    void destroy_mempool(const std::string& name);

    /// @brief 销毁所有内存池
    void destroy_all();


    // ========================================================================
    // 端口绑定管理
    // ========================================================================

    /// @brief 绑定端口到内存池
    /// @param port_id 端口 ID
    /// @param mempool_name 内存池名称
    /// @throws MempoolNotFoundException 内存池不存在
    /// @throws PortAlreadyBoundException 端口已绑定到其他内存池
    void bind_port(common::port_id port_id, const std::string& mempool_name);

    /// @brief 解绑端口
    /// @param port_id 端口 ID
    void unbind_port(common::port_id port_id);

    /// @brief 获取端口绑定的内存池
    /// @param port_id 端口 ID
    /// @return 内存池指针，未绑定时返回 nullptr
    Mempool* get_port_mempool(common::port_id port_id);

    /// @brief 获取端口绑定的内存池（常量）
    /// @param port_id 端口 ID
    /// @return 内存池指针，未绑定时返回 nullptr
    const Mempool* get_port_mempool(common::port_id port_id) const;

    /// @brief 检查端口是否已绑定
    /// @param port_id 端口 ID
    /// @return true 已绑定，false 未绑定
    bool is_port_bound(common::port_id port_id) const;

    /// @brief 获取内存池绑定的端口数量
    /// @param mempool_name 内存池名称
    /// @return 端口数量，内存池不存在时返回 0
    uint16_t get_bound_port_count(const std::string& mempool_name) const;


    // ========================================================================
    // 内存池查询
    // ========================================================================

    /// @brief 获取指定名称的内存池
    /// @param name 内存池名称
    /// @return 内存池指针，不存在返回 nullptr
    Mempool* get_mempool(const std::string& name);

    /// @brief 获取指定名称的内存池（常量）
    /// @param name 内存池名称
    /// @return 内存池指针，不存在返回 nullptr
    const Mempool* get_mempool(const std::string& name) const;

    /// @brief 检查内存池是否存在
    /// @param name 内存池名称
    /// @return true 存在，false 不存在
    bool has_mempool(const std::string& name) const;

    /// @brief 获取内存池数量
    /// @return 内存池数量
    uint16_t get_mempool_count() const;

    /// @brief 获取所有内存池名称
    /// @return 内存池名称列表
    std::vector<std::string> get_mempool_names() const;


    // ========================================================================
    // 状态信息查询
    // ========================================================================

    /// @brief 获取内存池状态信息
    /// @param name 内存池名称
    /// @return 内存池状态信息
    /// @throws MempoolNotFoundException 内存池不存在
    MempoolPoolStatus get_pool_status(const std::string& name) const;

    /// @brief 获取使用统计信息
    /// @return 使用统计信息
    MempoolUsageStats get_usage_stats() const;

    /// @brief 获取内存池配置
    /// @param name 内存池名称
    /// @return 内存池配置
    /// @throws MempoolNotFoundException 内存池不存在
    MempoolConfig get_mempool_config(const std::string& name) const;


    // ========================================================================
    // 配置验证
    // ========================================================================

    /// @brief 验证内存池配置
    /// @param config 内存池配置
    /// @return true 有效，false 无效
    static bool validate_config(const MempoolManagerConfig& config);

    /// @brief 验证内存池名称
    /// @param name 内存池名称
    /// @return true 有效，false 无效
    static bool validate_name(const std::string& name);


    // ========================================================================
    // 内存池管理
    // ========================================================================

    /// @brief 清空所有内存池
    void clear();

    /// @brief 检查是否为空
    /// @return true 空，false 非空
    bool is_empty() const;


private:
    // ========================================================================
    // 内部辅助方法
    // ========================================================================

    /// @brief 生成唯一的内存池名称
    /// @return 唯一的内存池名称
    std::string generate_unique_name();

    /// @brief 检查端口 ID 是否有效
    /// @param port_id 端口 ID
    /// @return true 有效，false 无效
    bool is_valid_port_id(common::port_id port_id) const;

    /// @brief 获取端口绑定的内存池名称
    /// @param port_id 端口 ID
    /// @return 内存池名称，未绑定时返回空字符串
    std::string get_port_mempool_name(common::port_id port_id) const;


    // ========================================================================
    // 成员变量
    // ========================================================================

    /// @brief 内存池指针映射（名称 -> 内存池）
    std::map<std::string, std::unique_ptr<Mempool>> mempools_;

    /// @brief 端口到内存池的映射（端口 ID -> 内存池名称）
    std::array<std::string, common::MAX_PORTS> port_to_mempool_;

    /// @brief 内存池到端口集合的映射（内存池名称 -> 端口集合）
    std::map<std::string, std::set<common::port_id>> mempool_to_ports_;

    /// @brief 自动生成的名称计数器
    uint32_t name_counter_;

    /// @brief 下一个内存池 ID（用于自动生成名称）
    uint16_t next_mempool_id_;
};


} // namespace core
} // namespace l2fwd


#endif // L2FWD_CORE_MEMPOOL_MANAGER_HPP
