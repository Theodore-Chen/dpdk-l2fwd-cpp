# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

---

## 项目概述

DPDK l2fwd C++ 重构项目 - 将 DPDK 官方 l2fwd 示例从 C 重构为现代 C++17。

**当前状态**: 100% 完成 (20/20 任务)

---

## 常用命令

### 构建和测试

```bash
# 配置项目
cmake --preset=default          # Release 构建
cmake --preset=debug            # Debug 构建
cmake --preset=asan             # AddressSanitizer
cmake --preset=tsan             # ThreadSanitizer

# 编译
cmake --build --preset=default

# 运行测试
./build/unit_tests              # 单元测试
./build/system_tests            # 系统测试（需要大页内存）
ctest --preset=unit             # 使用 ctest
ctest --preset=asan             # ASAN 测试

# 运行单个测试
./build/unit_tests --gtest_filter=TestSuiteName.TestName
```

### 环境配置

```bash
# 设置 DPDK 环境变量（DPDK 25.11 非标准路径）
export PKG_CONFIG_PATH=$HOME/.local/dpdk-25.11/lib/x86_64-linux-gnu/pkgconfig:$PKG_CONFIG_PATH

# 配置大页内存（需要 root）
sudo ./scripts/setup_env.sh

# 网卡绑定
sudo ./scripts/bind_nic.sh bind     # 绑定到 vfio-pci
sudo ./scripts/bind_nic.sh unbind   # 恢复到内核驱动
```

### 运行应用

```bash
# 基本运行（需要先绑定网卡）
./build/l2fwd -l 2-3 -n 4 -a 08:00.0 -a 08:00.1 -- -p 0x3

# 带统计打印
./build/l2fwd -l 2-3 -n 4 -a 08:00.0 -a 08:00.1 -- -p 0x3 -T 1
```

---

## 代码架构

### 模块层次结构

```
src/
├── common/         # 基础类型、常量、日志（无依赖）
├── cli/            # 命令行解析（依赖 common）
├── config/         # 运行时配置（依赖 common）
├── signal/         # 信号处理（依赖 common）
├── stats/          # 统计打印（依赖 common）
├── dpdk/           # DPDK API 封装（依赖 common）
├── core/           # 核心业务模块（依赖 dpdk, common）
│   ├── port_manager.hpp      # 端口初始化和管理
│   ├── mempool_manager.hpp   # 内存池管理
│   ├── lcore_scheduler.hpp   # lcore 分配和任务调度
│   └── tx_buffer.hpp         # TX 缓冲区
└── forwarding/     # 数据面转发（依赖 core, dpdk）
    ├── l2_forwarder.hpp      # L2 转发核心逻辑
    └── port_stats.hpp        # 端口统计
```

### 初始化流程（main.cpp）

1. **ArgParser** - 解析命令行参数，分离 EAL 参数和应用参数
2. **EalInitializer** - RAII 风格 EAL 初始化
3. **SignalHandler** - 注册 SIGINT/SIGTERM 处理
4. **RuntimeConfig** - 验证并存储运行时配置
5. **MempoolManager** - 创建共享内存池
6. **PortManager** - 初始化并启动端口
7. **L2Forwarder** - 创建转发器，添加端口
8. **LcoreScheduler** - 在 worker lcore 上启动转发任务
9. **主循环** - 等待关闭信号，定期打印统计

### 数据面 vs 控制面

| 特性 | 数据面 (`src/forwarding/`) | 控制面 (其他模块) |
|------|---------------------------|------------------|
| 异常 | ❌ 禁止 (noexcept) | ✅ 允许 |
| 性能 | 低延迟、高吞吐 | 可读性优先 |
| 错误处理 | 返回值/optional | 抛出异常 |

---

## 编程规范（关键点）

### 命名风格

- 统一使用 **snake_case**
- 成员变量带 `_` 后缀：`port_id_`, `buffer_`
- 常量全大写：`MAX_PORTS`, `INVALID_PORT_ID`

### auto 使用限制

**仅允许以下场景使用 auto**：
- lambda 表达式：`auto func = []() { ... };`
- 结构化绑定：`auto [a, b] = pair;`
- STL 迭代器：`auto it = vec.begin();`

其他情况必须显式写出完整类型名。

### 异常策略

**数据面函数必须标记 noexcept**：
```cpp
// 数据面 - noexcept
uint16_t forward_packets(port_id rx_port, ForwardResult& result) noexcept;

// 控制面 - 可以抛出异常
void configure_port(port_id id);  // 可能抛出 PortInitException
```

### 禁止事项

- ❌ C 风格类型转换：`(type)value`
- ❌ C++20 特性
- ❌ 未初始化的成员变量
- ❌ 魔鬼数字

---

## 物理环境（当前机器）

| 项目 | 配置 |
|------|------|
| 主机 | sunrise-cave, Linux 6.8.0-106-generic |
| DPDK | 25.11.0 安装在 `$HOME/.local/dpdk-25.11` |
| 大页内存 | 1024 x 2MB = 2GB |
| 网卡 | Mellanox ConnectX-4 Lx (08:00.0, 08:00.1) |
| 光纤连接 | Port 0 ↔ Port 1 直连（适合回环测试） |

---

## 测试分层

| 类型 | 环境 | 位置 |
|------|------|------|
| 单元测试 | 无硬件依赖 | `tests/unit/` |
| 集成测试 | 部分 DPDK | `tests/integration/` |
| 系统测试 | 大页内存 + 可选网卡 | `tests/system/` |

---

## 相关文件

| 文件 | 用途 |
|------|------|
| `.refactor/prog_standards.md` | 完整编程规范 |
| `.refactor/tasks.json` | 任务列表定义 |
| `.refactor/progress.md` | 项目进度记录 |
| `scripts/setup_env.sh` | 环境配置脚本 |
| `scripts/bind_nic.sh` | 网卡绑定脚本 |
