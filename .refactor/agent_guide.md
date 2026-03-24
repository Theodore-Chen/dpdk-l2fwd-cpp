# Agent 行为指南

> 本指南定义 Agent 在 DPDK l2fwd C++ 重构项目中的行为规范。

---

## Session 启动检查清单

每次开始新的 session 时，按顺序执行以下检查：

### 1. 读取上下文文件

```
□ 读取 .refactor/prog_standards.md（编程规范）
□ 读取 .refactor/tasks.json（任务列表）
□ 读取 .refactor/progress.md（当前进度）
□ 读取 .refactor/subagent_roles.json（角色定义）
```

### 2. 确认环境状态

```
□ 检查 DPDK 是否已安装（pkg-config --modversion libdpdk）
□ 检查大页内存状态（cat /sys/kernel/mm/hugepages/hugepages-2048kB/nr_hugepages）
□ 检查编译状态（ls build/）
```

**DPDK 25.11 环境变量设置**（如果 pkg-config 无法找到 DPDK）：

```bash
export PKG_CONFIG_PATH=$HOME/.local/dpdk-25.11/lib/x86_64-linux-gnu/pkgconfig:$PKG_CONFIG_PATH
```

### 3. 硬件环境检查（T000）

在开始需要硬件的任务前，确保完成以下检查：

```
□ 大页内存已配置（1024 x 2MB）
□ hugetlbfs 已挂载到 /dev/hugepages
□ VFIO 内核模块已加载
□ 网卡已绑定到 DPDK（可选，仅系统测试需要）
```

运行硬件验证脚本：
```bash
./scripts/verify_hardware.sh
```

### 4. 选择下一个任务

```
□ 查找状态为 pending 且依赖已满足的任务
□ 按阶段顺序优先（Phase 0 → Phase 5）
□ 同阶段内按任务 ID 顺序
```

### 5. 确认任务详情

```
□ 读取任务的完整描述
□ 确认验收标准
□ 确认测试要求
□ 确认分配的 subagent 角色
```

### 6. 执行任务

```
□ 编写/修改代码
□ 运行相关测试
□ 更新任务状态
□ 更新进度记录
```

---

## 任务选择规则

### 优先级规则

1. **依赖优先**：必须先完成所有依赖任务
2. **阶段顺序**：Phase 0 → Phase 1 → ... → Phase 5
3. **同阶段内**：按任务 ID 顺序（T001 → T002 → ...）

### 任务状态

| 状态 | 含义 |
|------|------|
| `pending` | 等待执行 |
| `in_progress` | 正在执行 |
| `completed` | 已完成 |
| `blocked` | 被阻塞（依赖未满足或有外部问题） |

### 依赖检查

执行任务前，必须确认：
- 所有 `dependencies` 中的任务状态为 `completed`
- 如果有未完成的依赖，先执行依赖任务

---

## 测试验证要求

### 测试类型

| 类型 | 环境 | 运行命令 |
|------|------|----------|
| 单元测试 | 无硬件依赖 | `./scripts/run_tests.sh unit` |
| 集成测试 | 部分依赖 DPDK | `./scripts/run_tests.sh integration` |
| 系统测试 | 需要真实硬件 | `./scripts/run_tests.sh system` |

### Sanitizer 测试

项目支持 AddressSanitizer (ASAN) 和 ThreadSanitizer (TSAN) 用于检测内存错误和数据竞争：

| Sanitizer | 用途 | 运行命令 |
|-----------|------|----------|
| ASAN | 检测内存错误（越界、释放后使用、内存泄漏等） | `./scripts/run_tests.sh unit --asan` |
| TSAN | 检测数据竞争 | `./scripts/run_tests.sh unit --tsan` |

**注意**：
- ASAN 和 TSAN 不能同时使用
- 使用 sanitizer 会自动重新编译项目
- Sanitizer 测试主要用于 CI/CD 流程和代码审查

### 测试执行时机

1. **每个任务完成后**：运行相关的单元测试
2. **阶段完成后**：运行该阶段所有集成测试
3. **项目完成后**：运行系统测试
4. **代码提交前**：运行 ASAN 测试确保无内存错误

### 测试通过标准

- 所有断言通过
- 无内存泄漏（valgrind 检查或 ASAN 检测）
- 代码覆盖率 ≥ 70%

---

## 代码规范检查

### 提交前检查

每次代码修改后，确保：

```
□ 命名符合 snake_case 规范
□ 函数长度 ≤ 50 行
□ 无魔鬼数字
□ 无 C 风格类型转换
□ 数据面函数标记 noexcept
□ 控制面使用异常处理错误
□ 所有成员变量初始化
□ 无内存泄漏风险
```

### 禁止事项

```
✗ 使用 C 风格转换（(type)value）
✗ 使用裸指针管理资源
✗ 数据面抛出异常
✗ 使用 auto（除 lambda/迭代器/结构化绑定）
✗ 使用 C++20 特性
✗ 混用 malloc/free 和 new/delete
```

---

## 异常处理策略

### 数据面路径（热路径）

**禁止使用异常**，使用以下方式处理错误：

```cpp
// 使用返回值
std::optional<port_id> lookup_mac(mac_address mac) noexcept;

// 使用特殊值
static constexpr port_id INVALID_PORT_ID = static_cast<port_id>(-1);

// 使用错误码
enum class forward_result { success, no_buffer, invalid_port };
```

### 控制面路径（冷路径）

**允许使用异常**，使用自定义异常类：

```cpp
// 定义异常类
class port_error : public std::runtime_error {
public:
    explicit port_error(const std::string& msg) : std::runtime_error(msg) {}
};

// 抛出异常
void configure_port(port_id id) {
    if (!is_valid_port(id)) {
        throw port_error("Invalid port ID: " + std::to_string(id));
    }
}
```

### noexcept 标记规则

**必须标记 noexcept**：
- 析构函数
- 移动构造/赋值
- 所有数据面函数
- swap 函数

---

## 文件组织

### 目录结构

```
src/
├── common/          # 公共类型和工具
├── cli/             # 命令行解析
├── config/          # 配置管理
├── signal/          # 信号处理
├── stats/           # 统计打印
├── dpdk/            # DPDK API 封装
├── core/            # 核心业务模块
└── forwarding/      # 数据包转发

tests/
├── unit/            # 单元测试（按模块组织）
├── integration/     # 集成测试
└── system/          # 系统测试
```

### 头文件规范

```cpp
/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2026 DPDK l2fwd C++ Refactor Project
 */

#ifndef L2FWD_MODULE_NAME_HPP
#define L2FWD_MODULE_NAME_HPP

// 标准库头文件
#include <string>
#include <vector>

// 第三方库头文件
#include <rte_mbuf.h>

// 项目内部头文件
#include "common/types.hpp"

namespace l2fwd {
namespace module_name {

// 声明

} // namespace module_name
} // namespace l2fwd

#endif // L2FWD_MODULE_NAME_HPP
```

---

## 进度更新规则

### 任务完成时

1. 更新 `tasks.json` 中任务状态为 `completed`
2. 更新 `progress.md` 中任务统计表
3. 在 `progress.md` 的 Session 记录中添加完成的任务

### Session 结束时

1. 更新 `progress.md` 中的当前状态
2. 记录关键决策
3. 记录遇到的问题和解决方案
4. 规划下一步工作

---

## 异常情况处理

### 编译失败

1. 分析错误信息
2. 检查依赖是否正确安装
3. 检查 CMake 配置
4. 如果是代码问题，修复并重新编译

### 测试失败

1. 分析失败原因
2. 如果是代码问题，修复并重新测试
3. 如果是环境问题，记录在 `progress.md` 的待解决问题中

### 依赖任务未完成

1. 标记当前任务为 `blocked`
2. 切换到依赖任务
3. 完成依赖后，恢复当前任务

### 硬件不可用

1. 跳过需要硬件的系统测试
2. 继续其他不需要硬件的任务
3. 在 `progress.md` 中记录硬件状态

---

## 与 Subagent 协作

### 分配任务

根据 `subagent_roles.json` 中的角色定义，将任务分配给对应的 subagent：

```json
{
  "task_id": "T004",
  "assigned_subagent": "config",
  "instruction": "实现命令行解析模块..."
}
```

### 接收结果

Subagent 完成任务后：
1. 检查验收标准是否满足
2. 运行相关测试
3. 如果不满足，返回修改要求
4. 如果满足，更新任务状态

---

## 快速参考

### 常用命令

```bash
# 项目初始化
./scripts/init.sh

# 环境配置（需要 root）
sudo ./scripts/setup_env.sh

# 环境清理（需要 root）
sudo ./scripts/cleanup_env.sh

# 硬件验证
./scripts/verify_hardware.sh

# 运行测试
./scripts/run_tests.sh unit      # 单元测试
./scripts/run_tests.sh integration  # 集成测试
./scripts/run_tests.sh system    # 系统测试
./scripts/run_tests.sh all       # 所有测试

# Sanitizer 测试
./scripts/run_tests.sh unit --asan  # 使用 ASAN 检测内存错误
./scripts/run_tests.sh unit --tsan  # 使用 TSAN 检测数据竞争

# 设置 DPDK 环境变量（如果 pkg-config 无法找到 DPDK）
export PKG_CONFIG_PATH=$HOME/.local/dpdk-25.11/lib/x86_64-linux-gnu/pkgconfig:$PKG_CONFIG_PATH
```

### 关键文件路径

| 文件 | 用途 |
|------|------|
| `.refactor/prog_standards.md` | 编程规范 |
| `.refactor/tasks.json` | 任务列表 |
| `.refactor/progress.md` | 进度记录 |
| `.refactor/agent_guide.md` | 本指南 |
| `.refactor/subagent_roles.json` | Subagent 角色 |
| `/home/zqc/code/dpdk/examples/l2fwd/main.c` | 原始 C 代码参考 |
| `/home/zqc/code/dpdk/examples/l2fwd/ARCHITECTURE.md` | 原始架构文档 |

---

## 架构重构指南（Phase 6）

> **重要**: 当前 C++ 实现与原始 l2fwd C 代码存在重大架构偏差。
> 执行 Phase 6 任务前，必须理解以下偏差和重构目标。

### 架构偏差概述

| 问题 | 严重程度 | 描述 |
|------|----------|------|
| **转发模型根本性偏差** | 🔴 严重 | C++ 实现了 MAC 学习/泛洪，而原始 l2fwd 是简单的端口对转发 |
| **缺少端口对映射抽象** | 🔴 严重 | 原始代码的 `l2fwd_dst_ports[portid]` 概念未建模 |
| **L2Forwarder 职责过重** | 🟡 中等 | 同时承担 MAC 学习、转发、TX 缓冲、统计等职责 |
| **LcoreScheduler 过度设计** | 🟡 中等 | 比原始 `rte_eal_mp_remote_launch` 复杂太多 |
| **模块划分过度松散** | 🟡 中等 | 8 个目录、16 个头文件，逻辑分散 |
| **缺少 LcoreQueueConfig 抽象** | 🟡 中等 | `lcore_queue_conf` 概念未正确建模 |

### 原始 C 代码核心设计

原始 l2fwd (`main.c`) 的核心设计极其简洁：

```c
// 1. 端口对映射 - 直接数组查找
static uint32_t l2fwd_dst_ports[RTE_MAX_ETHPORTS];
// port0 ↔ port1, port2 ↔ port3
dst_port = l2fwd_dst_ports[portid];  // O(1) 查找

// 2. lcore 队列配置 - 每个 lcore 负责哪些端口
struct lcore_queue_conf {
    unsigned n_rx_port;
    unsigned rx_port_list[MAX_RX_QUEUE_PER_LCORE];
};
struct lcore_queue_conf lcore_queue_conf[RTE_MAX_LCORE];

// 3. 简单转发 - 无 MAC 学习
static void l2fwd_simple_forward(struct rte_mbuf *m, unsigned portid) {
    dst_port = l2fwd_dst_ports[portid];  // 直接查找
    if (mac_updating)
        l2fwd_mac_updating(m, dst_port);  // 可选 MAC 更新
    rte_eth_tx_buffer(dst_port, 0, buffer, m);  // 发送
}

// 4. lcore 启动 - 一行代码
rte_eal_mp_remote_launch(l2fwd_launch_one_lcore, NULL, CALL_MAIN);
```

### 当前 C++ 实现的问题

```
当前实现（过度复杂）:
┌─────────────────────────────────────────────────────────────────┐
│ L2Forwarder::forward_packets():                                 │
│   1. rx_burst() 接收                                            │
│   2. extract_src_mac() 提取源 MAC                               │
│   3. learn_mac_addr() 学习源 MAC        ← 不需要！              │
│   4. extract_dst_mac() 提取目的 MAC                             │
│   5. lookup_mac_addr() 查找目的端口      ← 应该是 O(1) 端口查找 │
│   6. 广播/多播/泛洪处理                 ← 不需要！              │
│   7. tx_burst() 发送                                            │
└─────────────────────────────────────────────────────────────────┘

原始设计（简洁）:
┌─────────────────────────────────────────────────────────────────┐
│ l2fwd_main_loop():                                              │
│   1. rte_eth_rx_burst() 接收                                    │
│   2. l2fwd_simple_forward():                                    │
│      - dst_port = l2fwd_dst_ports[portid]  ← O(1) 查找          │
│      - l2fwd_mac_updating() (可选)                              │
│      - rte_eth_tx_buffer() 发送                                 │
└─────────────────────────────────────────────────────────────────┘
```

### 重构任务详解

#### T020: 引入端口对映射抽象

**目标**: 创建 `PortPairMapper` 类，替代当前的 MAC 学习机制。

**参考原始代码**:
```c
// main.c:700-734
static uint32_t l2fwd_dst_ports[RTE_MAX_ETHPORTS];

// 默认交替配对: port0↔port1, port2↔port3
if (nb_ports_in_mask % 2) {
    l2fwd_dst_ports[portid] = last_port;
    l2fwd_dst_ports[last_port] = portid;
} else {
    last_port = portid;
}

// 自定义配对: --portmap='(0,2),(1,3)'
for (idx = 0; idx < nb_port_pair_params; idx++) {
    l2fwd_dst_ports[port_pair_params[idx].port[0]] =
        port_pair_params[idx].port[1];
    l2fwd_dst_ports[port_pair_params[idx].port[1]] =
        port_pair_params[idx].port[0];
}
```

**实现要求**:
```cpp
class PortPairMapper {
public:
    // 配置端口对映射
    void configure_default_mapping(const std::vector<port_id>& ports);
    void configure_custom_mapping(const std::string& portmap_str);

    // O(1) 查找目标端口
    port_id get_dst_port(port_id src_port) const noexcept;

    // 验证映射有效性
    bool validate() const;
};
```

#### T021: 重构 L2Forwarder

**目标**: 移除 MAC 学习/泛洪逻辑，改为简单的端口对转发。

**需要删除的代码**:
- `mac_table_` 成员变量
- `learn_mac_addr()` 方法
- `lookup_mac_addr()` 方法
- `age_mac_entries()` 方法
- `is_broadcast_mac()` / `is_multicast_mac()` 方法
- 广播/多播/泛洪逻辑

**简化后的转发逻辑**:
```cpp
uint16_t L2Forwarder::forward_packets(port_id rx_port, ForwardResult& result) noexcept {
    // 1. 接收数据包
    uint16_t nb_rx = rx_burst(rx_port, rx_buffer_, rx_buffer_size_);

    // 2. 查找目标端口 (O(1))
    port_id dst_port = port_pair_mapper_.get_dst_port(rx_port);

    // 3. 可选 MAC 地址更新
    if (mac_updating_) {
        for (uint16_t i = 0; i < nb_rx; ++i) {
            update_mac_addr(rx_buffer_[i], dst_port);
        }
    }

    // 4. 发送到目标端口
    uint16_t nb_tx = tx_burst(dst_port, rx_buffer_, nb_rx);

    return nb_rx;
}
```

#### T022: 引入 LcoreQueueConfig 抽象

**目标**: 显式建模每个 lcore 负责哪些端口的 RX 队列。

**参考原始代码**:
```c
// main.c:86-91
struct lcore_queue_conf {
    unsigned n_rx_port;
    unsigned rx_port_list[MAX_RX_QUEUE_PER_LCORE];
};
struct lcore_queue_conf lcore_queue_conf[RTE_MAX_LCORE];

// main.c:741-765 端口分配到 lcore
while (rte_lcore_is_enabled(rx_lcore_id) == 0 ||
       lcore_queue_conf[rx_lcore_id].n_rx_port == l2fwd_rx_queue_per_lcore) {
    rx_lcore_id++;
}
qconf->rx_port_list[qconf->n_rx_port] = portid;
qconf->n_rx_port++;
```

**实现要求**:
```cpp
struct LcoreQueueConfig {
    std::vector<port_id> rx_port_list;

    void add_port(port_id port);
    uint16_t get_port_count() const;
    port_id get_port(uint16_t index) const;
};

class LcoreQueueManager {
public:
    // 分配端口到 lcore（轮询方式）
    void assign_ports_to_lcores(
        const std::vector<port_id>& ports,
        uint16_t queues_per_lcore);

    // 查询
    const LcoreQueueConfig& get_lcore_config(lcore_id id) const;
    std::vector<lcore_id> get_active_lcores() const;
};
```

#### T023: 简化 LcoreScheduler

**目标**: 移除过度设计的任务抽象，回归简洁模型。

**参考原始代码**:
```c
// main.c:301-306
static int l2fwd_launch_one_lcore(__rte_unused void *dummy) {
    l2fwd_main_loop();
    return 0;
}

// main.c 中启动
rte_eal_mp_remote_launch(l2fwd_launch_one_lcore, NULL, CALL_MAIN);

// 等待完成
RTE_LCORE_FOREACH_WORKER(lcore_id) {
    rte_eal_wait_lcore(lcore_id);
}
```

**简化后的接口**:
```cpp
class LcoreScheduler {
public:
    // 在所有 worker lcore 上启动函数
    void launch_on_all_workers(int (*func)(void*), void* arg);

    // 等待所有 lcore 完成
    void wait_all();

    // 查询
    lcore_id get_main_lcore() const;
    std::vector<lcore_id> get_worker_lcores() const;
};
```

#### T024: 创建 L2fwdMainLoop 类

**目标**: 封装原始 `l2fwd_main_loop()` 的核心逻辑。

**参考原始代码**:
```c
// main.c:200-299
static void l2fwd_main_loop(void) {
    lcore_id = rte_lcore_id();
    qconf = &lcore_queue_conf[lcore_id];

    while (!force_quit) {
        cur_tsc = rte_rdtsc();
        diff_tsc = cur_tsc - prev_tsc;

        // TX buffer 定时刷新 (~100us)
        if (unlikely(diff_tsc > drain_tsc)) {
            for (i = 0; i < qconf->n_rx_port; i++) {
                portid = l2fwd_dst_ports[qconf->rx_port_list[i]];
                rte_eth_tx_buffer_flush(portid, 0, tx_buffer[portid]);
            }
            // 主 lcore 打印统计
            if (lcore_id == rte_get_main_lcore()) {
                print_stats();
            }
            prev_tsc = cur_tsc;
        }

        // RX burst 并转发
        for (i = 0; i < qconf->n_rx_port; i++) {
            portid = qconf->rx_port_list[i];
            nb_rx = rte_eth_rx_burst(portid, 0, pkts_burst, MAX_PKT_BURST);
            for (j = 0; j < nb_rx; j++) {
                l2fwd_simple_forward(pkts_burst[j], portid);
            }
        }
    }
}
```

**实现要求**:
```cpp
class L2fwdMainLoop {
public:
    L2fwdMainLoop(PortPairMapper& mapper, LcoreQueueConfig& qconf);

    // 主循环（在 lcore 上运行）
    void run() noexcept;

    // 配置
    void set_tx_drain_interval_us(uint32_t us);
    void set_stats_printer(StatsPrinter* printer);

private:
    void flush_tx_buffers() noexcept;
    void process_rx_ports() noexcept;
};
```

### 重构后的模块依赖

```
重构后的模块结构:

src/
├── common/              # 公共类型（保持不变）
├── cli/                 # 命令行解析（保持不变）
├── config/              # 配置管理（保持不变）
├── signal/              # 信号处理（保持不变）
├── stats/               # 统计打印（保持不变）
├── dpdk/                # DPDK 封装（保持不变）
├── core/
│   ├── port_manager.hpp       # 端口管理（保持）
│   ├── mempool_manager.hpp    # 内存池管理（保持）
│   ├── port_pair_mapper.hpp   # 新增: 端口对映射
│   ├── lcore_queue_config.hpp # 新增: lcore 队列配置
│   ├── lcore_scheduler.hpp    # 简化: 移除复杂任务抽象
│   └── tx_buffer.hpp          # TX 缓冲（保持）
└── forwarding/
    ├── l2fwd_main_loop.hpp    # 新增: 主循环封装
    ├── l2_forwarder.hpp       # 简化: 移除 MAC 学习
    └── port_stats.hpp         # 端口统计（保持）
```

### 验证重构正确性

重构完成后，必须验证：

1. **功能等价性**: 与原始 l2fwd 行为一致
2. **性能**: 与原始 l2fwd 性能相当（误差 < 10%）
3. **代码简洁性**: 转发路径代码行数减少 50% 以上
4. **测试通过**: 所有单元测试、集成测试、系统测试通过
