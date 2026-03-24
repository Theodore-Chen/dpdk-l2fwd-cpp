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
| `.refactor/arch_review_phase7.md` | Phase 7 架构审核报告 |

> **Phase 7 重构指南**：请阅读 `.refactor/arch_review_phase7.md` 了解当前重构方案。
