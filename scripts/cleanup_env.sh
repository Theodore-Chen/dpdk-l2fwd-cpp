#!/bin/bash
#
# DPDK l2fwd C++ 重构项目 - 环境清理脚本
#
# 功能（需要 root 权限）：
# 1. 释放大页内存
# 2. 卸载 hugetlbfs（可选）
# 3. 移除持久化配置（可选）
# 4. 验证清理结果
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
HUGEPAGES_SIZE="2048kB"
HUGETLBFS_MOUNT="/dev/hugepages"
HUGETLBFS_MODE="1777"         # 挂载权限模式：与 setup_env.sh 保持一致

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

# 释放大页内存
release_hugepages() {
    info "释放大页内存..."

    local hugepage_path="/sys/kernel/mm/hugepages/hugepages-${HUGEPAGES_SIZE}"
    local nr_hugepages_file="${hugepage_path}/nr_hugepages"

    if [[ ! -d "${hugepage_path}" ]]; then
        warn "大页内存类型 ${HUGEPAGES_SIZE} 不存在"
        return 0
    fi

    # 获取当前配置
    local current_count=$(cat "${nr_hugepages_file}")
    info "当前大页数量: ${current_count}"

    # 检查是否有进程在使用大页
    local free_count=$(cat "${hugepage_path}/free_hugepages")
    if [[ ${current_count} -gt ${free_count} ]]; then
        warn "有 $((current_count - free_count)) 个大页正在使用中"
        warn "请先停止使用大页内存的应用程序（如 DPDK 应用）"
        echo ""

        read -p "是否继续释放？(y/N) " -n 1 -r
        echo
        if [[ ! $REPLY =~ ^[Yy]$ ]]; then
            info "取消操作"
            exit 0
        fi
    fi

    # 设置大页数量为 0
    echo 0 > "${nr_hugepages_file}"

    # 验证设置
    local new_count=$(cat "${nr_hugepages_file}")
    if [[ ${new_count} -eq 0 ]]; then
        info "大页内存释放成功"
    else
        warn "大页内存释放可能不完全，剩余: ${new_count}"
    fi
}

# 卸载 hugetlbfs
unmount_hugetlbfs() {
    info "检查 hugetlbfs 挂载..."

    if ! mountpoint -q "${HUGETLBFS_MOUNT}" 2>/dev/null; then
        info "${HUGETLBFS_MOUNT} 未挂载"
        return 0
    fi

    if [[ "${UNMOUNT_HUGETLBFS}" == "true" ]]; then
        info "卸载 hugetlbfs..."

        umount "${HUGETLBFS_MOUNT}"

        if [[ $? -eq 0 ]]; then
            info "hugetlbfs 卸载成功"

            # 删除挂载点目录
            rmdir "${HUGETLBFS_MOUNT}" 2>/dev/null || true
        else
            warn "hugetlbfs 卸载失败，可能有进程正在使用"
        fi
    else
        info "跳过卸载 hugetlbfs（使用 --unmount 启用）"
    fi
}

# 移除持久化配置
remove_persistent_config() {
    info "检查持久化配置..."

    if [[ "${REMOVE_PERSISTENT}" != "true" ]]; then
        info "跳过移除持久化配置（使用 --persist-remove 启用）"
        return 0
    fi

    local backup_timestamp=$(date +%Y%m%d%H%M%S)

    # 移除 sysctl 配置
    if grep -q "vm.nr_hugepages" /etc/sysctl.conf 2>/dev/null; then
        # 创建备份
        cp /etc/sysctl.conf "/etc/sysctl.conf.bak.${backup_timestamp}"
        info "已创建备份: /etc/sysctl.conf.bak.${backup_timestamp}"

        sed -i '/vm.nr_hugepages/d' /etc/sysctl.conf
        info "已从 /etc/sysctl.conf 移除大页内存配置"
    fi

    # 移除 fstab 配置
    if grep -q "hugetlbfs" /etc/fstab 2>/dev/null; then
        # 创建备份
        cp /etc/fstab "/etc/fstab.bak.${backup_timestamp}"
        info "已创建备份: /etc/fstab.bak.${backup_timestamp}"

        sed -i '/hugetlbfs/d' /etc/fstab
        info "已从 /etc/fstab 移除 hugetlbfs 配置"
    fi

    # 移除 VFIO 模块配置
    if [[ -f /etc/modules-load.d/vfio.conf ]]; then
        # 创建备份
        cp /etc/modules-load.d/vfio.conf "/etc/modules-load.d/vfio.conf.bak.${backup_timestamp}"
        info "已创建备份: /etc/modules-load.d/vfio.conf.bak.${backup_timestamp}"

        rm -f /etc/modules-load.d/vfio.conf
        info "已移除 VFIO 模块自动加载配置"
    fi

    # GRUB CPU 隔离配置（需要手动处理）
    if grep -q "isolcpus=" /proc/cmdline; then
        warn "CPU 隔离配置需要手动从 GRUB 配置中移除"
        info "步骤:"
        info "  1. 编辑 /etc/default/grub"
        info "  2. 从 GRUB_CMDLINE_LINUX_DEFAULT 中移除 isolcpus 参数"
        info "  3. 运行 sudo update-grub"
        info "  4. 重启系统"
    fi
}

# 卸载 VFIO 模块
unload_vfio_modules() {
    info "检查 VFIO 模块..."

    if [[ "${UNLOAD_VFIO}" != "true" ]]; then
        info "跳过卸载 VFIO 模块（使用 --unload-vfio 启用）"
        return 0
    fi

    # 检查是否有设备绑定到 vfio-pci
    if ls /sys/bus/pci/drivers/vfio-pci/*/bind 2>/dev/null | grep -q .; then
        warn "有设备绑定到 vfio-pci，请先解绑"
        return 0
    fi

    # 卸载模块（顺序很重要）
    modprobe -r vfio_pci 2>/dev/null || true
    modprobe -r vfio_iommu_type1 2>/dev/null || true
    modprobe -r vfio 2>/dev/null || true

    if lsmod | grep -q "vfio"; then
        warn "部分 VFIO 模块仍在使用中，无法卸载"
    else
        info "VFIO 模块卸载成功"
    fi
}

# 验证清理结果
verify_cleanup() {
    info "验证清理结果..."
    echo ""

    echo "=== 大页内存 ==="
    local hugepage_path="/sys/kernel/mm/hugepages/hugepages-${HUGEPAGES_SIZE}"
    local nr_hugepages=$(cat ${hugepage_path}/nr_hugepages 2>/dev/null || echo "N/A")
    local free_hugepages=$(cat ${hugepage_path}/free_hugepages 2>/dev/null || echo "N/A")
    echo "  预留数量: ${nr_hugepages}"
    echo "  空闲数量: ${free_hugepages}"

    if [[ ${nr_hugepages} -eq 0 ]]; then
        echo -e "  状态: ${GREEN}已清理${NC}"
    else
        echo -e "  状态: ${YELLOW}未完全清理${NC}"
    fi
    echo ""

    echo "=== hugetlbfs 挂载 ==="
    if mountpoint -q "${HUGETLBFS_MOUNT}" 2>/dev/null; then
        echo -e "  状态: ${YELLOW}已挂载${NC}"
    else
        echo -e "  状态: ${GREEN}未挂载${NC}"
    fi
    echo ""

    echo "=== VFIO 模块 ==="
    if lsmod | grep -q "vfio"; then
        echo -e "  状态: ${YELLOW}已加载${NC}"
    else
        echo -e "  状态: ${GREEN}未加载${NC}"
    fi
    echo ""

    info "清理完成"
}

# 显示使用帮助
show_help() {
    echo "用法: sudo $0 [选项]"
    echo ""
    echo "选项:"
    echo "  --unmount          卸载 hugetlbfs"
    echo "  --unload-vfio      卸载 VFIO 内核模块"
    echo "  --persist-remove   移除持久化配置"
    echo "  --all              执行所有清理操作"
    echo "  --help, -h         显示帮助信息"
    echo ""
    echo "默认操作:"
    echo "  - 释放大页内存（设置为 0）"
    echo ""
    echo "注意:"
    echo "  - 请先停止 DPDK 应用程序"
    echo "  - CPU 隔离配置需要手动从 GRUB 中移除"
    echo "  - 网卡解绑需要使用 dpdk-devbind.py"
    exit 0
}

# 主函数
main() {
    echo "=========================================="
    echo "  DPDK l2fwd C++ 重构项目 - 环境清理"
    echo "=========================================="
    echo ""

    check_root

    release_hugepages
    unmount_hugetlbfs
    unload_vfio_modules
    remove_persistent_config

    echo ""
    verify_cleanup
}

# 解析命令行参数
while [[ $# -gt 0 ]]; do
    case $1 in
        --unmount)
            UNMOUNT_HUGETLBFS=true
            shift
            ;;
        --unload-vfio)
            UNLOAD_VFIO=true
            shift
            ;;
        --persist-remove)
            REMOVE_PERSISTENT=true
            shift
            ;;
        --all)
            UNMOUNT_HUGETLBFS=true
            UNLOAD_VFIO=true
            REMOVE_PERSISTENT=true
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
