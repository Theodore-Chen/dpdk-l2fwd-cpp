// test_main.cpp - Google Test 主入口
//
// 本文件作为测试框架的主入口点，提供：
// - 测试初始化
// - 测试环境设置
// - 公共测试辅助功能

#include <gtest/gtest.h>
#include <iostream>

// 测试主函数
// 注意：当链接 GTest::gtest_main 时，此函数可以省略
// 这里保留以便需要自定义初始化时使用
int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);

    // 打印测试信息
    std::cout << "========================================\n";
    std::cout << "  l2fwd-refact 测试套件\n";
    std::cout << "========================================\n";
    std::cout << "  C++ 标准: C++17\n";
    std::cout << "  测试框架: Google Test\n";
    std::cout << "========================================\n";
    std::cout << std::endl;

    return RUN_ALL_TESTS();
}
