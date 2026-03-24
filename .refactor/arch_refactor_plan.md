# DPDK l2fwd C++ 架构重构方案

## Context

当前C++实现与原始C代码存在重大架构偏差，用户认为当前重构计划"流于表面"，需要彻底的模块级重构。

### 核心问题

| 问题 | 严重程度 | 当前状态 | 原始设计 |
|------|----------|---------|---------|
| 转发模型 | 严重偏差 | MAC学习/泛洪 | 简单端口对转发 |
| 模块数量 | 过度碎片化 | 9目录/17头文件 | 单文件932行 |
| L2Forwarder | 职责过重 | 1208行，40+方法 | ~50行 |
| LcoreScheduler | 过度设计 | 1042行，25+方法 | ~5行 |
| 代码膨胀 | 10倍 | 9477行 | 932行 |

---

## 重构目标

1. **减少模块数量**：9个目录 → 5个目录
2. **删除过度设计**：移除MAC学习、复杂调度等原始没有的功能
3. **代码量减半**：9477行 → ~4500行
4. **对齐原始设计**：简单端口对转发、O(1)查找

---

## 新模块结构

```
src/
├── common/           # 保留（基础模块）
├── app/              # 新增：合并 cli/ + config/ + signal/ + stats/
│   ├── arg_parser.hpp
│   ├── app_context.hpp      # 替代RuntimeConfig
│   └── signal_handler.hpp
├── dpdk/             # 保留（DPDK封装）
├── core/             # 重构
│   ├── port_manager.hpp
│   ├── mempool_manager.hpp
│   ├── port_pair_mapper.hpp # 新增：端口对映射
│   ├── lcore_queue_conf.hpp # 新增：lcore队列配置
│   ├── lcore_scheduler.hpp  # 大幅简化
│   └── tx_buffer.hpp
└── forwarding/       # 简化
    ├── l2_forwarder.hpp     # 大幅简化：删除MAC学习
    ├── l2fwd_main_loop.hpp  # 新增：主循环封装
    └── port_stats.hpp
```

### 删除的模块

- `config/runtime_config.*` - 僵尸代码，用AppContext替代
- `stats/stats_printer.*` - 简单功能，main.cpp内联
- `stats/port_stats.hpp` - 与forwarding/重复

---

## 核心类设计

### PortPairMapper（新增 ~80行）

```cpp
class PortPairMapper {
public:
    void configure_default(const std::vector<port_id>& ports);
    port_id get_dst_port(port_id src) const noexcept;  // O(1)
private:
    std::array<port_id, MAX_PORTS> dst_ports_;
};
```

### LcoreScheduler（简化 1042行 → ~100行）

```cpp
class LcoreScheduler {
public:
    void launch_on_workers(int (*func)(void*), void* arg);
    void wait_all_workers();
    lcore_id get_main_lcore() const noexcept;
};
```

### L2Forwarder（简化 1208行 → ~200行）

```cpp
class L2Forwarder {
public:
    L2Forwarder(PortManager& pm, PortPairMapper& mapper, bool mac_update);
    uint16_t forward_packets(port_id rx, ForwardResult& r) noexcept;
    // 删除：MAC学习、老化、广播/多播处理
};
```

---

## 任务列表（T027-T035）

| ID | 任务 | 行数变化 | 依赖 |
|----|------|---------|------|
| T027 | 创建 PortPairMapper | 新增~80行 | - |
| T028 | 创建 LcoreQueueConf | 新增~60行 | - |
| T029 | 创建 L2fwdMainLoop | 新增~150行 | - |
| T030 | 简化 L2Forwarder | 1208→~200行 | T027 |
| T031 | 简化 LcoreScheduler | 1042→~100行 | - |
| T032 | 创建 AppContext | 新增~50行 | - |
| T033 | 重构 main.cpp | 544→~300行 | T027-T032 |
| T034 | 删除冗余模块 | 删除~600行 | T033 |
| T035 | 验证功能和性能 | - | T034 |

---

## 删除清单

### L2Forwarder删除

- `mac_table_` 成员变量
- `learn_mac_addr()` / `lookup_mac_addr()` / `age_mac_entries()`
- `is_broadcast_mac()` / `is_multicast_mac()`
- 广播/多播/泛洪逻辑
- MAC老化相关常量

### LcoreScheduler删除

- `LcoreTask` / `LcoreStatus` / `LcoreSchedulerStats` 结构体
- `allocate_lcore()` / `release_lcore()` 系列
- `launch_task()` / `wait_lcore()` - 用简化版替代
- 复杂的任务状态管理

### 完整删除的文件

- `src/config/runtime_config.hpp/cpp`
- `src/stats/stats_printer.hpp/cpp`
- `src/stats/port_stats.hpp`

---

## 预期成果

| 指标 | 当前 | 重构后 | 改善 |
|------|------|--------|------|
| 目录数 | 9 | 5 | -44% |
| 头文件数 | 17 | 12 | -29% |
| 总代码行 | 9477 | ~4500 | -52% |
| 最大文件 | 712行 | ~200行 | -72% |

---

## 验证方法

1. 所有单元/集成/系统测试通过
2. 性能与原始l2fwd相当（误差<10%）
3. 代码行数减少50%以上

---

## 执行策略

此重构计划可以并行执行：

### 可并行任务组
- **组1（无依赖）**：T027, T028, T029, T031, T032 - 可同时启动
- **组2（依赖组1）**：T030 - 依赖 T027
- **组3（依赖组1+2）**：T033 - 依赖 T027-T032
- **组4（依赖组3）**：T034 - 依赖 T033
- **组5（依赖组4）**：T035 - 依赖 T034

### 推荐并行方案
使用 TeamCreate 创建团队，分配独立任务给不同 agent：
- Agent 1: T027 (PortPairMapper)
- Agent 2: T028 (LcoreQueueConf)
- Agent 3: T029 (L2fwdMainLoop)
- Agent 4: T031 (简化 LcoreScheduler)
- Agent 5: T032 (AppContext)
