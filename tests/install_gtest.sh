#!/bin/bash
# install_gtest.sh - 安装 Google Test
#
# 此脚本用于编译并安装 Google Test
# 需要 sudo 权限

set -e

echo "========================================"
echo "  安装 Google Test"
echo "========================================"

# 检查是否已安装
if [ -d "/usr/src/gtest" ] && [ -f "/usr/lib/libgtest.a" ]; then
    echo "GTest 已安装"
    echo "版本信息:"
    if [ -f "/usr/include/gtest/gtest.h" ]; then
        grep "GOOGLETEST_VERSION" /usr/include/gtest/gtest.h | head -1
    fi
    exit 0
fi

# 安装依赖
sudo apt-get update
sudo apt-get install -y libgtest-dev cmake build-essential

# 编译 GTest
cd /tmp
mkdir -p gtest-build
cd gtest-build

# 从源码编译（Ubuntu 的 libgtest-dev 只包含源码）
cmake /usr/src/gtest
make -j$(nproc)

# 安装
sudo make install

# 清理
cd /
rm -rf /tmp/gtest-build

echo "========================================"
echo "  GTest 安装完成"
echo "========================================"
