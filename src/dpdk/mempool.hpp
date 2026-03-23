#ifndef L2FWD_DPDK_MEMPOOL_HPP
#define L2FWD_DPDK_MEMPOOL_HPP


#include <cstdint>
#include <stdexcept>
#include <string>

#include "common/types.hpp"

// DPDK mempool 头文件
extern "C" {
#include <rte_mempool.h>
#include <rte_mbuf.h>
}


namespace l2fwd {
namespace dpdk {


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
} // namespace


// ============================================================================
// 异常类型定义
// ============================================================================

/// @brief Mempool 异常基类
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


/// @brief 内存池无效异常
class MempoolInvalidException : public MempoolException {
public:
    explicit MempoolInvalidException(const std::string& msg)
        : MempoolException(msg) {}
};


/// @brief 获取 mbuf 失败异常
class MempoolGetException : public MempoolException {
public:
    explicit MempoolGetException(const std::string& msg)
        : MempoolException(msg) {};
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
///
/// 使用示例：
/// @code
/// // 创建内存池配置
/// l2fwd::dpdk::MempoolConfig config;
/// config.nb_mbufs = 2048;
/// config.mbuf_data_size = 2048;
///
/// // 创建内存池
/// l2fwd::dpdk::Mempool mempool("mbuf_pool", config);
///
/// // 获取单个 mbuf
/// struct rte_mbuf* mbuf = mempool.alloc();
///
/// // 批量获取 mbuf
/// struct rte_mbuf* bufs[32];
/// uint16_t nb_get = mempool.alloc_bulk(bufs, 32);
///
/// // 释放单个 mbuf
/// mempool.free(mbuf);
///
/// // 批量释放 mbuf
/// mempool.free_bulk(bufs, nb_get);
///
/// // 获取统计信息
/// l2fwd::dpdk::MempoolStats stats = mempool.get_stats();
/// @endcode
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


} // namespace dpdk
} // namespace l2fwd


#endif // L2FWD_DPDK_MEMPOOL_HPP
