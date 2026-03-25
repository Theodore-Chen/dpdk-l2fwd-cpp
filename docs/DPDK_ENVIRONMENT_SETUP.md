# DPDK 25.11 + Mellanox ConnectX-4 Lx 环境配置指南

本文档记录了在 Ubuntu 24.04 + 内核 6.8 环境下，配置 DPDK 25.11 与 Mellanox ConnectX-4 Lx 网卡的完整流程。

---

## 硬件环境

| 项目 | 配置 |
|------|------|
| 网卡型号 | Mellanox ConnectX-4 Lx (MCX4121A-ACA_Ax) |
| PCI 地址 | 08:00.0 (Port 0), 08:00.1 (Port 1) |
| 固件版本 | 14.32.1908 |
| 链路类型 | 25GbE dual-port SFP28 |
| 物理连接 | Port 0 ↔ Port 1 直连（回环测试） |

---

## 软件环境

| 项目 | 版本 |
|------|------|
| 操作系统 | Ubuntu 24.04 LTS |
| 内核版本 | 6.8.0-106-generic |
| DPDK | 25.11.0 (安装到 ~/.local/dpdk-25.11) |
| MLNX_OFED | 24.10-3.2.5.0 LTS |

---

## 问题 1: DevX TIS 创建失败

### 症状

```
mlx5_common: DevX create TIS failed errno=121 status=0x3 syndrome=0x6a6678
mlx5_net: Failed to create TIS 0/0 for device mlx5_0
mlx5_net: TIS allocation failure
```

### 根因

**上游内核驱动 + rdma-core 对 ConnectX-4 Lx 的 DevX 支持不完整**

即使固件中 `UCTX_EN=1` 已启用，Ubuntu 24.04 自带的上游 `mlx5_core` 驱动和 `rdma-core 50.0` 库无法正确处理 DPDK 的 DevX TIS 创建请求。

### 解决方案

**安装 MLNX_OFED 替换上游驱动**

---

## MLNX_OFED 安装流程

### Step 1: 下载 ISO

```bash
# 下载地址 (选择 Ubuntu 24.04 x86_64)
wget https://content.mellanox.com/ofed/MLNX_OFED-24.10-3.2.5.0/MLNX_OFED_LINUX-24.10-3.2.5.0-ubuntu24.04-x86_64.iso
```

### Step 2: 挂载并安装

```bash
# 挂载 ISO
sudo mkdir -p /mnt/mlnx_ofed
sudo mount -o ro,loop MLNX_OFED_LINUX-24.10-3.2.5.0-ubuntu24.04-x86_64.iso /mnt/mlnx_ofed

# 安装 (带 DPDK 支持)
cd /mnt/mlnx_ofed
sudo ./mlnxofedinstall --dpdk --force

# 如果内核不兼容，添加 --add-kernel-support
# sudo ./mlnxofedinstall --dpdk --force --add-kernel-support
```

### Step 3: 重启驱动

```bash
sudo /etc/init.d/openibd restart
```

### Step 4: 验证安装

```bash
# 检查 MLNX_OFED 版本
ofed_info -s
# 预期输出: MLNX_OFED_LINUX-24.10-3.2.5.0

# 检查 RDMA 设备
ibv_devinfo
# 应该看到 mlx5_0 和 mlx5_1

# 检查 DevX 支持 (关键!)
ls -la /sys/class/infiniband/mlx5_0/device/devx
# 应该显示: /sys/class/infiniband/mlx5_0/device/devx
```

---

## 重要: MLNX_OFED 安装后必须重启

### 症状

MLNX_OFED 安装后，DevX 文件不存在：
```
ls: cannot access '/sys/class/infiniband/mlx5_0/device/devx': No such file or directory
```

DPDK 启动失败：
```
mlx5_common: DevX create TIS failed errno=121 status=0x3 syndrome=0x6a6678
```

### 根因

**固件设置需要系统重启才能生效**

MLNX_OFED 安装过程中会更新固件配置（如 `UCTX_EN=1`），但这些设置需要系统重启才能被固件加载。

### 解决方案

**安装 MLNX_OFED 后必须重启系统**

```bash
# 验证脚本
./scripts/verify_devx_after_reboot.sh

# 重启系统
sudo reboot
```

### 重启后验证

```bash
# 检查 DevX 文件是否存在
ls -la /sys/class/infiniband/mlx5_0/device/devx
# 应该显示: /sys/class/infiniband/mlx5_0/device/devx

# 运行验证脚本
./scripts/verify_devx_after_reboot.sh
```

### 备选方案：使用 Verbs 模式

如果重启后 DevX 仍然不可用，可以禁用 DevX flow engine：

```bash
./build/l2fwd -l 2-3 -n 4 \
  -a 0000:08:00.0,dv_flow_en=0 \
  -a 0000:08:00.1,dv_flow_en=0 \
  -- -p 0x3
```

---

## 问题 2: libmana.so 缺失

### 症状

```
EAL: libmana.so.1: cannot open shared object file: No such file or directory
EAL: Cannot init plugins
```

### 根因

**DPDK 25.11 编译时启用了 MANA 驱动（Azure 网卡），但 MLNX_OFED 不提供 libmana**

- `libmana` 是微软为 Azure 虚拟网卡开发的库
- DPDK 25.11 尝试加载所有编译时的驱动插件
- NVIDIA 只提供自己的驱动，不会捆绑竞争对手的库

### 解决方案选项

| 方案 | 复杂度 | 推荐度 |
|------|--------|--------|
| A. 重新编译 DPDK，禁用 MANA | 中 | ⭐⭐⭐ |
| B. 创建 libmana stub 库 | 低 | ⭐⭐ |
| C. 使用 Verbs 模式（不用 DevX） | 低 | ⭐ (性能较低) |

---

## 方案 A: 重新编译 DPDK（推荐）

### 完整编译脚本

```bash
#!/bin/bash
# File: scripts/build_dpdk_mlx5_only.sh
# Purpose: 编译 DPDK 25.11，仅启用 MLX5 驱动，禁用不需要的驱动

set -e

DPDK_VERSION="25.11"
DPDK_URL="https://fast.dpdk.org/rel/dpdk-${DPDK_VERSION}.tar.xz"
INSTALL_PREFIX="$HOME/.local/dpdk-${DPDK_VERSION}"
BUILD_DIR="/tmp/dpdk-build"

echo "=== DPDK ${DPDK_VERSION} 编译脚本（仅 MLX5 驱动）==="

# 1. 下载
if [ ! -f "/tmp/dpdk-${DPDK_VERSION}.tar.xz" ]; then
    echo "[1/5] 下载 DPDK..."
    wget -O /tmp/dpdk-${DPDK_VERSION}.tar.xz "$DPDK_URL"
else
    echo "[1/5] DPDK 已下载"
fi

# 2. 解压
echo "[2/5] 解压..."
rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
tar -xf "/tmp/dpdk-${DPDK_VERSION}.tar.xz"

# 3. 配置（关键：只启用 MLX5 驱动）
echo "[3/5] 配置 Meson..."
cd "dpdk-${DPDK_VERSION}"

# 禁用不需要的驱动，只保留 MLX5
meson setup build \
    --prefix="$INSTALL_PREFIX" \
    -Denable_drivers=net/mlx5 \
    -Ddisable_drivers=net/mana,net/bnxt,net/enic,net/i40e,net/ice,net/ixgbe,net/nfp,net/sfc,net/thunderx,net/txgbe \
    -Ddisable_apps=*

# 4. 编译
echo "[4/5] 编译 DPDK..."
ninja -C build -j$(nproc)

# 5. 安装
echo "[5/5] 安装 DPDK..."
ninja -C build install

# 6. 更新环境变量
echo ""
echo "=== 安装完成 ==="
echo "DPDK 安装路径: $INSTALL_PREFIX"
echo ""
echo "请添加以下内容到 ~/.bashrc:"
echo ""
echo "export PKG_CONFIG_PATH=$INSTALL_PREFIX/lib/x86_64-linux-gnu/pkgconfig:\$PKG_CONFIG_PATH"
echo "export LD_LIBRARY_PATH=$INSTALL_PREFIX/lib/x86_64-linux-gnu:\$LD_LIBRARY_PATH"
echo "export PATH=$INSTALL_PREFIX/bin:\$PATH"
```

---

## 方案 B: 创建 libmana Stub 库

如果不想重新编译 DPDK，可以创建一个 stub 库：

### Stub 库源码

```c
// File: /tmp/libmana_stub.c
// 最小化 stub 库，提供 DPDK 需要的符号

#include <stdint.h>
#include <stddef.h>

// MANA Direct Verbs API stubs
void manadv_init_obj(void *obj, void *type, int access) {
    (void)obj; (void)type; (void)access;
}

void manadv_destroy_obj(void *obj) {
    (void)obj;
}

void *manadv_alloc_obj(void *ctx, int type, size_t size) {
    (void)ctx; (void)type; (void)size;
    return NULL;
}

void manadv_free_obj(void *obj) {
    (void)obj;
}

int manadv_get_device_list(void **list, int *num) {
    (void)list;
    *num = 0;
    return 0;
}

void manadv_free_device_list(void **list) {
    (void)list;
}

int manadv_set_context_attr(void *ctx, int type, void *attr) {
    (void)ctx; (void)type; (void)attr;
    return 0;
}
```

### 编译和安装

```bash
# 编译
gcc -shared -fPIC -o libmana.so.1 /tmp/libmana_stub.c

# 安装
sudo cp libmana.so.1 /usr/lib/x86_64-linux-gnu/
sudo ldconfig

# 验证
ldconfig -p | grep libmana
```

---

## 完整环境验证脚本

```bash
#!/bin/bash
# File: scripts/verify_dpdk_env.sh
# Purpose: 验证 DPDK 环境配置

echo "=== DPDK 环境验证 ==="
echo ""

# 1. 检查 MLNX_OFED
echo "[1] MLNX_OFED 版本:"
ofed_info -s
echo ""

# 2. 检查 RDMA 设备
echo "[2] RDMA 设备:"
ibv_devinfo | grep -E "hca_id|transport|fw_ver|state"
echo ""

# 3. 检查 DevX 支持
echo "[3] DevX 支持:"
for dev in /sys/class/infiniband/mlx5_*/device/devx; do
    if [ -e "$dev" ]; then
        echo "  ✓ $(dirname $dev | xargs basename): DevX 已启用"
    else
        echo "  ✗ $(dirname $dev | xargs basename): DevX 未启用"
    fi
done
echo ""

# 4. 检查大页内存
echo "[4] 大页内存:"
grep HugePages /proc/meminfo
echo ""

# 5. 检查网卡状态
echo "[5] 网卡状态:"
for pci in 08:00.0 08:00.1; do
    driver=$(readlink /sys/bus/pci/devices/0000:$pci/driver 2>/dev/null | xargs basename)
    echo "  $pci: $driver"
done
echo ""

# 6. 检查 DPDK
echo "[6] DPDK 版本:"
pkg-config --modversion libdpdk 2>/dev/null || echo "  未找到 libdpdk pkg-config"
echo ""

# 7. 测试 DPDK EAL
echo "[7] DPDK EAL 测试:"
if command -v dpdk-testpmd &>/dev/null; then
    timeout 5 dpdk-testpmd -l 2-3 -n 4 -a 08:00.0 -a 08:00.1 -- -i 2>&1 | head -10
else
    echo "  dpdk-testpmd 未安装"
fi

echo ""
echo "=== 验证完成 ==="
```

---

## 快速参考命令

### 网卡绑定/解绑

```bash
# 绑定到 vfio-pci (使用 DPDK 驱动)
sudo ./scripts/bind_nic.sh bind

# 恢复到内核驱动
sudo ./scripts/bind_nic.sh unbind

# 查看状态
./scripts/bind_nic.sh status
```

### 大页内存配置

```bash
# 配置 2GB 大页内存
sudo ./scripts/setup_env.sh
```

### 运行 l2fwd

```bash
# 基本运行
./build/l2fwd -l 2-3 -n 4 -a 08:00.0 -a 08:00.1 -- -p 0x3

# 带统计打印
./build/l2fwd -l 2-3 -n 4 -a 08:00.0 -a 08:00.1 -- -p 0x3 -T 1

# 不更新 MAC 地址
./build/l2fwd -l 2-3 -n 4 -a 08:00.0 -a 08:00.1 -- -p 0x3 --no-mac-updating
```

---

## 故障排除

### 问题: DevX create TIS failed errno=121

**原因**: 使用上游内核驱动而非 MLNX_OFED

**解决**: 安装 MLNX_OFED (见上文)

### 问题: libmana.so.1 not found

**原因**: DPDK 编译时启用了 MANA 驱动但系统没有 libmana

**解决**: 方案 A（重新编译 DPDK）或 方案 B（创建 stub）

### 问题: 端口状态 DOWN

**原因**: 网络接口未启动

**解决**:
```bash
sudo ip link set enp8s0f0np0 up
sudo ip link set enp8s0f1np1 up
```

### 问题: Permission denied 访问 /dev/infiniband/

**原因**: 用户不在 rdma 组

**解决**:
```bash
sudo usermod -aG rdma $USER
# 重新登录
```

---

## 文件清单

| 文件 | 用途 |
|------|------|
| `scripts/bind_nic.sh` | 网卡绑定/解绑脚本 |
| `scripts/setup_env.sh` | 大页内存配置脚本 |
| `scripts/build_dpdk_mlx5_only.sh` | DPDK 编译脚本（仅 MLX5 驱动） |
| `scripts/verify_dpdk_env.sh` | DPDK 环境验证脚本 |
| `scripts/verify_devx_after_reboot.sh` | 重启后 DevX 验证脚本 |
| `docs/DPDK_ENVIRONMENT_SETUP.md` | 本文档 |
| `tests/system/test_l2fwd_hardware.cpp` | 硬件测试用例（待完成 T061）|

---

## 版本历史

| 日期 | 版本 | 说明 |
|------|------|------|
| 2026-03-25 | 1.0 | 初始版本，记录 DevX 和 libmana 问题解决方案 |
| 2026-03-25 | 1.1 | 添加系统重启要求和 DevX 验证步骤 |
