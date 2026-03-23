# DPDK l2fwd C++ 重构项目 - CLAUDE.md

> 本文件记录项目物理环境信息和使用指南，供 Claude Code 会话参考。

---

## 项目概述

这是一个将 DPDK l2fwd 示例程序从 C 重构为 C++ 的项目，采用现代 C++17 特性和 RAII 模式。

**当前进度**: 95% (19/20 任务完成)

---

## 物理环境

### 主机信息

| 项目 | 配置 |
|------|------|
| 主机名 | sunrise-cave |
| 操作系统 | Linux 6.8.0-106-generic |
| CPU | 24 核心 (0-23) |
| 架构 | x86_64 |

### 网络接口

| 接口 | PCI 地址 | 驱动 | 用途 | DPDK 可用 |
|------|----------|------|------|-----------|
| wlp6s0 | 0000:06:00.0 | iwlwifi | **AX210 WiFi (管理接口)** | ❌ 不适用 |
| enp7s0 | 0000:07:00.0 | r8169 | RTL8125 2.5GbE | ⚠️ 不推荐 |
| enp8s0f0np0 | 0000:08:00.0 | mlx5_core / vfio-pci | **Mellanox CX4 Lx Port 0** | ✅ **推荐** |
| enp8s0f1np1 | 0000:08:00.1 | mlx5_core / vfio-pci | **Mellanox CX4 Lx Port 1** | ✅ **推荐** |

### DPDK 专用网卡: Mellanox ConnectX-4 Lx

| 属性 | 值 |
|------|-----|
| 型号 | MT27710 Family [ConnectX-4 Lx] |
| PCI 地址 | 08:00.0, 08:00.1 |
| 端口数 | 2 (双端口) |
| 速率 | 25 Gbps |
| MAC 地址 | e8:eb:d3:90:3c:0f, e8:eb:d3:90:3c:10 |
| 支持模式 | 1GbE, 10GbE, 25GbE (CR/KR/SR) |
| 物理连接 | 光纤直连 (Port 0 ↔ Port 1) |

**重要**: 这两个端口通过光纤直连，适合 L2 转发回环测试。

### DPDK 环境配置

| 项目 | 配置 | 状态 |
|------|------|------|
| DPDK 版本 | 25.11.0 | ✅ 已安装 |
| DPDK 路径 | /home/zqc/.local/dpdk-25.11 | ✅ 已确认 |
| 大页内存 | 1024 x 2MB = 2GB | ✅ 已配置 |
| hugetlbfs | /dev/hugepages | ✅ 已挂载 |
| IOMMU | VT-d (24 组) | ✅ 已启用 |
| VFIO 模块 | vfio-pci | ✅ 可用 |
| CPU 隔离 | isolcpus=2-5 | ⚠️ 未配置 (需修改 GRUB) |

---

## 使用指南

### 环境变量

```bash
# DPDK 25.11 PKG_CONFIG
export PKG_CONFIG_PATH=$HOME/.local/dpdk-25.11/lib/x86_64-linux-gnu/pkgconfig:$PKG_CONFIG_PATH
```

### 构建项目

```bash
# 配置
cmake --preset=default

# 编译
cmake --build --preset=default

# 运行单元测试
./build/unit_tests
```

### 网卡绑定操作

```bash
# 查看状态
./scripts/bind_nic.sh status

# 绑定到 DPDK (需要 sudo)
sudo ./scripts/bind_nic.sh bind

# 解绑到内核 (需要 sudo)
sudo ./scripts/bind_nic.sh unbind
```

### 运行 L2 转发应用

```bash
# 确保 Mellanox 网卡已绑定到 vfio-pci
sudo ./scripts/bind_nic.sh bind

# 运行应用
./build/l2fwd -l 2-3 -n 4 -a 08:00.0 -a 08:00.1 -- -p 0x3
```

**参数说明**:
- `-l 2-3`: 使用 lcore 2 和 3
- `-n 4`: 4 个内存通道
- `-a 08:00.0 -a 08:00.1`: 指定两个 DPDK 网卡
- `-- -p 0x3`: 端口掩码 (端口 0 和 1)

### 环境配置脚本

```bash
# 配置大页内存和 VFIO 模块
sudo ./scripts/setup_env.sh

# 清理环境
sudo ./scripts/cleanup_env.sh
```

---

## 编程规范

### 命名风格

- 使用 **snake_case** (遵循 STL 和 Linux 内核风格)
- 类型别名: `port_id`, `queue_id`, `lcore_id`
- 常量: `MAX_PORTS`, `INVALID_PORT_ID`

### 数据面 vs 控制面

| 特性 | 数据面 | 控制面 |
|------|--------|--------|
| 异常 | ❌ 禁止 (noexcept) | ✅ 允许 |
| 函数位置 | `src/forwarding/` | 其他模块 |
| 性能要求 | 低延迟、高吞吐 | 可读性优先 |

### 禁止事项

- ❌ C 风格类型转换
- ❌ `auto` (除 lambda/迭代器/结构化绑定)
- ❌ C++20 特性
- ❌ 未初始化的成员变量

---

## 常见问题

### Q: 如何恢复网卡到内核驱动？

```bash
sudo ./scripts/bind_nic.sh unbind
```

### Q: 运行 DPDK 应用报 "Permission denied"？

确保：
1. 大页内存已配置: `cat /proc/meminfo | grep Huge`
2. VFIO 模块已加载: `lsmod | grep vfio`
3. 网卡已绑定: `./scripts/bind_nic.sh status`

### Q: 如何配置 CPU 隔离？

```bash
# 编辑 GRUB 配置
sudo nano /etc/default/grub

# 在 GRUB_CMDLINE_LINUX_DEFAULT 中添加
GRUB_CMDLINE_LINUX_DEFAULT="... isolcpus=2-5"

# 更新 GRUB
sudo update-grub

# 重启
sudo reboot
```

---

## 相关文件

| 文件 | 用途 |
|------|------|
| `.refactor/tasks.json` | 任务列表定义 |
| `.refactor/progress.md` | 项目进度记录 |
| `.refactor/agent_guide.md` | Agent 行为指南 |
| `.refactor/prog_standards.md` | 编程规范 |
| `scripts/setup_env.sh` | 环境配置脚本 |
| `scripts/bind_nic.sh` | 网卡绑定脚本 |
| `scripts/run_tests.sh` | 测试运行脚本 |
