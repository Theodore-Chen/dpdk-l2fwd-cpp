# 系统测试 CMakeLists.txt

# 系统测试可执行文件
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
