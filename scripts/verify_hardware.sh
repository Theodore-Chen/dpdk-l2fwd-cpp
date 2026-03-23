#!/bin/bash
#
# DPDK l2fwd C++ 重构项目 - 硬件验证脚本
#
# 功能：
# 1. 检查大页内存状态
# 2. 检查 CPU 隔离状态
# 3. 检查网卡设备
# 4. 检查 VFIO 支持
# 5. 输出硬件环境报告
#

set -e

# 颜色定义
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# 配置参数
REQUIRED_HUGEPAGES=1024
REQUIRED_CPUS="2-5"

# 静默模式
QUIET_MODE=false

# 打印函数
info() {
    [[ "${QUIET_MODE}" == "true" ]] && return
    echo -e "${GREEN}[INFO]${NC} $1"
}

warn() {
    [[ "${QUIET_MODE}" == "true" ]] && return
    echo -e "${YELLOW}[WARN]${NC} $1"
}

error() {
    echo -e "${RED}[ERROR]${NC} $1" >&2
}

section() {
    [[ "${QUIET_MODE}" == "true" ]] && return
    echo ""
    echo -e "${BLUE}=== $1 ===${NC}"
}

pass() {
    echo -e "${GREEN}[PASS]${NC} $1"
    return 0
}

fail() {
    echo -e "${RED}[FAIL]${NC} $1"
    return 1
}

# 检查结果计数
PASS_COUNT=0
FAIL_COUNT=0

check_pass() {
    ((PASS_COUNT++))
    pass "$1"
}

check_fail() {
    ((FAIL_COUNT++))
    fail "$1"
}

# 检查大页内存
check_hugepages() {
    section "大页内存检查"

    local hugepage_path="/sys/kernel/mm/hugepages/hugepages-2048kB"

    if [[ ! -d "${hugepage_path}" ]]; then
        check_fail "大页内存不支持"
        return 1
    fi

    local nr_hugepages=$(cat "${hugepage_path}/nr_hugepages")
    local free_hugepages=$(cat "${hugepage_path}/free_hugepages")

    echo "  预留数量: ${nr_hugepages}"
    echo "  空闲数量: ${free_hugepages}"
    echo "  要求数量: ${REQUIRED_HUGEPAGES}"

    if [[ ${nr_hugepages} -ge ${REQUIRED_HUGEPAGES} ]]; then
        check_pass "大页内存数量充足 (${nr_hugepages} >= ${REQUIRED_HUGEPAGES})"
    else
        check_fail "大页内存数量不足 (${nr_hugepages} < ${REQUIRED_HUGEPAGES})"
    fi

    if [[ ${free_hugepages} -ge ${nr_hugepages} ]]; then
        check_pass "大页内存全部可用"
    else
        warn "部分大页内存正在使用中 ($((nr_hugepages - free_hugepages)) 个)"
    fi

    # 检查 hugetlbfs 挂载
    if mountpoint -q /dev/hugepages 2>/dev/null; then
        check_pass "hugetlbfs 已挂载 (/dev/hugepages)"
    else
        check_fail "hugetlbfs 未挂载"
    fi
}

# 检查 CPU 隔离
check_cpu_isolation() {
    section "CPU 隔离检查"

    local cmdline=$(cat /proc/cmdline)

    echo "  在线 CPU: $(cat /sys/devices/system/cpu/online)"

    if echo "${cmdline}" | grep -q "isolcpus="; then
        local isolcpus=$(echo "${cmdline}" | grep -oP 'isolcpus=\K[^ ]+')
        echo "  隔离 CPU: ${isolcpus}"

        # 检查是否包含需要的核心
        # 简单检查：假设 2-5 是必须的
        local required_start=2
        local required_end=5

        # 解析隔离配置
        if [[ "${isolcpus}" == "${REQUIRED_CPUS}" ]]; then
            check_pass "CPU 隔离配置正确 (${isolcpus})"
        else
            warn "CPU 隔离配置为 ${isolcpus}，建议 ${REQUIRED_CPUS}"
            check_pass "CPU 隔离已配置"
        fi
    else
        check_fail "CPU 隔离未配置（建议在 GRUB 中添加 isolcpus=${REQUIRED_CPUS}）"
    fi

    # 显示 CPU 信息
    echo ""
    echo "  CPU 拓扑:"
    lscpu | grep -E "^CPU\(s\)|^Core\(s\)|^Socket\(s\)|^Thread|^Model name" | head -5
}

# 检查网卡设备
check_network_devices() {
    section "网卡设备检查"

    # 检查 PCIe 网卡
    echo "  PCIe 网卡列表:"
    local nic_count=$(lspci | grep -ci "ethernet")
    echo "    发现 ${nic_count} 个以太网设备"

    # 检查 Mellanox 网卡
    local mlx_devices=$(lspci | grep -i "mellanox")
    if [[ -n "${mlx_devices}" ]]; then
        echo ""
        echo "  Mellanox 设备:"
        echo "${mlx_devices}" | while read line; do
            echo "    ${line}"
        done
        check_pass "发现 Mellanox 网卡"
    else
        warn "未发现 Mellanox 网卡"
    fi

    # 检查 DPDK 绑定状态
    echo ""
    echo "  DPDK 绑定状态:"

    if command -v dpdk-devbind.py &> /dev/null; then
        dpdk-devbind.py --status 2>/dev/null | head -20 || true
    elif command -v dpdk-devbind &> /dev/null; then
        dpdk-devbind --status 2>/dev/null | head -20 || true
    else
        warn "dpdk-devbind 工具未找到，无法检查绑定状态"
    fi

    # 检查 VFIO 绑定的设备
    local vfio_devices=$(ls /sys/bus/pci/drivers/vfio-pci/ 2>/dev/null | grep -E "^[0-9a-f]+:" || true)
    if [[ -n "${vfio_devices}" ]]; then
        echo ""
        echo "  已绑定到 vfio-pci 的设备:"
        echo "${vfio_devices}" | while read line; do
            echo "    ${line}"
        done
        check_pass "有设备绑定到 vfio-pci"
    else
        warn "没有设备绑定到 vfio-pci"
    fi
}

# 检查 VFIO 支持
check_vfio_support() {
    section "VFIO 支持检查"

    # 检查内核模块
    echo "  VFIO 模块状态:"

    for module in vfio vfio_pci vfio_iommu_type1; do
        if lsmod | grep -q "^${module}"; then
            echo "    ${module}: 已加载"
        else
            echo "    ${module}: 未加载"
        fi
    done

    # 验证
    if lsmod | grep -q "vfio_pci"; then
        check_pass "VFIO 模块已加载"
    else
        check_fail "VFIO 模块未加载"
    fi

    # 检查 IOMMU
    echo ""
    echo "  IOMMU 状态:"

    if [[ -d /sys/kernel/iommu_groups ]]; then
        local iommu_groups=$(ls /sys/kernel/iommu_groups | wc -l)
        echo "    IOMMU 组数量: ${iommu_groups}"

        if [[ ${iommu_groups} -gt 0 ]]; then
            check_pass "IOMMU 已启用"
        else
            check_fail "IOMMU 未启用或未检测到设备"
        fi
    else
        check_fail "IOMMU 未启用（需要在 BIOS 中启用 VT-d/AMD-Vi）"
    fi

    # 检查 IOMMU 内核参数
    local cmdline=$(cat /proc/cmdline)
    if echo "${cmdline}" | grep -q "intel_iommu=on" || echo "${cmdline}" | grep -q "amd_iommu=on"; then
        check_pass "IOMMU 内核参数已配置"
    else
        warn "建议在 GRUB 中添加 intel_iommu=on 或 amd_iommu=on"
    fi
}

# 检查 DPDK 环境
check_dpdk_environment() {
    section "DPDK 环境检查"

    # 检查 DPDK 安装
    if pkg-config --exists libdpdk 2>/dev/null; then
        local version=$(pkg-config --modversion libdpdk)
        echo "  DPDK 版本: ${version}"
        check_pass "DPDK 已安装"
    else
        check_fail "DPDK 未安装或 pkg-config 无法找到"
        return 1
    fi

    # 检查 DPDK 工具
    echo ""
    echo "  DPDK 工具:"

    for tool in dpdk-devbind dpdk-testpmd dpdk-proc-info; do
        if command -v ${tool} &> /dev/null || command -v ${tool}.py &> /dev/null; then
            echo "    ${tool}: 可用"
        else
            echo "    ${tool}: 不可用"
        fi
    done

    # 检查 DPDK 库路径
    echo ""
    echo "  DPDK 库信息:"
    pkg-config --libs libdpdk 2>/dev/null | tr ' ' '\n' | head -5
}

# 检查系统资源
check_system_resources() {
    section "系统资源检查"

    # 内存
    echo "  系统内存:"
    free -h | head -2

    # NUMA 信息
    echo ""
    echo "  NUMA 拓扑:"
    if command -v numactl &> /dev/null; then
        numactl --hardware | head -10
    else
        echo "    numactl 未安装"
    fi
}

# 显示使用帮助
show_help() {
    echo "用法: $0 [选项]"
    echo ""
    echo "选项:"
    echo "  --quiet, -q    静默模式，只输出结果"
    echo "  --help, -h     显示帮助信息"
    echo ""
    echo "检查项目:"
    echo "  - 大页内存状态"
    echo "  - CPU 隔离状态"
    echo "  - 网卡设备"
    echo "  - VFIO 支持"
    echo "  - DPDK 环境"
    echo "  - 系统资源"
    exit 0
}

# 解析命令行参数
while [[ $# -gt 0 ]]; do
    case $1 in
        --quiet|-q)
            QUIET_MODE=true
            shift
            ;;
        --help|-h)
            show_help
            ;;
        *)
            error "未知选项: $1"
            exit 1
            ;;
    esac
done

# 主函数
main() {
    echo "=========================================="
    echo "  DPDK l2fwd C++ 重构项目 - 硬件验证"
    echo "=========================================="

    check_hugepages
    check_cpu_isolation
    check_network_devices
    check_vfio_support
    check_dpdk_environment
    check_system_resources

    # 总结
    echo ""
    echo "=========================================="
    echo "  验证结果"
    echo "=========================================="
    echo ""
    echo "  通过: ${PASS_COUNT}"
    echo "  失败: ${FAIL_COUNT}"
    echo ""

    if [[ ${FAIL_COUNT} -eq 0 ]]; then
        echo -e "${GREEN}所有检查通过！${NC}"
        exit 0
    else
        echo -e "${YELLOW}部分检查未通过，请根据提示配置环境。${NC}"
        exit 1
    fi
}

main
