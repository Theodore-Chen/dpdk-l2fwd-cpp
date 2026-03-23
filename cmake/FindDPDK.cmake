# FindDPDK.cmake
#
# 查找 DPDK (Data Plane Development Kit) 库和头文件
#
# 使用方法:
#   find_package(DPDK REQUIRED)
#   target_link_libraries(your_target PRIVATE DPDK::dpdk)
#
# 或者直接链接库:
#   target_link_libraries(your_target PRIVATE ${DPDK_LIBRARIES})
#   target_include_directories(your_target PRIVATE ${DPDK_INCLUDE_DIRS})
#
# 输入变量:
#   DPDK_ROOT        - DPDK 安装根目录（可选）
#   DPDK_LIBDIR      - DPDK 库目录（可选，默认为 lib 或 lib64）
#
# 输出变量:
#   DPDK_FOUND       - 是否找到 DPDK
#   DPDK_INCLUDE_DIRS - DPDK 头文件目录
#   DPDK_LIBRARIES    - DPDK 库文件
#   DPDK_VERSION      - DPDK 版本号
#
# 导入目标:
#   DPDK::dpdk       - DPDK 库目标，可直接用于 target_link_libraries

# 优先使用 pkg-config
find_package(PkgConfig QUIET)
find_package(Threads QUIET)

if(PKG_CONFIG_FOUND)
    pkg_check_modules(PC_DPDK QUIET libdpdk)
endif()

# 设置 DPDK_ROOT（如果提供）
if(DPDK_ROOT)
    set(DPDK_INCLUDE_HINTS "${DPDK_ROOT}/include")
    set(DPDK_LIBRARY_HINTS "${DPDK_ROOT}/${DPDK_LIBDIR}"
                           "${DPDK_ROOT}/lib"
                           "${DPDK_ROOT}/lib64")
elseif(PC_DPDK_FOUND)
    set(DPDK_INCLUDE_HINTS "${PC_DPDK_INCLUDEDIR}")
    set(DPDK_LIBRARY_HINTS "${PC_DPDK_LIBDIR}")
else()
    # 尝试默认安装路径（如 DPDK 25.11 自定义安装）
    set(DPDK_INCLUDE_HINTS
        "$ENV{HOME}/.local/dpdk-25.11/include"
        "/usr/local/include"
        "/usr/include")
    set(DPDK_LIBRARY_HINTS
        "$ENV{HOME}/.local/dpdk-25.11/lib/x86_64-linux-gnu"
        "$ENV{HOME}/.local/dpdk-25.11/lib64"
        "$ENV{HOME}/.local/dpdk-25.11/lib"
        "/usr/local/lib"
        "/usr/lib")
endif()

# 查找头文件
find_path(DPDK_INCLUDE_DIR
    NAMES rte_common.h
    HINTS ${DPDK_INCLUDE_HINTS}
    PATH_SUFFIXES dpdk
)

# 查找库文件
# DPDK 可能是单个库（新版本）或多个库（旧版本）
if(PC_DPDK_FOUND)
    # 使用 pkg-config 获取的库列表
    set(DPDK_LIBRARIES ${PC_DPDK_LIBRARIES})
    set(DPDK_LIBRARY_DIRS ${PC_DPDK_LIBRARY_DIRS})

    # 查找实际库文件路径
    foreach(lib ${DPDK_LIBRARIES})
        find_library(DPDK_${lib}_LIBRARY
            NAMES ${lib}
            HINTS ${DPDK_LIBRARY_HINTS} ${DPDK_LIBRARY_DIRS}
        )
        if(DPDK_${lib}_LIBRARY)
            list(APPEND DPDK_LIBRARY_FILES ${DPDK_${lib}_LIBRARY})
        endif()
    endforeach()
else()
    # 查找单个 libdpdk 库（DPDK 20.11+）
    find_library(DPDK_dpdk_LIBRARY
        NAMES dpdk
        HINTS ${DPDK_LIBRARY_HINTS}
    )

    if(DPDK_dpdk_LIBRARY)
        set(DPDK_LIBRARY_FILES ${DPDK_dpdk_LIBRARY})
        set(DPDK_LIBRARIES dpdk)
    else()
        # 尝试查找单独的 DPDK 组件库
        set(DPDK_COMPONENTS
            rte_eal
            rte_mempool
            rte_mbuf
            rte_ethdev
            rte_ring
            rte_hash
            rte_kvargs
            rte_net
            rte_meter
            rte_timer
            rte_cmdline
        )

        foreach(comp ${DPDK_COMPONENTS})
            find_library(DPDK_${comp}_LIBRARY
                NAMES ${comp}
                HINTS ${DPDK_LIBRARY_HINTS}
            )
            if(DPDK_${comp}_LIBRARY)
                list(APPEND DPDK_LIBRARY_FILES ${DPDK_${comp}_LIBRARY})
                list(APPEND DPDK_LIBRARIES ${comp})
            endif()
        endforeach()
    endif()
endif()

# 获取版本号
if(PC_DPDK_FOUND)
    set(DPDK_VERSION ${PC_DPDK_VERSION})
elseif(DPDK_INCLUDE_DIR)
    # 从 rte_version.h 读取版本
    set(DPDK_VERSION_FILE "${DPDK_INCLUDE_DIR}/rte_version.h")
    if(EXISTS "${DPDK_VERSION_FILE}")
        file(STRINGS "${DPDK_VERSION_FILE}" DPDK_VERSION_MAJOR REGEX "^#define[ \t]+RTE_VER_YEAR[ \t]+([0-9]+)")
        file(STRINGS "${DPDK_VERSION_FILE}" DPDK_VERSION_MINOR REGEX "^#define[ \t]+RTE_VER_MONTH[ \t]+([0-9]+)")
        file(STRINGS "${DPDK_VERSION_FILE}" DPDK_VERSION_RELEASE REGEX "^#define[ \t]+RTE_VER_MINOR[ \t]+([0-9]+)")

        string(REGEX REPLACE "^#define[ \t]+RTE_VER_YEAR[ \t]+" "" DPDK_VERSION_MAJOR "${DPDK_VERSION_MAJOR}")
        string(REGEX REPLACE "^#define[ \t]+RTE_VER_MONTH[ \t]+" "" DPDK_VERSION_MINOR "${DPDK_VERSION_MINOR}")
        string(REGEX REPLACE "^#define[ \t]+RTE_VER_MINOR[ \t]+" "" DPDK_VERSION_RELEASE "${DPDK_VERSION_RELEASE}")

        set(DPDK_VERSION "${DPDK_VERSION_MAJOR}.${DPDK_VERSION_MINOR}.${DPDK_VERSION_RELEASE}")
    endif()
endif()

# 处理标准参数
include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(DPDK
    REQUIRED_VARS DPDK_INCLUDE_DIR DPDK_LIBRARIES
    VERSION_VAR DPDK_VERSION
)

# 设置输出变量
if(DPDK_FOUND)
    set(DPDK_INCLUDE_DIRS ${DPDK_INCLUDE_DIR})

    if(NOT DPDK_LIBRARIES)
        set(DPDK_LIBRARIES dpdk)
    endif()

    # 创建导入目标
    if(NOT TARGET DPDK::dpdk)
        add_library(DPDK::dpdk INTERFACE IMPORTED)

        target_include_directories(DPDK::dpdk INTERFACE
            "${DPDK_INCLUDE_DIRS}"
        )

        if(DPDK_LIBRARY_FILES)
            target_link_libraries(DPDK::dpdk INTERFACE
                ${DPDK_LIBRARY_FILES}
            )
        elseif(PC_DPDK_FOUND)
            # 使用 pkg-config 链接
            target_link_libraries(DPDK::dpdk INTERFACE
                ${PC_DPDK_LDFLAGS_OTHER}
            )
            target_link_directories(DPDK::dpdk INTERFACE
                ${PC_DPDK_LIBRARY_DIRS}
            )
            target_link_libraries(DPDK::dpdk INTERFACE
                ${PC_DPDK_LIBRARIES}
            )
        else()
            target_link_libraries(DPDK::dpdk INTERFACE
                ${DPDK_LIBRARIES}
            )
        endif()

        # DPDK 需要的编译选项
        target_compile_options(DPDK::dpdk INTERFACE
            -include ${DPDK_INCLUDE_DIRS}/rte_config.h
        )

        # 链接选项（DPDK 常见依赖）
        target_link_options(DPDK::dpdk INTERFACE
            -Wl,--no-as-needed
        )

        # 链接 pthread（DPDK 依赖）
        if(Threads_FOUND)
            target_link_libraries(DPDK::dpdk INTERFACE Threads::Threads)
        endif()
    endif()

    # 打印信息（仅在详细模式）
    if(NOT DPDK_FIND_QUIETLY)
        message(STATUS "Found DPDK: ${DPDK_VERSION}")
        message(STATUS "  Include dirs: ${DPDK_INCLUDE_DIRS}")
        message(STATUS "  Libraries: ${DPDK_LIBRARIES}")
    endif()

    mark_as_advanced(DPDK_INCLUDE_DIR DPDK_LIBRARIES)
endif()

# 辅助函数：添加 DPDK 依赖
function(dpdk_add_executable target)
    if(NOT DPDK_FOUND)
        message(FATAL_ERROR "DPDK not found")
    endif()

    add_executable(${target} ${ARGN})
    target_link_libraries(${target} PRIVATE DPDK::dpdk)

    # 设置必要的编译选项
    target_compile_options(${target} PRIVATE
        -include ${DPDK_INCLUDE_DIRS}/rte_config.h
    )

    # 链接选项
    target_link_options(${target} PRIVATE
        -Wl,--no-as-needed
    )
endfunction()
