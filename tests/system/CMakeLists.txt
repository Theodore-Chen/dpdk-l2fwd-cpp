# 系统测试 CMakeLists.txt

# 系统测试可执行文件 (--no-pci，无硬件依赖)
add_executable(test_l2fwd_system
    test_l2fwd_system.cpp
)

# 链接公共库
target_link_libraries(test_l2fwd_system
    PRIVATE
    l2fwd_common
)

# 设置包含目录
target_include_directories(test_l2fwd_system
    PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/include
)

# 添加到测试目标
add_test(NAME system_test COMMAND test_l2fwd_system)


# ============================================================================
# 真实硬件系统测试（需要网卡绑定到 vfio-pci）
# ============================================================================

add_executable(test_l2fwd_hardware
    test_l2fwd_hardware.cpp
)

target_link_libraries(test_l2fwd_hardware
    PRIVATE
    l2fwd_common
)

target_include_directories(test_l2fwd_hardware
    PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/include
)

# 添加到测试目标（手动运行，需要硬件）
add_test(NAME hardware_test COMMAND test_l2fwd_hardware)

# 设置硬件测试属性（默认不运行，需要手动指定）
set_tests_properties(hardware_test PROPERTIES
    LABELS "hardware"
)
