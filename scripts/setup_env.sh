#!/bin/bash
#
# DPDK l2fwd C++ 重构项目 - 环境配置脚本
#
# 功能（需要 root 权限）：
# 1. 配置大页内存：1024 x 2MB = 2GB
# 2. 配置 CPU 隔离：核心 2-5
# 3. 挂载 hugetlbfs
# 4. 加载 vfio-pci 内核模块
# 5. 验证配置
#
# 注意：此脚本需要 root 权限运行
#

set -e

# 颜色定义
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# 配置参数
HUGEPAGES_COUNT=1024          # 1024 x 2MB = 2GB
HUGEPAGES_SIZE="2048kB"       # 2MB 大页
ISOLATED_CPUS="2-5"           # 隔离的 CPU 核心
HUGETLBFS_MOUNT="/dev/hugepages"
HUGETLBFS_MODE="1777"         # 挂载权限模式：所有人可读写

# 打印函数
info() {
    echo -e "${GREEN}[INFO]${NC} $1"
}

warn() {
    echo -e "${YELLOW}[WARN]${NC} $1"
}

error() {
    echo -e "${RED}[ERROR]${NC} $1"
    exit 1
}

# 检查 root 权限
check_root() {
    if [[ $EUID -ne 0 ]]; then
        error "此脚本需要 root 权限，请使用 sudo 运行"
    fi
}

# 配置大页内存
configure_hugepages() {
    info "配置大页内存..."

    local hugepage_path="/sys/kernel/mm/hugepages/hugepages-${HUGEPAGES_SIZE}"
    local nr_hugepages_file="${hugepage_path}/nr_hugepages"

    if [[ ! -d "${hugepage_path}" ]]; then
        error "大页内存类型 ${HUGEPAGES_SIZE} 不支持"
    fi

    # 获取当前配置
    local current_count=$(cat "${nr_hugepages_file}")
    info "当前大页数量: ${current_count}"

    # 设置大页数量
    echo "${HUGEPAGES_COUNT}" > "${nr_hugepages_file}"

    # 验证设置
    local new_count=$(cat "${nr_hugepages_file}")
    if [[ ${new_count} -ne ${HUGEPAGES_COUNT} ]]; then
        error "大页内存配置失败，期望 ${HUGEPAGES_COUNT}，实际 ${new_count}"
    fi

    info "大页内存配置成功: ${new_count} x 2MB = $((new_count * 2))MB"
}

# 挂载 hugetlbfs
mount_hugetlbfs() {
    info "挂载 hugetlbfs..."

    # 检查是否已挂载
    if mountpoint -q "${HUGETLBFS_MOUNT}" 2>/dev/null; then
        warn "${HUGETLBFS_MOUNT} 已挂载"
        return 0
    fi

    # 创建挂载点
    mkdir -p "${HUGETLBFS_MOUNT}"

    # 挂载 hugetlbfs（带权限模式）
    mount -t hugetlbfs nodev "${HUGETLBFS_MOUNT}" -o mode=${HUGETLBFS_MODE}

    if [[ $? -eq 0 ]]; then
        info "hugetlbfs 挂载成功: ${HUGETLBFS_MOUNT} (mode=${HUGETLBFS_MODE})"
    else
        error "hugetlbfs 挂载失败"
    fi
}

# 配置 CPU 隔离
configure_cpu_isolation() {
    info "配置 CPU 隔离..."

    # 检查当前配置
    local cmdline=$(cat /proc/cmdline)

    if echo "${cmdline}" | grep -q "isolcpus="; then
        local current_isol=$(echo "${cmdline}" | grep -oP 'isolcpus=\K[^ ]+')
        warn "CPU 隔离已配置: ${current_isol}"
        info "如需修改，请编辑 /etc/default/grub 并更新 GRUB 配置"
    else
        warn "CPU 隔离未配置"
        info "要配置 CPU 隔离，请在 GRUB 配置中添加内核参数:"
        info "  isolcpus=${ISOLATED_CPUS}"
        echo ""
        info "Ubuntu/Debian 步骤:"
        info "  1. 编辑 /etc/default/grub"
        info "  2. 在 GRUB_CMDLINE_LINUX_DEFAULT 中添加 isolcpus=${ISOLATED_CPUS}"
        info "  3. 运行 sudo update-grub"
        info "  4. 重启系统"
        echo ""
    fi
}

# 加载 VFIO 内核模块
load_vfio_modules() {
    info "加载 VFIO 内核模块..."

    # 加载 vfio 模块
    modprobe vfio
    modprobe vfio-pci
    modprobe vfio_iommu_type1

    # 验证加载
    if lsmod | grep -q "vfio_pci"; then
        info "VFIO 模块加载成功"
    else
        warn "VFIO 模块加载可能失败，请检查"
    fi

    # 配置 IOMMU（如果支持）
    if [[ -d /sys/kernel/iommu_groups ]]; then
        local iommu_groups=$(ls /sys/kernel/iommu_groups | wc -l)
        info "检测到 ${iommu_groups} 个 IOMMU 组"
    else
        warn "未检测到 IOMMU 支持，可能需要在 BIOS 中启用 VT-d/AMD-Vi"
    fi
}

# 配置用户权限（可选）
configure_user_permissions() {
    info "配置用户权限..."

    local username=${SUDO_USER:-$USER}

    # 确保 hugepages 组存在
    if ! getent group hugepages > /dev/null 2>&1; then
        groupadd hugepages 2>/dev/null || true
        info "创建 hugepages 组"
    fi

    # 将用户添加到 hugepages 组
    usermod -aG hugepages "${username}" 2>/dev/null || true
    info "用户 ${username} 已添加到 hugepages 组"

    # 设置 hugetlbfs 权限（确保挂载后权限正确）
    chmod ${HUGETLBFS_MODE} "${HUGETLBFS_MOUNT}" 2>/dev/null || true
    info "hugetlbfs 权限设置为 ${HUGETLBFS_MODE}"
}

# 验证配置
verify_configuration() {
    info "验证配置..."
    echo ""

    echo "=== 大页内存 ==="
    local hugepage_path="/sys/kernel/mm/hugepages/hugepages-${HUGEPAGES_SIZE}"
    echo "  预留数量: $(cat ${hugepage_path}/nr_hugepages)"
    echo "  空闲数量: $(cat ${hugepage_path}/free_hugepages)"
    echo "  预留数量: $(cat ${hugepage_path}/resv_hugepages)"
    echo "  过量使用: $(cat ${hugepage_path}/surplus_hugepages)"
    echo ""

    echo "=== hugetlbfs 挂载 ==="
    mount | grep hugetlbfs || echo "  未挂载"
    echo ""

    echo "=== VFIO 模块 ==="
    lsmod | grep vfio || echo "  未加载"
    echo ""

    echo "=== CPU 信息 ==="
    echo "  在线 CPU: $(cat /sys/devices/system/cpu/online)"
    grep -q "isolcpus=" /proc/cmdline && \
        echo "  隔离配置: $(cat /proc/cmdline | grep -oP 'isolcpus=\K[^ ]+')" || \
        echo "  隔离配置: 未配置"
    echo ""

    echo "=== 网卡设备 ==="
    lspci | grep -i ethernet | head -5
    echo ""

    info "环境配置完成"
}

# 持久化配置
persist_configuration() {
    info "配置持久化..."

    local persist=${PERSIST_CONFIG:-false}

    if [[ "${persist}" == "true" ]]; then
        # 添加大页内存配置到 /etc/sysctl.conf
        if ! grep -q "vm.nr_hugepages" /etc/sysctl.conf 2>/dev/null; then
            echo "vm.nr_hugepages = ${HUGEPAGES_COUNT}" >> /etc/sysctl.conf
            info "大页内存配置已添加到 /etc/sysctl.conf"
        fi

        # 添加 hugetlbfs 到 /etc/fstab
        if ! grep -q "hugetlbfs" /etc/fstab 2>/dev/null; then
            echo "hugetlbfs ${HUGETLBFS_MOUNT} hugetlbfs mode=${HUGETLBFS_MODE} 0 0" >> /etc/fstab
            info "hugetlbfs 挂载已添加到 /etc/fstab"
        fi

        # 配置 VFIO 模块开机加载
        echo "vfio" > /etc/modules-load.d/vfio.conf
        echo "vfio-pci" >> /etc/modules-load.d/vfio.conf
        info "VFIO 模块已配置为开机加载"
    else
        info "持久化配置未启用（设置 PERSIST_CONFIG=true 启用）"
    fi
}

# 显示使用帮助
show_help() {
    echo "用法: sudo $0 [选项]"
    echo ""
    echo "选项:"
    echo "  --persist      持久化配置（写入配置文件）"
    echo "  --help, -h     显示帮助信息"
    echo ""
    echo "配置内容:"
    echo "  - 大页内存: ${HUGEPAGES_COUNT} x 2MB = $((HUGEPAGES_COUNT * 2))MB"
    echo "  - CPU 隔离: 核心 ${ISOLATED_CPUS}（需要 GRUB 配置）"
    echo "  - hugetlbfs 挂载点: ${HUGETLBFS_MOUNT}"
    echo "  - hugetlbfs 权限模式: ${HUGETLBFS_MODE}（普通用户可读写）"
    echo "  - VFIO 内核模块"
    echo ""
    echo "注意:"
    echo "  - CPU 隔离需要手动配置 GRUB 并重启"
    echo "  - 网卡绑定需要额外步骤（使用 dpdk-devbind.py）"
    exit 0
}

# 主函数
main() {
    echo "=========================================="
    echo "  DPDK l2fwd C++ 重构项目 - 环境配置"
    echo "=========================================="
    echo ""

    check_root

    configure_hugepages
    mount_hugetlbfs
    configure_cpu_isolation
    load_vfio_modules
    configure_user_permissions
    persist_configuration

    echo ""
    verify_configuration
}

# 解析命令行参数
while [[ $# -gt 0 ]]; do
    case $1 in
        --persist)
            PERSIST_CONFIG=true
            shift
            ;;
        --help|-h)
            show_help
            ;;
        *)
            error "未知选项: $1"
            ;;
    esac
done

main
