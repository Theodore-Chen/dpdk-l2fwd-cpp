# CMakeLists.txt - DPDK l2fwd C++ 重构项目构建配置
#
# 项目概述：
# - 基于 DPDK 的 L2 转发应用 C++17 重构
# - 模块化设计，完整测试覆盖
# - 混合异常策略：数据面禁止异常，控制面允许异常
#
# 构建要求：
# - CMake >= 3.19
# - C++17 标准
# - DPDK >= 20.11（本项目使用 DPDK 25.11）
# - Google Test >= 1.10

cmake_minimum_required(VERSION 3.19)

# 项目配置
project(l2fwd_refact
    VERSION 1.0.0
    DESCRIPTION "DPDK l2fwd C++17 重构实现"
    LANGUAGES C CXX
)

# 设置 C++ 标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 导出编译命令（用于 clangd 等工具）
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 构建类型默认设置
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    message(STATUS "设置默认构建类型为 Release")
    set(CMAKE_BUILD_TYPE Release CACHE STRING "构建类型" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "RelWithDebInfo" "MinSizeRel")
endif()

# 编译选项
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(
        -Wall
        -Wextra
        -Wpedantic
        -Werror=return-type
        -Werror=non-virtual-dtor
        -Wformat=2
        -Wformat-security
    )
endif()

# 异常禁用选项（仅对主应用有效，测试仍需异常支持）
if(L2FWD_DISABLE_EXCEPTIONS AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(STATUS "禁用 C++ 异常: -fno-exceptions")
    # 存储选项供后续目标使用
    set(L2FWD_NO_EXCEPTION_FLAG "-fno-exceptions")
else()
    set(L2FWD_NO_EXCEPTION_FLAG "")
endif()

# Release 模式优化选项
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3 -DNDEBUG")

# Debug 模式选项
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -O0")

# 设置 DPDK PKG_CONFIG_PATH
if(DEFINED ENV{PKG_CONFIG_PATH})
    # 保留现有 PKG_CONFIG_PATH
else()
    # 设置默认 DPDK PKG_CONFIG_PATH
    set(ENV{PKG_CONFIG_PATH} "$ENV{HOME}/.local/dpdk-25.11/lib/x86_64-linux-gnu/pkgconfig")
endif()

# 查找依赖包
# ==============================================================================

# 查找线程库
find_package(Threads REQUIRED)

# 查找 DPDK
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
find_package(DPDK REQUIRED)

# 查找 Google Test（用于测试）
# 使用 FetchContent 自动下载和构建 GTest，无需系统安装
if(BUILD_TESTING)
    include(FetchContent)
    include(GoogleTest)

    # 尝试查找系统安装的 GTest
    find_package(GTest QUIET)

    # 如果系统未安装，使用 FetchContent 下载
    if(NOT GTest_FOUND)
        message(STATUS "系统未找到 GTest，使用 FetchContent 下载...")

        FetchContent_Declare(
            googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG v1.14.0
            GIT_SHALLOW TRUE
        )

        # 设置 GTest 选项
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
        set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

        FetchContent_MakeAvailable(googletest)

        # 创建导入目标以兼容现有代码
        add_library(GTest::gtest ALIAS gtest)
        add_library(GTest::gtest_main ALIAS gtest_main)
    else()
        message(STATUS "使用系统安装的 GTest")
    endif()
endif()

# 源文件分组
# ==============================================================================

# 公共头文件目录
set(COMMON_INCLUDE_DIRS
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/common
    ${CMAKE_SOURCE_DIR}/src/cli
    ${CMAKE_SOURCE_DIR}/src/dpdk
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/forwarding
)

# 收集源文件（使用 glob，方便后续添加文件）
file(GLOB_RECURSE COMMON_SOURCES
    ${CMAKE_SOURCE_DIR}/src/common/*.cpp
    ${CMAKE_SOURCE_DIR}/src/cli/*.cpp
    ${CMAKE_SOURCE_DIR}/src/signal/*.cpp
    ${CMAKE_SOURCE_DIR}/src/dpdk/*.cpp
    ${CMAKE_SOURCE_DIR}/src/core/*.cpp
    ${CMAKE_SOURCE_DIR}/src/forwarding/*.cpp
)

file(GLOB_RECURSE COMMON_HEADERS
    ${CMAKE_SOURCE_DIR}/src/common/*.hpp
    ${CMAKE_SOURCE_DIR}/src/cli/*.hpp
    ${CMAKE_SOURCE_DIR}/src/signal/*.hpp
    ${CMAKE_SOURCE_DIR}/src/dpdk/*.hpp
    ${CMAKE_SOURCE_DIR}/src/core/*.hpp
    ${CMAKE_SOURCE_DIR}/src/forwarding/*.hpp
)

# 创建公共库目标
# ==============================================================================

# 创建静态库，包含所有公共代码
# 如果没有源文件，创建一个接口库
if(COMMON_SOURCES)
    add_library(l2fwd_common STATIC ${COMMON_SOURCES} ${COMMON_HEADERS})
else()
    # 没有源文件时创建接口库
    add_library(l2fwd_common INTERFACE)
    message(STATUS "未找到源文件，创建接口库 l2fwd_common")
endif()

# 设置公共库的包含目录
if(COMMON_SOURCES)
    target_include_directories(l2fwd_common
        PUBLIC
            ${COMMON_INCLUDE_DIRS}
            ${DPDK_INCLUDE_DIRS}
    )
else()
    target_include_directories(l2fwd_common
        INTERFACE
            ${COMMON_INCLUDE_DIRS}
            ${DPDK_INCLUDE_DIRS}
    )
endif()

# 链接 DPDK
if(COMMON_SOURCES)
    target_link_libraries(l2fwd_common
        PUBLIC
            DPDK::dpdk
            Threads::Threads
    )
else()
    target_link_libraries(l2fwd_common
        INTERFACE
            DPDK::dpdk
            Threads::Threads
    )
endif()

# 设置 C++ 标准
if(COMMON_SOURCES)
    target_compile_features(l2fwd_common PUBLIC cxx_std_17)
else()
    target_compile_features(l2fwd_common INTERFACE cxx_std_17)
endif()

# 设置编译定义
if(COMMON_SOURCES)
    target_compile_definitions(l2fwd_common
        PRIVATE
            ${DPDK_CFLAGS}
    )

    # DPDK 需要的编译选项以支持 SSE/AVX 指令
    target_compile_options(l2fwd_common
        PRIVATE
            -march=native
            ${L2FWD_NO_EXCEPTION_FLAG}
    )
endif()

# 创建主可执行文件
# ==============================================================================

add_executable(l2fwd
    ${CMAKE_SOURCE_DIR}/src/main.cpp
)

target_link_libraries(l2fwd
    PRIVATE
        l2fwd_common
)

# 为主应用添加禁用异常选项（测试目标不受影响）
if(L2FWD_DISABLE_EXCEPTIONS AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(l2fwd
        PRIVATE
            ${L2FWD_NO_EXCEPTION_FLAG}
    )
endif()

# 安装规则
# ==============================================================================

install(TARGETS l2fwd
    RUNTIME DESTINATION bin
)

# 测试配置
# ==============================================================================

if(BUILD_TESTING)
    # 启用测试
    enable_testing()

    # 收集测试源文件
    file(GLOB_RECURSE UNIT_TEST_SOURCES
        ${CMAKE_SOURCE_DIR}/tests/unit/*.cpp
    )
    file(GLOB_RECURSE INTEGRATION_TEST_SOURCES
        ${CMAKE_SOURCE_DIR}/tests/integration/*.cpp
    )
    file(GLOB_RECURSE SYSTEM_TEST_SOURCES
        ${CMAKE_SOURCE_DIR}/tests/system/*.cpp
    )
    # 排除硬件测试文件（有独立的 main 函数）
    list(FILTER SYSTEM_TEST_SOURCES EXCLUDE REGEX ".*test_l2fwd_hardware.*")

    # 硬件测试源文件（需要真实网卡）
    set(HARDWARE_TEST_SOURCES
        ${CMAKE_SOURCE_DIR}/tests/system/test_l2fwd_hardware.cpp
    )

    # 创建单元测试可执行文件
    if(UNIT_TEST_SOURCES)
        add_executable(unit_tests ${UNIT_TEST_SOURCES})
        target_link_libraries(unit_tests
            PRIVATE
                l2fwd_common
                GTest::gtest
                GTest::gtest_main
        )
        target_include_directories(unit_tests
            PRIVATE
                ${COMMON_INCLUDE_DIRS}
                ${DPDK_INCLUDE_DIRS}
        )
        # 注册测试
        gtest_discover_tests(unit_tests ${DISCOVERY_TIMEOUT_SEC}
            TEST_LABEL "unit"
        )
    endif()

    # 创建集成测试可执行文件
    if(INTEGRATION_TEST_SOURCES)
        add_executable(integration_tests ${INTEGRATION_TEST_SOURCES})
        target_link_libraries(integration_tests
            PRIVATE
                l2fwd_common
                GTest::gtest
                GTest::gtest_main
        )
        target_include_directories(integration_tests
            PRIVATE
                ${COMMON_INCLUDE_DIRS}
                ${DPDK_INCLUDE_DIRS}
        )
        # 注册测试
        gtest_discover_tests(integration_tests ${DISCOVERY_TIMEOUT_SEC}
            TEST_LABEL "integration"
        )
    endif()

    # 创建系统测试可执行文件
    if(SYSTEM_TEST_SOURCES)
        add_executable(system_tests ${SYSTEM_TEST_SOURCES})
        target_link_libraries(system_tests
            PRIVATE
                l2fwd_common
                GTest::gtest
                GTest::gtest_main
        )
        target_include_directories(system_tests
            PRIVATE
                ${COMMON_INCLUDE_DIRS}
                ${DPDK_INCLUDE_DIRS}
        )
        # 注册测试
        gtest_discover_tests(system_tests ${DISCOVERY_TIMEOUT_SEC}
            TEST_LABEL "system"
        )
    endif()

    # 创建硬件测试可执行文件（需要真实网卡，手动运行）
    if(EXISTS ${HARDWARE_TEST_SOURCES})
        add_executable(hardware_tests ${HARDWARE_TEST_SOURCES})
        target_link_libraries(hardware_tests
            PRIVATE
                l2fwd_common
                GTest::gtest
                GTest::gtest_main
        )
        target_include_directories(hardware_tests
            PRIVATE
                ${COMMON_INCLUDE_DIRS}
                ${DPDK_INCLUDE_DIRS}
        )
        # 不自动注册测试，需要手动运行
        message(STATUS "  硬件测试:        hardware_tests (手动运行)")
    endif()
endif()

# 打印配置信息
# ==============================================================================

message(STATUS "")
message(STATUS "========================================")
message(STATUS "  l2fwd-refact 构建配置")
message(STATUS "========================================")
message(STATUS "  构建类型:        ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ 标准:        C++${CMAKE_CXX_STANDARD}")
message(STATUS "  编译器:          ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "  安装前缀:        ${CMAKE_INSTALL_PREFIX}")
message(STATUS "  构建测试:        ${BUILD_TESTING}")
if(DPDK_FOUND)
    message(STATUS "  DPDK 版本:       ${DPDK_VERSION}")
    message(STATUS "  DPDK 包含目录:   ${DPDK_INCLUDE_DIRS}")
endif()
message(STATUS "========================================")
message(STATUS "")
