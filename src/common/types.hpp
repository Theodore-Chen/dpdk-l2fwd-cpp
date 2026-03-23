#ifndef L2FWD_COMMON_TYPES_HPP
#define L2FWD_COMMON_TYPES_HPP


#include <cstdint>


namespace l2fwd {
namespace common {


/// @brief 端口标识符类型
/// 与 DPDK port_id 类型兼容，基于 uint16_t
using port_id = uint16_t;


/// @brief 队列标识符类型
/// 与 DPDK queue_id 类型兼容，基于 uint16_t
using queue_id = uint16_t;


/// @brief 逻辑核心标识符类型
/// 与 DPDK lcore_id 类型兼容，基于 unsigned int
using lcore_id = unsigned int;


/// @brief 套接字标识符类型
/// 用于 NUMA 节点标识
using socket_id = unsigned int;


/// @brief 内存池标识符类型
/// 用于标识 DPDK mempool
using mempool_id = uint16_t;


/// @brief 字节计数类型
/// 用于统计字节数
using byte_count = uint64_t;


/// @brief 包计数类型
/// 用于统计数据包数量
using packet_count = uint64_t;


/// @brief 时间戳类型
/// 用于性能测量和时间戳记录
using timestamp = uint64_t;


/// @brief 周期计数类型
/// 用于 CPU 周期级别的性能测量
using cycle_count = uint64_t;


} // namespace common
} // namespace l2fwd


#endif // L2FWD_COMMON_TYPES_HPP
