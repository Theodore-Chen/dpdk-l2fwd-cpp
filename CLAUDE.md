# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

---

## 项目概述

DPDK l2fwd C++ 重构项目 - 将 DPDK 官方 l2fwd 示例从 C 重构为现代 C++17。

**当前状态**: Phase 9 测试完善中 (56/60 任务, 93%)

| 指标 | 状态 |
|------|------|
| 源代码行数 | 6,873 行 |
| 头文件数 | 15 个 |
| 目录数 | 6 个 |
| throw/try/catch | 0 ✅ |
| 单元测试 | 269 通过 / 10 跳过 / 0 失败 |
| 系统测试 | 5/5 通过 |

**Phase 9 进度** (测试完善):
- ✅ T060: 修复 LcoreScheduler 测试失败
- ✅ T061: 添加真实网卡系统测试
- 🔄 T062-T066: 测试覆盖完善 (待完成)

---

## 常用命令

### 构建和测试

```bash
# 配置项目
cmake --preset=default          # Release 构建
cmake --preset=debug            # Debug 构建
cmake --preset=asan             # AddressSanitizer
cmake --preset=tsan             # ThreadSanitizer
cmake --preset=noexcept         # 无异常构建（验证）

# 编译
cmake --build --preset=default

# 运行测试
./build/unit_tests              # 单元测试
./build/system_tests            # 系统测试（需要大页内存）
ctest --preset=unit             # 使用 ctest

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
├── common/             # 基础类型、常量、日志、Result 类型、信号处理
│   ├── types.hpp       # 类型别名 (port_id, queue_id 等)
│   ├── constants.hpp   # 常量定义
│   ├── logger.hpp      # 日志宏
│   ├── result.hpp      # Result<T, E> 错误处理类型
│   └── signal_handler.* # 信号处理（SIGINT/SIGTERM）
├── cli/
│   └── arg_parser.*    # 命令行解析
├── dpdk/
│   └── eal_init.*      # EAL 初始化封装
├── core/               # 核心业务模块
│   ├── port_manager.*       # 端口初始化和管理
│   ├── mempool_manager.*    # 内存池管理
│   ├── lcore_scheduler.*    # lcore 分配和任务调度
│   ├── lcore_queue_conf.*   # lcore 队列配置
│   ├── port_pair_mapper.*   # 端口对映射
│   └── tx_buffer.*          # TX 缓冲区
├── forwarding/
│   └── l2fwd_main_loop.*    # L2 转发主循环
└── main.cpp            # 应用入口
```

> **架构亮点**：Phase 8 重构后，所有模块使用 `Result<T, E>` 替代异常，目录结构精简为 6 个模块。

### 初始化流程（main.cpp）

1. **ArgParser** - 解析命令行参数，分离 EAL 参数和应用参数
2. **EalInitializer** - RAII 风格 EAL 初始化
3. **SignalHandler** - 注册 SIGINT/SIGTERM 处理
4. **MempoolManager** - 创建共享内存池
5. **PortManager** - 初始化并启动端口
6. **LcoreQueueConf** - 配置 lcore 到端口的映射
7. **L2fwdMainLoop** - 创建转发主循环
8. **LcoreScheduler** - 在 worker lcore 上启动转发任务
9. **主循环** - 等待关闭信号

### 错误处理策略

**使用 Result<T, E> 替代异常**：

```cpp
// 所有可能失败的操作返回 Result
result< AppConfig, ArgParseError> ArgParser::parse(int argc, char* const argv[]);
result<void, EalError> EalInitializer::create(int argc, char* const argv[]);
result<void, PortError> PortManager::init_port(port_id id);

// 调用方使用 Result API
auto parse_result = ArgParser::parse(argc, argv);
if (!parse_result.is_ok()) {
    std::cerr << "解析失败: " << parse_result.unwrap_err().message << std::endl;
    return 1;
}
AppConfig config = parse_result.unwrap();
```

### 数据面 vs 控制面

| 特性 | 数据面 (`src/forwarding/`) | 控制面 (其他模块) |
|------|---------------------------|------------------|
| 异常 | ❌ 禁止 | ❌ 禁止（使用 Result） |
| 性能 | 低延迟、高吞吐 | 可读性优先 |
| 错误处理 | 返回值/Result | Result<T, E> |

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

### 错误处理

**使用 Result<T, E> 类型**：
```cpp
// 定义错误类型
enum class PortError {
    invalid_port_id,
    configuration_failed,
    start_failed
};

// 返回 Result
result<void, PortError> init_port(port_id id) {
    if (!is_valid_port(id)) {
        return err<PortError>(PortError::invalid_port_id);
    }
    // ...
    return ok();  // 成功
}
```

### 禁止事项

- ❌ C 风格类型转换：`(type)value`
- ❌ C++20 特性
- ❌ 未初始化的成员变量
- ❌ 魔鬼数字
- ❌ throw/try/catch 关键字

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
