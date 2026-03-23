#!/bin/bash
#
# DPDK l2fwd C++ 重构项目 - 测试运行脚本
#
# 功能：
# 1. 支持按类型运行测试: unit/integration/system/all
# 2. 支持 CMakePresets: default/asan/tsan
# 3. 系统测试前检查硬件环境
#

set -e

# 颜色定义
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

# 项目根目录
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# 预设和构建目录
PRESET="default"
BUILD_DIR="${PROJECT_ROOT}/build"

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

section() {
    echo ""
    echo -e "${BLUE}=== $1 ===${NC}"
    echo ""
}

# 根据预设设置构建目录
set_build_dir() {
    case ${PRESET} in
        asan)  BUILD_DIR="${PROJECT_ROOT}/build-asan" ;;
        tsan)  BUILD_DIR="${PROJECT_ROOT}/build-tsan" ;;
        coverage) BUILD_DIR="${PROJECT_ROOT}/build-coverage" ;;
        *)     BUILD_DIR="${PROJECT_ROOT}/build" ;;
    esac
}

# 确保已构建
ensure_built() {
    if [[ ! -d "${BUILD_DIR}" ]]; then
        section "配置和构建 (preset: ${PRESET})"
        cd "${PROJECT_ROOT}"
        cmake --preset="${PRESET}"
        cmake --build --preset="${PRESET}"
    fi
}

# 运行单元测试
run_unit_tests() {
    section "单元测试 (preset: ${PRESET})"
    info "运行单元测试 (无硬件依赖)..."

    ensure_built
    cd "${PROJECT_ROOT}"

    ctest --preset="${PRESET}" -L unit --output-on-failure -j"$(nproc)" 2>/dev/null || \
        cd "${BUILD_DIR}" && ctest -L unit --output-on-failure -j"$(nproc)"

    info "单元测试通过"
}

# 运行集成测试
run_integration_tests() {
    section "集成测试"

    info "运行集成测试 (部分依赖 DPDK)..."

    # 检查 DPDK 环境
    if ! pkg-config --exists libdpdk 2>/dev/null; then
        warn "DPDK 未找到，跳过需要 DPDK 的集成测试"
    fi

    # 检查大页内存
    local hugepages
    hugepages=$(cat /sys/kernel/mm/hugepages/hugepages-2048kB/nr_hugepages 2>/dev/null || echo 0)
    if [[ ${hugepages} -eq 0 ]]; then
        warn "大页内存未配置，部分集成测试可能失败"
        warn "请先运行: sudo ./scripts/setup_env.sh"
    fi

    ensure_built
    cd "${PROJECT_ROOT}"

    ctest --preset="${PRESET}" -L integration --output-on-failure -j"$(nproc)" 2>/dev/null || \
        cd "${BUILD_DIR}" && ctest -L integration --output-on-failure -j"$(nproc)"

    info "集成测试通过"
}

# 运行系统测试
run_system_tests() {
    section "系统测试"

    info "检查硬件环境..."

    # 运行硬件验证脚本
    if [[ -x "${PROJECT_ROOT}/scripts/verify_hardware.sh" ]]; then
        if ! "${PROJECT_ROOT}/scripts/verify_hardware.sh" --quiet; then
            warn "硬件环境检查未通过"
            echo ""
            echo "系统测试需要以下硬件环境:"
            echo "  - 大页内存已配置"
            echo "  - Mellanox 网卡已绑定到 DPDK"
            echo "  - VFIO 模块已加载"
            echo ""
            read -p "是否继续运行系统测试? (y/N) " -n 1 -r
            echo
            if [[ ! $REPLY =~ ^[Yy]$ ]]; then
                info "跳过系统测试"
                return 0
            fi
        fi
    fi

    info "运行系统测试 (需要真实硬件)..."

    ensure_built
    cd "${PROJECT_ROOT}"

    ctest --preset="${PRESET}" -L system --output-on-failure -j"$(nproc)" 2>/dev/null || \
        cd "${BUILD_DIR}" && ctest -L system --output-on-failure -j"$(nproc)"

    info "系统测试通过"
}

# 运行所有测试
run_all_tests() {
    section "运行所有测试"
    run_unit_tests
    run_integration_tests
    run_system_tests
    section "测试总结"
    info "所有测试通过!"
}

# 快速测试
run_quick_tests() {
    section "快速测试 (仅单元测试)"
    run_unit_tests
}

# 覆盖率测试
run_coverage_tests() {
    section "覆盖率测试"

    PRESET="coverage"
    set_build_dir

    info "运行测试并生成覆盖率报告..."

    cd "${PROJECT_ROOT}"

    # 确保使用 coverage 预设构建
    if [[ ! -d "${BUILD_DIR}" ]]; then
        cmake --preset=coverage
        cmake --build --preset=coverage
    fi

    # 运行测试
    cd "${BUILD_DIR}"
    ctest --output-on-failure -j"$(nproc)"

    # 生成覆盖率报告
    if command -v gcovr &> /dev/null; then
        info "生成覆盖率报告..."
        mkdir -p coverage_report
        gcovr -r "${PROJECT_ROOT}/src" --html --html-details -o coverage_report/index.html
        info "覆盖率报告: ${BUILD_DIR}/coverage_report/index.html"
    elif command -v lcov &> /dev/null; then
        info "生成覆盖率报告 (lcov)..."
        lcov --capture --directory . --output-file coverage.info
        genhtml coverage.info --output-directory coverage_report
        info "覆盖率报告: ${BUILD_DIR}/coverage_report/index.html"
    else
        warn "未安装 gcovr 或 lcov，无法生成覆盖率报告"
    fi
}

# 显示测试列表
list_tests() {
    section "可用测试列表"

    ensure_built
    cd "${BUILD_DIR}"

    echo "单元测试:"
    ctest -N -L unit 2>/dev/null | grep -E "Test #" || echo "  无"

    echo ""
    echo "集成测试:"
    ctest -N -L integration 2>/dev/null | grep -E "Test #" || echo "  无"

    echo ""
    echo "系统测试:"
    ctest -N -L system 2>/dev/null | grep -E "Test #" || echo "  无"
}

# 显示使用帮助
show_help() {
    cat << 'EOF'
用法: ./scripts/run_tests.sh <测试类型> [选项]

测试类型:
  unit        运行单元测试 (无硬件依赖)
  integration 运行集成测试 (部分依赖 DPDK)
  system      运行系统测试 (需要真实硬件)
  all         运行所有测试
  quick       快速测试 (仅单元测试)
  coverage    运行测试并生成覆盖率报告
  list        列出所有可用测试

预设选项:
  --preset NAME  使用指定预设: default/debug/asan/tsan
  --asan         等同于 --preset asan
  --tsan         等同于 --preset tsan
  --debug        等同于 --preset debug

注意:
  --asan 和 --tsan 不能同时使用
  使用预设会自动配置和构建 (如果需要)

示例:
  ./scripts/run_tests.sh unit                  # 运行单元测试
  ./scripts/run_tests.sh unit --asan           # 使用 ASAN 运行单元测试
  ./scripts/run_tests.sh unit --preset tsan    # 使用 TSAN 运行单元测试
  ./scripts/run_tests.sh all                   # 运行所有测试
  ./scripts/run_tests.sh coverage              # 生成覆盖率报告

直接使用 CMake (推荐):
  cmake --preset=asan && cmake --build --preset=asan
  ctest --preset=asan -L unit
EOF
    exit 0
}

# 解析命令行参数
while [[ $# -gt 0 ]]; do
    case $1 in
        --preset)
            PRESET="$2"
            shift 2
            ;;
        --asan)
            if [[ "${PRESET}" != "default" && "${PRESET}" != "asan" ]]; then
                error "ASAN 和 TSAN 不能同时使用"
            fi
            PRESET="asan"
            shift
            ;;
        --tsan)
            if [[ "${PRESET}" != "default" && "${PRESET}" != "tsan" ]]; then
                error "ASAN 和 TSAN 不能同时使用"
            fi
            PRESET="tsan"
            shift
            ;;
        --debug)
            PRESET="debug"
            shift
            ;;
        --help|-h)
            show_help
            ;;
        unit|integration|system|all|quick|coverage|list)
            TEST_TYPE="$1"
            shift
            ;;
        *)
            error "未知选项: $1"
            ;;
    esac
done

# 设置构建目录
set_build_dir

# 默认测试类型
TEST_TYPE="${TEST_TYPE:-all}"

# 主逻辑
echo "=========================================="
echo "  DPDK l2fwd C++ 重构项目 - 测试运行"
echo "=========================================="
echo "预设: ${PRESET}"
echo "构建目录: ${BUILD_DIR}"
echo ""

case ${TEST_TYPE} in
    unit)        run_unit_tests ;;
    integration) run_integration_tests ;;
    system)      run_system_tests ;;
    all)         run_all_tests ;;
    quick)       run_quick_tests ;;
    coverage)    run_coverage_tests ;;
    list)        list_tests ;;
    *)           error "未知测试类型: ${TEST_TYPE}" ;;
esac
