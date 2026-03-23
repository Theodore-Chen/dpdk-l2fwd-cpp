#!/bin/bash
#
# DPDK NIC 绑定/解绑脚本
# 用于将网卡在内核驱动和 DPDK vfio-pci 驱动之间切换
#
# 用法:
#   ./scripts/bind_nic.sh bind      # 绑定 Mellanox 网卡到 vfio-pci
#   ./scripts/bind_nic.sh unbind    # 解绑，恢复到内核驱动
#   ./scripts/bind_nic.sh status    # 查看当前状态
#

set -e

# ============================================================================
# 配置
# ============================================================================

# DPDK 安装路径
DPDK_PATH="${HOME}/.local/dpdk-25.11"
DPDK_DEVBIND="${DPDK_PATH}/bin/dpdk-devbind.py"

# Mellanox ConnectX-4 Lx 网卡 PCI 地址
MELLANOX_PORTS=("0000:08:00.0""0000:08:00.1")

# 内核驱动名称
KERNEL_DRIVER="mlx5_core"

# DPDK 驱动名称
DPDK_DRIVER="vfio-pci"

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
        *)
            echo "用法: $0 {bind|unbind|status}"
            echo ""
            echo "命令:"
            echo "  bind    - 绑定 Mellanox 网卡到 DPDK vfio-pci 驱动"
            echo "  unbind  - 解绑网卡，恢复到内核 mlx5_core 驱动"
            echo "  status  - 查看当前网卡绑定状态"
            echo ""
            echo "示例:"
            echo "  sudo $0 bind      # 绑定到 DPDK"
            echo "  sudo $0 unbind    # 恢复到内核驱动"
            echo "  $0 status         # 查看状态"
            exit 1
            ;;
    esac
}

main "$@"
