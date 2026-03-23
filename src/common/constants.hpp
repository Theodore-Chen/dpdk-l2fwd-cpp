#ifndef L2FWD_COMMON_CONSTANTS_HPP
#define L2FWD_COMMON_CONSTANTS_HPP


#include <cstdint>
#include <cstddef>


namespace l2fwd {
namespace common {


// ============================================================================
// 端口相关常量
// ============================================================================

/// @brief 最大支持的以太网端口数量
/// DPDK 默认限制为 RTE_MAX_ETHPORTS
constexpr uint16_t MAX_PORTS = 32;


/// @brief 无效端口标识符
/// 用于表示未初始化或无效的端口
constexpr uint16_t INVALID_PORT_ID = 0xFFFF;


// ============================================================================
// 队列相关常量
// ============================================================================

/// @brief 每个 RX 端口的默认队列数量
constexpr uint16_t DEFAULT_RX_QUEUES = 1;


/// @brief 每个 TX 端口的默认队列数量
constexpr uint16_t DEFAULT_TX_QUEUES = 1;


/// @brief 每个 RX 端口的最大队列数量
constexpr uint16_t MAX_RX_QUEUES = 16;


/// @brief 每个 TX 端口的最大队列数量
constexpr uint16_t MAX_TX_QUEUES = 16;


/// @brief 无效队列标识符
/// 用于表示未初始化或无效的队列
constexpr uint16_t INVALID_QUEUE_ID = 0xFFFF;


/// @brief 每个 RX 队列的描述符数量
/// 必须是 2 的幂次方，介于 64~4096 之间
constexpr uint16_t RX_DESC_PER_QUEUE = 512;


/// @brief 每个 TX 队列的描述符数量
/// 必须是 2 的幂次方，介于 64~4096 之间
constexpr uint16_t TX_DESC_PER_QUEUE = 512;


// ============================================================================
// 数据包相关常量
// ============================================================================

/// @brief 默认 MBUF 大小
/// 包含头部空间，2MB 页面对齐优化
constexpr uint32_t DEFAULT_MBUF_SIZE = 2048;


/// @brief 每个 MBUF 的头部空间大小
/// 为协议头预留空间
constexpr uint32_t MBUF_HEADROOM = 128;


/// @brief 内存池中的 MBUF 数量
/// 根据端口数量、队列数量和描述符数量计算
/// 公式: ports * queues * descriptors + 缓冲
constexpr uint32_t MBUF_POOL_SIZE = 8192;


/// @brief MBUF 缓存大小
/// 每个 CPU 核心缓存的 MBUF 数量
constexpr uint32_t MBUF_CACHE_SIZE = 256;


// ============================================================================
// 逻辑核心相关常量
// ============================================================================

/// @brief 无效逻辑核心标识符
/// 用于表示未初始化或无效的核心
constexpr unsigned int INVALID_LCORE_ID = 0xFFFFFFFF;


/// @brief 主逻辑核心标识符
/// DPDK 主执行线程的核心 ID
constexpr unsigned int MASTER_LCORE_ID = 0;


// ============================================================================
// 定时器相关常量
// ============================================================================

/// @brief 统计信息刷新间隔（秒）
constexpr uint32_t STATS_REFRESH_INTERVAL = 10;


/// @brief 定时器分辨率（毫秒）
constexpr uint32_t TIMER_RESOLUTION_MS = 10;


// ============================================================================
// 内存和缓存相关常量
// ============================================================================

/// @brief 缓存行大小（字节）
/// 用于避免 false sharing
constexpr size_t CACHE_LINE_SIZE = 64;


/// @brief 默认内存 socket ID
/// 表示使用默认 NUMA 节点
constexpr unsigned int SOCKET_ID_ANY = 0xFFFFFFFF;


// ============================================================================
// 转发相关常量
// ============================================================================

/// @brief 默认 MAC 地址老化时间（秒）
/// 用于 MAC 地址学习表的老化超时
constexpr uint32_t MAC_AGING_TIME = 300;


/// @brief 每秒处理的数据包阈值
/// 用于性能监控
constexpr uint64_t PACKETS_PER_SECOND_THRESHOLD = 1000000;


// ============================================================================
// 日志相关常量
// ============================================================================

/// @brief 默认日志缓冲区大小
constexpr size_t LOG_BUFFER_SIZE = 1024;


} // namespace common
} // namespace l2fwd


#endif // L2FWD_COMMON_CONSTANTS_HPP
