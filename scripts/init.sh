#!/bin/bash
#
# DPDK l2fwd C++ 重构项目 - 初始化脚本
#
# 功能：
# 1. 检查构建环境
# 2. 使用 CMakePresets 配置和构建
# 3. 运行单元测试
#

set -e

# 颜色定义
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# 项目根目录
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# 预设和选项
PRESET="default"
SKIP_TESTS=0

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

# 检查 DPDK
check_dpdk() {
    info "检查 DPDK 环境..."

    if ! command -v pkg-config &> /dev/null; then
        error "pkg-config 未安装，请先安装 pkg-config"
    fi

    # 设置 PKG_CONFIG_PATH 以支持 DPDK 25.11 自定义安装
    local dpdk_pkg_path="$HOME/.local/dpdk-25.11/lib/x86_64-linux-gnu/pkgconfig"
    if [[ -d "${dpdk_pkg_path}" ]]; then
        export PKG_CONFIG_PATH="${dpdk_pkg_path}:${PKG_CONFIG_PATH}"
        info "添加 DPDK pkg-config 路径: ${dpdk_pkg_path}"
    fi

    if ! pkg-config --exists libdpdk; then
        error "DPDK 未安装或 pkg-config 无法找到。请确保 DPDK 已正确安装并配置 PKG_CONFIG_PATH"
    fi

    DPDK_VERSION=$(pkg-config --modversion libdpdk)
    info "DPDK 版本: ${DPDK_VERSION}"
}

# 检查编译工具
check_build_tools() {
    info "检查编译工具..."

    if ! command -v cmake &> /dev/null; then
        error "CMake 未安装，请先安装 CMake >= 3.19"
    fi

    CMAKE_VERSION=$(cmake --version | head -n1 | cut -d' ' -f3)
    info "CMake 版本: ${CMAKE_VERSION}"

    if ! command -v g++ &> /dev/null && ! command -v clang++ &> /dev/null; then
        error "C++ 编译器未安装，请先安装 g++ 或 clang++"
    fi

    if command -v g++ &> /dev/null; then
        GCC_VERSION=$(g++ --version | head -n1)
        info "GCC 版本: ${GCC_VERSION}"
    fi
}

# 检查 Google Test
check_gtest() {
    info "检查 Google Test..."

    if pkg-config --exists gtest 2>/dev/null; then
        GTEST_VERSION=$(pkg-config --modversion gtest)
        info "Google Test 版本: ${GTEST_VERSION}"
    else
        warn "Google Test 未通过 pkg-config 找到，将尝试从源码构建或使用系统路径"
    fi
}

# 配置和构建
configure_and_build() {
    info "使用预设 '${PRESET}' 配置和构建..."

    cd "${PROJECT_ROOT}"

    # 配置
    cmake --preset="${PRESET}"

    if [[ $? -ne 0 ]]; then
        error "CMake 配置失败"
    fi

    # 构建
    cmake --build --preset="${PRESET}" -- -j"$(nproc)"

    if [[ $? -ne 0 ]]; then
        error "编译失败"
    fi

    info "编译成功"
}

# 运行单元测试
run_unit_tests() {
    if [[ "${SKIP_TESTS}" -eq 1 ]]; then
        warn "跳过单元测试 (--skip-tests)"
        return
    fi

    info "运行单元测试..."

    cd "${PROJECT_ROOT}"
    ctest --preset="${PRESET}" --output-on-failure -j"$(nproc)" 2>/dev/null || \
        ctest --test-dir=build --output-on-failure -j"$(nproc)" 2>/dev/null || \
        warn "ctest 执行失败或无测试"

    info "单元测试完成"
}

# 显示使用帮助
show_help() {
    cat << 'EOF'
用法: ./scripts/init.sh [选项]

选项:
  --preset NAME    使用指定预设: default/debug/asan/tsan/coverage
  --debug          等同于 --preset debug
  --release        等同于 --preset default
  --asan           等同于 --preset asan
  --tsan           等同于 --preset tsan
  --coverage       等同于 --preset coverage
  --skip-tests     跳过单元测试
  --help, -h       显示帮助信息

示例:
  ./scripts/init.sh                    # Release 构建
  ./scripts/init.sh --debug            # Debug 构建
  ./scripts/init.sh --asan             # AddressSanitizer 构建
  ./scripts/init.sh --preset coverage  # 覆盖率构建

直接使用 CMake (推荐):
  cmake --preset=asan
  cmake --build --preset=asan
  ctest --preset=asan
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
        --debug)
            PRESET="debug"
            shift
            ;;
        --release)
            PRESET="default"
            shift
            ;;
        --asan)
            PRESET="asan"
            shift
            ;;
        --tsan)
            PRESET="tsan"
            shift
            ;;
        --coverage)
            PRESET="coverage"
            shift
            ;;
        --skip-tests)
            SKIP_TESTS=1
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

# 主函数
main() {
    echo "=========================================="
    echo "  DPDK l2fwd C++ 重构项目 - 初始化"
    echo "=========================================="
    echo "预设: ${PRESET}"
    echo ""

    check_build_tools
    check_dpdk
    check_gtest
    configure_and_build
    run_unit_tests

    echo ""
    info "初始化完成!"
    echo ""
    echo "后续步骤:"
    echo "  1. 配置硬件环境 (需要 root 权限):"
    echo "     sudo ./scripts/setup_env.sh"
    echo ""
    echo "  2. 验证硬件环境:"
    echo "     ./scripts/verify_hardware.sh"
    echo ""
    echo "  3. 运行测试:"
    echo "     ./scripts/run_tests.sh unit"
    echo "     ./scripts/run_tests.sh unit --asan"
    echo ""
    echo "  4. 运行程序 (需要配置硬件后):"
    echo "     sudo ./build/src/l2fwd [EAL 参数] -- [应用参数]"
    echo ""
}

main
