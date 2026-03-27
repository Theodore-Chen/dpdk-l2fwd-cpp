<p align="center">
  <img src="https://img.shields.io/badge/C++-17-blue?style=for-the-badge&logo=c%2B%2B" alt="C++17">
  <img src="https://img.shields.io/badge/DPDK-25.11-green?style=for-the-badge" alt="DPDK 25.11">
  <img src="https://img.shields.io/badge/零异常-100%25-brightgreen?style=for-the-badge" alt="零异常">
  <img src="https://img.shields.io/badge/测试-279%20通过-success?style=for-the-badge" alt="测试">
</p>

<h1 align="center">DPDK l2fwd C++ 重构</h1>

<p align="center">
  <strong>基于现代 C++17 的 DPDK 二层转发实现</strong>
</p>

<p align="center">
  零异常设计 · Result&lt;T, E&gt; 错误处理 · noexcept 数据面 · 清晰架构
</p>

---

## 项目价值

DPDK 官方 [l2fwd](https://doc.dpdk.org/guides/sample_app_ug/l2_forward.html) 示例使用 C 语言编写，展示了高性能数据包转发。本项目将其重构为**现代 C++17**，证明：

> **高性能数据面开发与现代软件工程实践可以完美共存。**

### 核心特性对比

| 特性 | 本项目 | 传统 C 实现 |
|------|--------|------------|
| 错误处理 | `Result<T, E>` 单子式模式 | 返回值 + `errno` |
| 内存安全 | 全面 RAII | 手动 `free()` |
| 类型安全 | 强类型别名 (`port_id`, `lcore_id`) | 裸 `uint16_t` |
| 异常 | **零** (`-fno-exceptions`) | N/A |
| 数据面 | `noexcept` 保证 | N/A |
| 资源清理 | 确定性析构 | 手动清理 |

---

## 架构设计

```
┌─────────────────────────────────────────────────────────────────────┐
│                            main.cpp                                  │
├─────────────────────────────────────────────────────────────────────┤
│  ┌─────────────┐  ┌──────────────┐  ┌────────────────┐              │
│  │ ArgParser   │  │EalInitializer│  │ SignalHandler  │              │
│  │ (CLI 解析)  │  │  (RAII 初始化)│  │ (优雅退出)     │              │
│  └─────────────┘  └──────────────┘  └────────────────┘              │
│                                                                      │
│  ┌─────────────────────────────────────────────────────────────┐    │
│  │                         控制面                                │    │
│  ├─────────────────┬──────────────────┬────────────────────────┤    │
│  │ MempoolManager  │   PortManager    │   LcoreQueueConf       │    │
│  │ (报文缓冲池)    │ (端口配置)       │ (核心↔端口映射)        │    │
│  └─────────────────┴──────────────────┴────────────────────────┘    │
│                                                                      │
│  ┌─────────────────────────────────────────────────────────────┐    │
│  │                          数据面                               │    │
│  ├──────────────────┬────────────────┬─────────────────────────┤    │
│  │ L2fwdMainLoop    │  TxBuffer      │  PortPairMapper         │    │
│  │ (RX→FWD→TX)      │ (批量发送)     │ (O(1) 查找)             │    │
│  │   noexcept       │   noexcept     │   noexcept              │    │
│  └──────────────────┴────────────────┴─────────────────────────┘    │
│                                                                      │
│  ┌─────────────────────────────────────────────────────────────┐    │
│  │              LcoreScheduler (工作线程调度)                    │    │
│  └─────────────────────────────────────────────────────────────┘    │
└─────────────────────────────────────────────────────────────────────┘
```

### 目录结构

```
src/
├── common/              # 基础层
│   ├── types.hpp        # 类型别名 (port_id, queue_id, lcore_id)
│   ├── constants.hpp    # 编译期常量
│   ├── result.hpp       # Result<T, E> 单子式错误处理
│   ├── logger.hpp       # 日志宏
│   └── signal_handler.* # SIGINT/SIGTERM 处理
│
├── cli/
│   └── arg_parser.*     # EAL + 应用参数分离
│
├── dpdk/
│   └── eal_init.*       # rte_eal_init() RAII 封装
│
├── core/                # 核心业务逻辑
│   ├── port_manager.*       # 端口初始化、配置、启停
│   ├── mempool_manager.*    # 共享报文缓冲池
│   ├── lcore_scheduler.*    # Worker lcore 调度
│   ├── lcore_queue_conf.*   # lcore→端口映射
│   ├── port_pair_mapper.*   # 端口对查找 (port0↔port1)
│   └── tx_buffer.*          # TX 批量发送优化
│
├── forwarding/          # 数据面
│   └── l2fwd_main_loop.*    # RX → 转发 → TX 流水线
│
└── main.cpp             # 应用入口
```

---

## 错误处理哲学

### 为什么数据面不能用异常？

```cpp
// 传统 C++ - 延迟不可预测
void process_packet(Packet* pkt) {
    if (!validate(pkt)) throw InvalidPacket();  // 栈展开开销
}
```

### 我们的方案：Result<T, E>

```cpp
// Result<T, E> - 显式、零开销、可组合
result<void, PacketError> process_packet(rte_mbuf* pkt) noexcept {
    auto valid = validate(pkt);
    if (!valid.is_ok()) {
        return err(valid.unwrap_err());
    }
    return ok();
}

// 单子式组合
auto result = parse_packet(buf)
    .and_then(validate_header)
    .and_then(forward_to_port);
```

### 对比优势

| 特性 | 异常 | Result<T, E> |
|------|------|--------------|
| 控制流 | 隐式跳转 | 显式 |
| 性能 | 栈展开开销 | 零开销 |
| 可见性 | 不在签名中 | 在返回类型中 |
| 可组合性 | try/catch 嵌套 | `.and_then()` 链式调用 |
| 数据面安全 | ❌ | ✅ |

---

## 数据面设计

### 性能优化策略

| 技术 | 实现 |
|------|------|
| **O(1) 端口查找** | 预计算端口对映射表 |
| **批量处理** | RX/TX burst (32 包/次) |
| **TX 聚合** | 缓冲区 + ~100μs 定时刷新 |
| **零拷贝** | 直接 mbuf 指针转发 |
| **缓存友好** | 连续端口统计数组 |

### 热路径保证

所有数据面函数标记 `noexcept`：

```cpp
class L2fwdMainLoop {
public:
    void run() noexcept;  // 永不抛异常
    
private:
    void process_burst(rte_mbuf** bufs, uint16_t nb_rx) noexcept;
    void forward_packet(rte_mbuf* pkt, port_id dst_port) noexcept;
};
```

---

## 快速开始

### 环境要求

| 组件 | 版本 |
|------|------|
| DPDK | ≥ 20.11 (测试版本: 25.11) |
| GCC | ≥ 9.0 (C++17 支持) |
| CMake | ≥ 3.16 |
| Google Test | ≥ 1.10 |

### 编译

```bash
# 克隆仓库
git clone https://github.com/yourusername/dpdk-l2fwd-cpp.git
cd dpdk-l2fwd-cpp

# 配置 (选择一个)
cmake --preset=default    # Release 构建
cmake --preset=debug      # Debug 构建
cmake --preset=asan       # AddressSanitizer
cmake --preset=tsan       # ThreadSanitizer
cmake --preset=noexcept   # 验证零异常

# 编译
cmake --build --preset=default -j$(nproc)
```

### 配置环境

```bash
# 配置大页内存 (需要 root)
sudo ./scripts/setup_env.sh

# 验证环境
./scripts/verify_hardware.sh

# 绑定网卡到 DPDK (示例)
sudo ./scripts/bind_nic.sh bind
```

### 运行

```bash
# 基本转发 (2 端口)
sudo ./build/l2fwd -l 2-3 -n 4 -a 08:00.0 -a 08:00.1 -- -p 0x3

# 带统计输出 (每秒一次)
sudo ./build/l2fwd -l 2-3 -n 4 -a 08:00.0 -a 08:00.1 -- -p 0x3 -T 1
```

### 测试

```bash
# 单元测试 (无需硬件)
./build/unit_tests

# 系统测试 (需要 DPDK 环境)
./build/system_tests

# 过滤特定测试
./build/unit_tests --gtest_filter=PortManagerTest.*

# 使用 ctest
ctest --preset=unit
ctest --preset=system
```

---

## 代码质量标准

### 命名规范

```cpp
// 统一使用 snake_case (遵循 STL/Linux 内核风格)
void init_port(port_id id);
int buffer_size_;

// 常量：SCREAMING_SNAKE_CASE
constexpr size_t MAX_PORTS = 32;
constexpr port_id INVALID_PORT_ID = static_cast<port_id>(-1);
```

### auto 使用策略

```cpp
// ✅ 允许
auto callback = []() { return 42; };       // Lambda
auto [key, value] = *map.begin();          // 结构化绑定
auto it = containers.find(id);             // 迭代器

// ❌ 禁止
auto port = get_port(id);                  // 必须显式：port_id port = ...
```

### 严格规则

| 规则 | 强制方式 |
|------|----------|
| 禁止 C 风格转换 | `-Wold-style-cast` |
| 禁止异常 | `-fno-exceptions` |
| 禁止未初始化成员 | `-Werror=uninitialized` |
| 禁止魔鬼数字 | 代码审查 |
| 数据面 noexcept | 静态分析 |

---

## 项目统计

| 指标 | 数值 |
|------|------|
| 源代码行数 | 6,873 |
| 头文件数 | 15 |
| 源码目录数 | 6 |
| 单元测试数 | 269 |
| 系统测试数 | 5 |
| 测试通过率 | 100% |
| `throw`/`try`/`catch` 关键字 | 0 |

### 代码组成

```
common/     ████████░░░░░░░░░░░░  15%  (基础层)
cli/        ████░░░░░░░░░░░░░░░░   5%  (命令行)
dpdk/       ██████░░░░░░░░░░░░░░  10%  (EAL 封装)
core/       ████████████████████  55%  (核心逻辑)
forwarding/ ████████░░░░░░░░░░░░  15%  (数据面)
```

---

## 测试环境

| 组件 | 规格 |
|------|------|
| CPU | Intel Xeon / AMD EPYC |
| 网卡 | Mellanox ConnectX-4 Lx (25Gbps) |
| 操作系统 | Ubuntu 24.04 LTS |
| 内核 | Linux 6.8.x |
| DPDK | 25.11.0 |
| MLNX_OFED | 24.10 |

---

## 相关文档

| 文档 | 用途 |
|------|------|
| [CLAUDE.md](CLAUDE.md) | Claude Code 项目指南 |
| [.refactor/prog_standards.md](.refactor/prog_standards.md) | 完整编程规范 |
| [.refactor/tasks.json](.refactor/tasks.json) | 任务追踪 |
| [.refactor/progress.md](.refactor/progress.md) | 开发历史 |

---

## 参考资料

- [DPDK 官方文档](https://doc.dpdk.org/)
- [DPDK l2fwd 示例](https://doc.dpdk.org/guides/sample_app_ug/l2_forward.html)
- [DPDK 入门指南](https://doc.dpdk.org/guides/linux_gsg/)

---

## 许可证

BSD-3-Clause

---

<p align="center">
  <sub>基于现代 C++ 构建，追求高性能与代码质量的平衡。</sub>
</p>
