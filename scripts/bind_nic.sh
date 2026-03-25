#!/bin/bash
#
# DPDK NIC 绑定/解绑脚本
# 用于将网卡在内核驱动和 DPDK vfio-pci 驱动之间切换
#
# 用法:
#   ./scripts/bind_nic.sh bind      # 绑定 Mellanox 网卡到 vfio-pci，并配置权限
#   ./scripts/bind_nic.sh unbind    # 解绑，恢复到内核驱动，并移除权限配置
#   ./scripts/bind_nic.sh status    # 查看当前状态
#   ./scripts/bind_nic.sh setup     # 仅配置权限（Mellanox 网卡推荐）
#
# 权限说明:
#   bind 时会创建 udev 规则 (/etc/udev/rules.d/99-dpdk-vfio.rules)
#   允许非 root 用户访问 vfio 设备，可以直接运行 DPDK 测试
#   unbind 时会自动移除该规则
#
# Mellanox 网卡说明:
#   Mellanox ConnectX 系列网卡推荐使用内核 mlx5_core 驱动（Verbs 模式）
#   不需要绑定到 vfio-pci，只需运行 setup 配置大页内存等环境
#   如果已绑定到 vfio-pci，运行 unbind 恢复即可
#

set -e

# ============================================================================
# 配置
# ============================================================================

# 获取实际用户的 home 目录（处理 sudo 情况）
if [[ -n "$SUDO_USER" ]]; then
    REAL_HOME=$(getent passwd "$SUDO_USER" | cut -d: -f6)
else
    REAL_HOME="$HOME"
fi

# DPDK 安装路径（使用实际用户路径，而非 root）
DPDK_PATH="${REAL_HOME}/.local/dpdk-25.11"
DPDK_DEVBIND="${DPDK_PATH}/bin/dpdk-devbind.py"

# Mellanox ConnectX-4 Lx 网卡 PCI 地址
MELLANOX_PORTS=("0000:08:00.0" "0000:08:00.1")

# 内核驱动名称
KERNEL_DRIVER="mlx5_core"

# DPDK 驱动名称
DPDK_DRIVER="vfio-pci"

# VFIO udev 规则文件（允许非 root 用户访问 vfio 设备）
VFIO_UDEV_RULES_FILE="/etc/udev/rules.d/99-dpdk-vfio.rules"

# 颜色输出
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# ============================================================================
# 辅助函数
# ============================================================================

log_info() {
    echo -e "${BLUE}[INFO]${NC} $1"
}

log_success() {
    echo -e "${GREEN}[SUCCESS]${NC} $1"
}

log_warn() {
    echo -e "${YELLOW}[WARN]${NC} $1"
}

log_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

check_root() {
    if [[ $EUID -ne 0 ]]; then
        log_error "此脚本需要 root 权限，请使用 sudo 运行"
        exit 1
    fi
}

check_dpdk_devbind() {
    if [[ ! -f "$DPDK_DEVBIND" ]]; then
        log_error "找不到 dpdk-devbind.py: $DPDK_DEVBIND"
        log_error "请确保 DPDK 已安装到 $DPDK_PATH"
        exit 1
    fi
}

get_interface_name() {
    local pci_addr=$1
    local iface=""
    for i in /sys/class/net/*; do
        if [[ -L "$i/device" ]] && [[ "$(readlink -f "$i/device")" == *"$pci_addr"* ]]; then
            iface=$(basename "$i")
            break
        fi
    done
    echo "$iface"
}

get_current_driver() {
    local pci_addr=$1
    local driver=""
    if [[ -L "/sys/bus/pci/devices/$pci_addr/driver" ]]; then
        driver=$(basename "$(readlink "/sys/bus/pci/devices/$pci_addr/driver")")
    fi
    echo "$driver"
}

# ============================================================================
# VFIO 权限管理
# ============================================================================

setup_vfio_permissions() {
    log_info "配置 VFIO 设备权限（允许非 root 用户访问）..."

    # 创建 udev 规则
    cat > "$VFIO_UDEV_RULES_FILE" << 'EOF'
# 允许所有用户访问 vfio 设备（DPDK 测试用）
KERNEL=="vfio", MODE="0666"
SUBSYSTEM=="vfio", MODE="0666"
EOF

    # 重新加载 udev 规则
    udevadm control --reload-rules
    udevadm trigger

    # 立即修改现有设备权限（udev trigger 可能需要时间）
    for dev in /dev/vfio/*; do
        if [[ -e "$dev" ]] && [[ -c "$dev" ]]; then
            chmod 666 "$dev" 2>/dev/null || true
        fi
    done

    log_success "VFIO 权限配置完成"
    log_info "udev 规则已写入: $VFIO_UDEV_RULES_FILE"
}

remove_vfio_permissions() {
    if [[ -f "$VFIO_UDEV_RULES_FILE" ]]; then
        log_info "移除 VFIO 权限配置..."
        rm -f "$VFIO_UDEV_RULES_FILE"
        udevadm control --reload-rules
        log_success "VFIO 权限配置已移除"
    else
        log_info "未找到 VFIO 权限配置文件，跳过"
    fi
}

# ============================================================================
# 状态查询
# ============================================================================

show_status() {
    echo ""
    echo "=========================================="
    echo "  DPDK NIC 绑定状态"
    echo "=========================================="
    echo ""

    "$DPDK_DEVBIND" --status

    echo ""
    echo "=========================================="
    echo "  Mellanox ConnectX-4 Lx 详细状态"
    echo "=========================================="

    for port in "${MELLANOX_PORTS[@]}"; do
        echo ""
        echo "--- $port ---"
        local driver=$(get_current_driver "$port")
        local iface=$(get_interface_name "$port")

        echo "  内核接口名: ${iface:-N/A (已绑定到 DPDK)}"
        echo "  当前驱动:   ${driver:-无}"

        if [[ -n "$iface" ]]; then
            local carrier=$(cat "/sys/class/net/$iface/carrier" 2>/dev/null || echo "N/A")
            local operstate=$(cat "/sys/class/net/$iface/operstate" 2>/dev/null || echo "N/A")
            echo "  链路状态:   $operstate"
            echo "  Carrier:    $carrier"
        fi
    done

    echo ""
}

# ============================================================================
# 绑定到 DPDK (vfio-pci)
# ============================================================================

bind_to_dpdk() {
    check_root

    echo ""
    echo "=========================================="
    echo "  绑定网卡到 DPDK (vfio-pci)"
    echo "=========================================="
    echo ""

    # 检查 VFIO 模块
    log_info "检查 VFIO 模块..."
    if ! lsmod | grep -q "^vfio_pci"; then
        log_info "加载 VFIO 模块..."
        modprobe vfio
        modprobe vfio_iommu_type1
        modprobe vfio-pci
        log_success "VFIO 模块加载成功"
    else
        log_success "VFIO 模块已加载"
    fi

    for port in "${MELLANOX_PORTS[@]}"; do
        local driver=$(get_current_driver "$port")
        local iface=$(get_interface_name "$port")

        echo ""
        log_info "处理端口: $port"

        # 检查是否已经绑定到 vfio-pci
        if [[ "$driver" == "$DPDK_DRIVER" ]]; then
            log_warn "$port 已经绑定到 $DPDK_DRIVER，跳过"
            continue
        fi

        # 关闭内核接口
        if [[ -n "$iface" ]]; then
            log_info "关闭内核接口: $iface"
            ip link set "$iface" down 2>/dev/null || true
        fi

        # 绑定到 vfio-pci
        log_info "绑定 $port 到 $DPDK_DRIVER..."
        "$DPDK_DEVBIND" -b "$DPDK_DRIVER" "$port"
        log_success "$port 已绑定到 $DPDK_DRIVER"
    done

    echo ""
    log_success "所有端口绑定完成"

    # 配置 VFIO 权限（允许非 root 用户运行 DPDK）
    setup_vfio_permissions

    show_status
}

# ============================================================================
# 解绑到内核驱动
# ============================================================================

unbind_to_kernel() {
    check_root

    echo ""
    echo "=========================================="
    echo "  解绑网卡到内核驱动 ($KERNEL_DRIVER)"
    echo "=========================================="
    echo ""

    for port in "${MELLANOX_PORTS[@]}"; do
        local driver=$(get_current_driver "$port")

        echo ""
        log_info "处理端口: $port"

        # 检查是否已经使用内核驱动
        if [[ "$driver" == "$KERNEL_DRIVER" ]]; then
            log_warn "$port 已经使用 $KERNEL_DRIVER，跳过"
            continue
        fi

        # 解绑到内核驱动
        log_info "解绑 $port 到 $KERNEL_DRIVER..."
        "$DPDK_DEVBIND" -b "$KERNEL_DRIVER" "$port"
        log_success "$port 已解绑到 $KERNEL_DRIVER"
    done

    # 等待接口初始化
    sleep 1

    # 启用接口
    for port in "${MELLANOX_PORTS[@]}"; do
        local iface=$(get_interface_name "$port")
        if [[ -n "$iface" ]]; then
            log_info "启用内核接口: $iface"
            ip link set "$iface" up 2>/dev/null || true
        fi
    done

    echo ""
    log_success "所有端口解绑完成"

    # 移除 VFIO 权限配置
    remove_vfio_permissions

    show_status
}

# ============================================================================
# 主函数
# ============================================================================

main() {
    check_dpdk_devbind

    case "${1:-status}" in
        bind)
            bind_to_dpdk
            ;;
        unbind)
            unbind_to_kernel
            ;;
        status)
            show_status
            ;;
        setup)
            # 仅配置权限，不绑定网卡（Mellanox Verbs 模式推荐）
            check_root
            setup_vfio_permissions
            echo ""
            log_info "Mellanox 网卡使用 Verbs 模式，无需绑定到 vfio-pci"
            log_info "现在可以直接运行 DPDK 程序（使用 -a 参数指定 PCI 地址）"
            show_status
            ;;
        *)
            echo "用法: $0 {bind|unbind|status|setup}"
            echo ""
            echo "命令:"
            echo "  bind    - 绑定 Mellanox 网卡到 DPDK vfio-pci 驱动"
            echo "            并配置 vfio 设备权限（允许非 root 用户访问）"
            echo "  unbind  - 解绑网卡，恢复到内核 mlx5_core 驱动"
            echo "            并移除 vfio 权限配置"
            echo "  status  - 查看当前网卡绑定状态"
            echo "  setup   - 仅配置权限，不绑定网卡"
            echo "            （Mellanox Verbs 模式推荐）"
            echo ""
            echo "示例:"
            echo "  sudo $0 bind      # 绑定到 DPDK + 配置权限"
            echo "  sudo $0 unbind    # 恢复到内核驱动 + 移除权限"
            echo "  sudo $0 setup     # 仅配置权限（Mellanox 推荐）"
            echo "  $0 status         # 查看状态（不需要 sudo）"
            echo ""
            echo "权限配置:"
            echo "  bind 时创建: /etc/udev/rules.d/99-dpdk-vfio.rules"
            echo "  该规则允许非 root 用户运行 DPDK 程序"
            echo ""
            echo "Mellanox 网卡:"
            echo "  推荐使用 Verbs 模式（内核 mlx5_core 驱动）"
            echo "  运行 'sudo $0 setup' 配置权限后即可使用"
            exit 1
            ;;
    esac
}

main "$@"
