// test_arg_parser.cpp - 命令行参数解析器单元测试
//
// 测试覆盖范围:
// - 基本参数解析
// - EAL 参数和应用参数分离
// - 参数验证
// - 异常处理
// - 帮助信息生成

#include <gtest/gtest.h>

#include <vector>
#include <string>

#include "cli/arg_parser.hpp"


using namespace l2fwd::cli;


// ============================================================================
// 测试 Fixture: ArgParserTests
// ============================================================================

class ArgParserTests : public ::testing::Test {
protected:
    void SetUp() override {
        // ArgParser 使用默认构造函数自动初始化
        (void)parser; // 抑制未使用警告
    }

    void TearDown() override {
    }

    ArgParser parser;

    // 辅助函数：创建字符串向量
    std::vector<std::string> make_args(const std::vector<std::string>& args) {
        std::vector<std::string> result;
        result.push_back("l2fwd"); // 程序名
        result.insert(result.end(), args.begin(), args.end());
        return result;
    }
};


// ============================================================================
// 基础解析测试
// ============================================================================

TEST_F(ArgParserTests, EmptyArgs) {
    std::vector<std::string> args = {"l2fwd"};
    AppConfig config = parser.parse(args);

    EXPECT_FALSE(config.show_help);
    EXPECT_FALSE(config.show_version);
    EXPECT_EQ(config.portmask, "0x1");
    EXPECT_EQ(config.n_queues, 1);
    EXPECT_EQ(config.stats_period, 10);
    EXPECT_FALSE(config.no_mac_updating);
    EXPECT_TRUE(config.portmap.empty());
    EXPECT_EQ(config.eal_args.size(), 1u);
    EXPECT_EQ(config.eal_args[0], "l2fwd");
}


TEST_F(ArgParserTests, OnlyEalArgsNoSeparator) {
    std::vector<std::string> args = {"l2fwd", "-c", "0xf", "-n", "4"};
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.eal_args.size(), 5u);
    EXPECT_EQ(config.eal_args[0], "l2fwd");
    EXPECT_EQ(config.eal_args[1], "-c");
    EXPECT_EQ(config.eal_args[2], "0xf");
    EXPECT_EQ(config.eal_args[3], "-n");
    EXPECT_EQ(config.eal_args[4], "4");
}


TEST_F(ArgParserTests, WithSeparatorNoAppArgs) {
    std::vector<std::string> args = {"l2fwd", "-c", "0xf", "-n", "4", "--"};
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.eal_args.size(), 5u);
    EXPECT_EQ(config.eal_args[0], "l2fwd");
    EXPECT_EQ(config.eal_args[1], "-c");
    EXPECT_EQ(config.eal_args[2], "0xf");
    EXPECT_EQ(config.eal_args[3], "-n");
    EXPECT_EQ(config.eal_args[4], "4");
}


// ============================================================================
// 应用参数解析测试
// ============================================================================

TEST_F(ArgParserTests, ParsePortmask) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-p", "0xff"};
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.portmask, "0xff");
    EXPECT_EQ(config.eal_args.size(), 3u);
}


TEST_F(ArgParserTests, ParsePortmaskWithout0xPrefix) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-p", "ff"};
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.portmask, "ff");
}


TEST_F(ArgParserTests, ParseQueues) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-q", "4"};
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.n_queues, 4u);
}


TEST_F(ArgParserTests, ParseStatsPeriod) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-T", "30"};
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.stats_period, 30u);
}


TEST_F(ArgParserTests, ParseNoMacUpdating) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "--no-mac-updating"};
    AppConfig config = parser.parse(args);

    EXPECT_TRUE(config.no_mac_updating);
}


TEST_F(ArgParserTests, ParsePortmapWithEquals) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "--portmap=[0,0]"};
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.portmap, "[0,0]");
}


TEST_F(ArgParserTests, ParsePortmapWithSpace) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "--portmap", "[0,0]"};
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.portmap, "[0,0]");
}


TEST_F(ArgParserTests, ParseMultipleAppArgs) {
    std::vector<std::string> args = {
        "l2fwd", "-c", "0xf", "-n", "4", "--",
        "-p", "0x3", "-q", "2", "-T", "5", "--no-mac-updating"
    };
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.portmask, "0x3");
    EXPECT_EQ(config.n_queues, 2u);
    EXPECT_EQ(config.stats_period, 5u);
    EXPECT_TRUE(config.no_mac_updating);
    EXPECT_EQ(config.eal_args.size(), 5u);
}


// ============================================================================
// 帮助和版本测试
// ============================================================================

TEST_F(ArgParserTests, ParseHelpLong) {
    std::vector<std::string> args = {"l2fwd", "--help"};
    AppConfig config = parser.parse(args);

    EXPECT_TRUE(config.show_help);
}


TEST_F(ArgParserTests, ParseHelpShort) {
    std::vector<std::string> args = {"l2fwd", "-h"};
    AppConfig config = parser.parse(args);

    EXPECT_TRUE(config.show_help);
}


TEST_F(ArgParserTests, ParseVersionLong) {
    std::vector<std::string> args = {"l2fwd", "--version"};
    AppConfig config = parser.parse(args);

    EXPECT_TRUE(config.show_version);
}


TEST_F(ArgParserTests, ParseVersionShort) {
    std::vector<std::string> args = {"l2fwd", "-v"};
    AppConfig config = parser.parse(args);

    EXPECT_TRUE(config.show_version);
}


// ============================================================================
// 异常处理测试
// ============================================================================

TEST_F(ArgParserTests, MissingPortmaskValue) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-p"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


TEST_F(ArgParserTests, MissingQueuesValue) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-q"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


TEST_F(ArgParserTests, MissingStatsPeriodValue) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-T"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


TEST_F(ArgParserTests, MissingPortmapValue) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "--portmap"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


TEST_F(ArgParserTests, InvalidPortmaskFormat) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-p", "invalid"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


TEST_F(ArgParserTests, InvalidPortmaskZero) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-p", "0x0"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


TEST_F(ArgParserTests, InvalidQueuesValue) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-q", "abc"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


TEST_F(ArgParserTests, InvalidQueuesNegative) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-q", "-1"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


TEST_F(ArgParserTests, InvalidQueuesZero) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-q", "0"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


TEST_F(ArgParserTests, InvalidStatsPeriodValue) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-T", "abc"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


TEST_F(ArgParserTests, InvalidStatsPeriodZero) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-T", "0"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


TEST_F(ArgParserTests, UnknownArgument) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "--unknown"};

    EXPECT_THROW(parser.parse(args), l2fwd::cli::ArgParseException);
}


// ============================================================================
// 帮助信息测试
// ============================================================================

TEST_F(ArgParserTests, GetHelpText) {
    std::string help = parser.get_help_text();

    EXPECT_FALSE(help.empty());
    EXPECT_NE(help.find("用法:"), std::string::npos);
    EXPECT_NE(help.find("-p"), std::string::npos);
    EXPECT_NE(help.find("-q"), std::string::npos);
    EXPECT_NE(help.find("-T"), std::string::npos);
    EXPECT_NE(help.find("--no-mac-updating"), std::string::npos);
    EXPECT_NE(help.find("--portmap"), std::string::npos);
    EXPECT_NE(help.find("--help"), std::string::npos);
    EXPECT_NE(help.find("--version"), std::string::npos);
}


TEST_F(ArgParserTests, GetVersionText) {
    std::string version = parser.get_version_text();

    EXPECT_FALSE(version.empty());
    EXPECT_NE(version.find("版本"), std::string::npos);
    EXPECT_NE(version.find("1.0.0"), std::string::npos);
}


// ============================================================================
// 边界值测试
// ============================================================================

TEST_F(ArgParserTests, MaxValidQueues) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-q", "16"};
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.n_queues, 16u);
}


TEST_F(ArgParserTests, LargeStatsPeriod) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-T", "3600"};
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.stats_period, 3600u);
}


TEST_F(ArgParserTests, FullPortmask) {
    std::vector<std::string> args = {"l2fwd", "-c", "0x1", "--", "-p", "0xffffffff"};
    AppConfig config = parser.parse(args);

    EXPECT_EQ(config.portmask, "0xffffffff");
}


// ============================================================================
// 完整命令行测试
// ============================================================================

TEST_F(ArgParserTests, CompleteCommandLine) {
    std::vector<std::string> args = {
        "l2fwd",
        "-c", "0xf",
        "-n", "4",
        "--no-huge",
        "--",
        "-p", "0x3",
        "-q", "2",
        "-T", "5",
        "--no-mac-updating",
        "--portmap=[0,0],[1,1]"
    };
    AppConfig config = parser.parse(args);

    // 验证 EAL 参数
    EXPECT_EQ(config.eal_args.size(), 6u);
    EXPECT_EQ(config.eal_args[0], "l2fwd");
    EXPECT_EQ(config.eal_args[1], "-c");
    EXPECT_EQ(config.eal_args[2], "0xf");
    EXPECT_EQ(config.eal_args[3], "-n");
    EXPECT_EQ(config.eal_args[4], "4");
    EXPECT_EQ(config.eal_args[5], "--no-huge");

    // 验证应用参数
    EXPECT_EQ(config.portmask, "0x3");
    EXPECT_EQ(config.n_queues, 2u);
    EXPECT_EQ(config.stats_period, 5u);
    EXPECT_TRUE(config.no_mac_updating);
    EXPECT_EQ(config.portmap, "[0,0],[1,1]");
}


// ============================================================================
// 程序名提取测试
// ============================================================================

TEST_F(ArgParserTests, ExtractProgramNameWithoutPath) {
    std::vector<std::string> args = {"l2fwd", "--help"};
    AppConfig config = parser.parse(args);

    std::string help = parser.get_help_text();
    EXPECT_NE(help.find("l2fwd"), std::string::npos);
}


TEST_F(ArgParserTests, ExtractProgramNameWithPath) {
    std::vector<std::string> args = {"/usr/local/bin/l2fwd", "--help"};
    AppConfig config = parser.parse(args);

    std::string help = parser.get_help_text();
    EXPECT_NE(help.find("l2fwd"), std::string::npos);
    EXPECT_EQ(help.find("/usr/local/bin/"), std::string::npos);
}


// ============================================================================
// 字符数组接口测试
// ============================================================================

TEST_F(ArgParserTests, ParseCharArray) {
    char arg0[] = "l2fwd";
    char arg1[] = "-c";
    char arg2[] = "0x1";
    char arg3[] = "--";
    char arg4[] = "-p";
    char arg5[] = "0xf";

    char* argv[] = {arg0, arg1, arg2, arg3, arg4, arg5};
    int argc = 6;

    AppConfig config = parser.parse(argc, argv);

    EXPECT_EQ(config.portmask, "0xf");
    EXPECT_EQ(config.eal_args.size(), 3u);
}
