# DPDK l2fwd C++ 重构项目

基于 DPDK 的 L2 转发应用 C++17 重构实现。

## 项目概述

本项目是对 DPDK 官方 l2fwd 示例的 C++ 重构，旨在展示现代 C++ 实践与高性能数据面开发的结合。

### 主要特性

- **现代 C++17**：使用 RAII、智能指针、异常安全等现代特性
- **模块化设计**：清晰的模块边界，便于测试和维护
- **混合异常策略**：数据面禁止异常（noexcept），控制面允许异常
- **完整测试覆盖**：单元测试、集成测试、系统测试分层设计

## 环境要求

### 软件要求

| 组件 | 版本要求 |
|------|----------|
| DPDK | ≥ 20.11 |
| GCC | ≥ 9.0 |
| CMake | ≥ 3.16 |
| Google Test | ≥ 1.10 |

### 硬件要求

| 组件 | 要求 |
|------|------|
| CPU | 多核（推荐 4+ 核心） |
| 内存 | 4GB+ |
| 网卡 | 支持 DPDK（推荐 Mellanox） |
| 大页内存 | 2GB（1024 x 2MB） |

## 快速开始

### 1. 项目初始化

```bash
# 克隆项目
cd /path/to/l2fwd-refact

# 初始化项目（检查依赖、配置、编译）
./scripts/init.sh
```

### 2. 配置硬件环境（需要 root 权限）

```bash
# 配置大页内存、CPU 隔离、VFIO 等
sudo ./scripts/setup_env.sh

# 持久化配置（可选，写入配置文件）
sudo PERSIST_CONFIG=true ./scripts/setup_env.sh
```

### 3. 验证硬件环境

```bash
# 检查硬件配置状态
./scripts/verify_hardware.sh
```

### 4. 运行测试

```bash
# 单元测试（无硬件依赖）
./scripts/run_tests.sh unit

# 集成测试（部分依赖 DPDK）
./scripts/run_tests.sh integration

# 系统测试（需要真实硬件）
./scripts/run_tests.sh system

# 所有测试
./scripts/run_tests.sh all
```

### 5. 运行程序

```bash
# 基本运行（2 端口转发）
sudo ./build/src/l2fwd -l 2-3 -n 4 -- -p 0x3

# 带统计打印
sudo ./build/src/l2fwd -l 2-3 -n 4 -- -p 0x3 -T 1

# 查看帮助
sudo ./build/src/l2fwd -- -h
```

## 目录结构

```
l2fwd-refact/
├── .refactor/              # 项目管理文件
│   ├── prog_standards.md   # 编程规范
│   ├── tasks.json          # 任务列表
│   ├── progress.md         # 进度记录
│   ├── agent_guide.md      # Agent 行为指南
│   └── subagent_roles.json # Subagent 角色定义
├── cmake/                  # CMake 模块
│   └── FindDPDK.cmake      # DPDK 查找模块
├── scripts/                # 辅助脚本
│   ├── init.sh             # 项目初始化
│   ├── setup_env.sh        # 环境配置
│   ├── cleanup_env.sh      # 环境清理
│   ├── run_tests.sh        # 测试运行
│   └── verify_hardware.sh  # 硬件验证
├── src/                    # 源代码
│   ├── common/             # 公共类型和工具
│   ├── cli/                # 命令行解析
│   ├── config/             # 配置管理
│   ├── signal/             # 信号处理
│   ├── stats/              # 统计打印
│   ├── dpdk/               # DPDK API 封装
│   ├── core/               # 核心业务模块
│   └── forwarding/         # 数据包转发
├── tests/                  # 测试代码
│   ├── unit/               # 单元测试
│   ├── integration/        # 集成测试
│   └── system/             # 系统测试
└── build/                  # 构建目录
```

## 环境配置详解

### 大页内存

```bash
# 配置 2GB 大页内存（1024 x 2MB）
echo 1024 | sudo tee /sys/kernel/mm/hugepages/hugepages-2048kB/nr_hugepages

# 挂载 hugetlbfs
sudo mkdir -p /dev/hugepages
sudo mount -t hugetlbfs nodev /dev/hugepages
```

### CPU 隔离

编辑 `/etc/default/grub`，添加内核参数：

```
GRUB_CMDLINE_LINUX_DEFAULT="... isolcpus=2-5"
```

更新 GRUB 并重启：

```bash
sudo update-grub
sudo reboot
```

### 网卡绑定

```bash
# 查看网卡状态
dpdk-devbind.py --status

# 绑定网卡到 vfio-pci（以 0000:01:00.0 为例）
sudo dpdk-devbind.py --bind=vfio-pci 0000:01:00.0
```

## 开发指南

### 编程规范

参见 [.refactor/prog_standards.md](.refactor/prog_standards.md)

关键规范：
- **命名**：统一使用 snake_case
- **异常**：数据面禁止异常（noexcept），控制面允许异常
- **内存**：使用 RAII 和智能指针
- **auto**：仅用于 lambda、迭代器、结构化绑定

### 任务追踪

参见 [.refactor/tasks.json](.refactor/tasks.json)

19 个任务，分为 6 个阶段：
- Phase 0：项目基础设施（3 个任务）
- Phase 1：控制面模块（4 个任务）
- Phase 2：DPDK 封装层（3 个任务）
- Phase 3：核心业务模块（4 个任务）
- Phase 4：数据面模块（2 个任务）
- Phase 5：集成与测试（3 个任务）

### 测试策略

| 测试类型 | 环境 | 运行命令 |
|----------|------|----------|
| 单元测试 | 无硬件依赖 | `./scripts/run_tests.sh unit` |
| 集成测试 | 部分 DPDK | `./scripts/run_tests.sh integration` |
| 系统测试 | 真实硬件 | `./scripts/run_tests.sh system` |

## 清理环境

```bash
# 释放大页内存
sudo ./scripts/cleanup_env.sh

# 完全清理（包括卸载 hugetlbfs、VFIO 等）
sudo ./scripts/cleanup_env.sh --all
```

## 常见问题

### Q: 编译时找不到 DPDK

确保 DPDK 已安装并配置 `PKG_CONFIG_PATH`：

```bash
export PKG_CONFIG_PATH=/usr/local/lib/pkgconfig:$PKG_CONFIG_PATH
```

### Q: 运行时提示 "No hugepages reserved"

运行环境配置脚本：

```bash
sudo ./scripts/setup_env.sh
```

### Q: 网卡无法绑定到 DPDK

1. 确保网卡支持 DPDK
2. 确保 VFIO 模块已加载
3. 确保网卡未被内核驱动占用

```bash
# 卸载内核驱动
sudo rmmod mlx5_core
# 绑定到 vfio-pci
sudo dpdk-devbind.py --bind=vfio-pci <pci-address>
```

## 许可证

BSD-3-Clause

## 参考

- [DPDK 官方文档](https://doc.dpdk.org/)
- [DPDK l2fwd 示例](https://doc.dpdk.org/guides/sample_app_ug/l2_forward.html)
