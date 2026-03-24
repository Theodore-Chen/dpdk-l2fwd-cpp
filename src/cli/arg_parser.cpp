#include "cli/arg_parser.hpp"

#include <cstdio>
#include <cstring>
#include <charconv>

#include "common/constants.hpp"
#include "common/result.hpp"


namespace l2fwd {
namespace cli {


// ============================================================================
// 错误创建辅助函数
// ============================================================================

namespace {

/// @brief 创建参数解析错误
inline common::result<void, ArgParseError> make_error(
    ArgParseErrorCode code, const std::string& msg) {
    return common::err<void, ArgParseError>(ArgParseError(code, msg));
}

/// @brief 创建配置错误（返回 Result<AppConfig, ArgParseError>）
template <typename T = AppConfig>
inline common::result<T, ArgParseError> make_config_error(
    ArgParseErrorCode code, const std::string& msg) {
    return common::err<T, ArgParseError>(ArgParseError(code, msg));
}

} // anonymous namespace


// ============================================================================
// 常量定义
// ============================================================================

const char* const ArgParser::VERSION = "1.0.0";


// ============================================================================
// 公共方法实现
// ============================================================================

common::result<AppConfig, ArgParseError> ArgParser::parse(int argc, char* argv[]) {
    // 提取程序名称
    if (argc > 0 && argv[0] != nullptr) {
        const char* prog = argv[0];
        const char* slash = std::strrchr(prog, '/');
        program_name_ = (slash != nullptr) ? (slash + 1) : prog;
    } else {
        program_name_ = "l2fwd";
    }

    // 转换为字符串向量
    std::vector<std::string> args;
    args.reserve(static_cast<size_t>(argc));
    for (int i = 0; i < argc; ++i) {
        if (argv[i] != nullptr) {
            args.push_back(argv[i]);
        }
    }

    return parse(args);
}


common::result<AppConfig, ArgParseError> ArgParser::parse(const std::vector<std::string>& args) {
    AppConfig config;

    if (args.empty()) {
        return config;
    }

    // 设置程序名称
    if (!args.empty()) {
        const std::string& prog = args[0];
        size_t slash_pos = prog.find_last_of('/');
        if (slash_pos != std::string::npos) {
            program_name_ = prog.substr(slash_pos + 1);
        } else {
            program_name_ = prog;
        }
    }

    // 查找分隔符 "--"
    size_t separator_pos = args.size();
    bool has_separator = false;

    for (size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--") {
            separator_pos = i;
            has_separator = true;
            break;
        }
    }

    // 分离 EAL 参数和应用参数
    // EAL 参数: 程序名到 -- 之间的参数（如果有 --）
    // 应用参数: -- 之后的参数（如果有 --），或包含 --help/--version 的参数

    std::vector<std::string> eal_args;
    std::vector<std::string> app_args;

    if (has_separator) {
        // 有 -- 分隔符
        // EAL 参数包含程序名
        eal_args.assign(args.begin(), args.begin() + static_cast<std::ptrdiff_t>(separator_pos));
        // 应用参数不包含 --
        app_args.assign(args.begin() + static_cast<std::ptrdiff_t>(separator_pos) + 1, args.end());
    } else {
        // 没有 -- 分隔符，检查是否有全局应用参数 (--help, --version, -h, -v)
        size_t app_arg_start = args.size();

        for (size_t i = 1; i < args.size(); ++i) {
            if (args[i] == "--help" || args[i] == "-h" ||
                args[i] == "--version" || args[i] == "-v") {
                app_arg_start = i;
                break;
            }
        }

        if (app_arg_start < args.size()) {
            // 找到全局应用参数
            eal_args.assign(args.begin(), args.begin() + static_cast<std::ptrdiff_t>(app_arg_start));
            app_args.assign(args.begin() + static_cast<std::ptrdiff_t>(app_arg_start), args.end());
        } else {
            // 没有 -- 分隔符，也没有全局应用参数，所有参数作为 EAL 参数
            eal_args = args;
        }
    }

    config.eal_args = eal_args;

    // 解析应用参数
    auto parse_result = parse_app_args(app_args, config);
    if (parse_result.is_err()) {
        // 获取错误并传播
        return common::result<AppConfig, ArgParseError>(parse_result.unwrap_err());
    }

    return config;
}


void ArgParser::print_help() const {
    std::printf("%s", get_help_text().c_str());
}


std::string ArgParser::get_help_text() const {
    std::string help;
    help += "用法: " + program_name_ + " [EAL_OPTIONS] -- [APP_OPTIONS]\n\n";
    help += "DPDK L2 Forward 应用 - 基于DPDK的二层转发程序\n\n";
    help += "EAL 选项 (在 -- 之前):\n";
    help += "  -c COREMASK         十六进制核心掩码 (例如: 0x2)\n";
    help += "  -l CORELIST         核心列表 (例如: 0,2,4)\n";
    help += "  -n NUM              内存通道数\n";
    help += "  --no-pci            禁用 PCI 扫描\n";
    help += "  --no-huge           禁用巨页内存\n";
    help += "  --vdev=DEVICE       虚拟设备 (例如: --vdev='net_tap0,iface=tap0')\n";
    help += "  详见 DPDK 文档: https://doc.dpdk.org/guides/linux_gsg/linux_eal_parameters.html\n\n";
    help += "应用选项 (在 -- 之后):\n";
    help += "  -p PORTMASK         端口掩码 (十六进制, 例如: 0x3 表示端口 0 和 1)\n";
    help += "  -q NQ               每个端口的队列数量 (默认: 1)\n";
    help += "  -T PERIOD           统计打印周期，单位秒 (默认: 10)\n";
    help += "  --no-mac-updating   禁用 MAC 地址更新\n";
    help += "  --portmap=CONFIG    端口映射配置 (格式: [port,queue])\n";
    help += "  --help              显示此帮助信息\n";
    help += "  --version           显示版本信息\n\n";
    help += "示例:\n";
    help += "  " + program_name_ + " -c 0xf -n 4 -- -p 0x3 -q 2 -T 5\n";
    help += "  使用核心 0-3，4 个内存通道，启用端口 0 和 1，每个端口 2 个队列，5秒打印统计\n\n";
    return help;
}


void ArgParser::print_version() const {
    std::printf("%s", get_version_text().c_str());
}


std::string ArgParser::get_version_text() const {
    return program_name_ + " 版本 " + VERSION + "\n"
           "基于 DPDK 的 L2 转发应用 C++17 重构实现\n";
}


// ============================================================================
// 私有方法实现
// ============================================================================

common::result<void, ArgParseError> ArgParser::parse_app_args(
    const std::vector<std::string>& args, AppConfig& config) {
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];

        // 处理 --help
        if (arg == "--help" || arg == "-h") {
            config.show_help = true;
            continue;
        }

        // 处理 --version
        if (arg == "--version" || arg == "-v") {
            config.show_version = true;
            continue;
        }

        // 处理 -p PORTMASK
        if (arg == "-p") {
            if (i + 1 >= args.size()) {
                return make_error(ArgParseErrorCode::missing_portmask_value,
                                 "参数 -p 需要端口掩码值");
            }
            const std::string& portmask = args[++i];
            if (!validate_portmask(portmask)) {
                return make_error(ArgParseErrorCode::invalid_portmask,
                                 "无效的端口掩码: " + portmask);
            }
            config.portmask = portmask;
            continue;
        }

        // 处理 -q NQ
        if (arg == "-q") {
            if (i + 1 >= args.size()) {
                return make_error(ArgParseErrorCode::missing_queues_value,
                                 "参数 -q 需要队列数量值");
            }
            const std::string& nq_str = args[++i];
            // 使用 std::from_chars 解析整数（不抛出异常）
            int nq = 0;
            const char* const nq_begin = nq_str.data();
            const char* const nq_end = nq_begin + nq_str.size();
            auto nq_result = std::from_chars(nq_begin, nq_end, nq);
            if (nq_result.ec != std::errc() || nq_result.ptr != nq_end) {
                return make_error(ArgParseErrorCode::invalid_queues_format,
                                 "无效的队列数量: " + nq_str);
            }
            if (nq <= 0 || nq > static_cast<int>(common::MAX_RX_QUEUES)) {
                return make_error(ArgParseErrorCode::invalid_queues_range,
                                 "队列数量必须在 1 到 " +
                                 std::to_string(common::MAX_RX_QUEUES) + " 之间");
            }
            config.n_queues = static_cast<uint16_t>(nq);
            continue;
        }

        // 处理 -T PERIOD
        if (arg == "-T") {
            if (i + 1 >= args.size()) {
                return make_error(ArgParseErrorCode::missing_stats_period_value,
                                 "参数 -T 需要统计周期值");
            }
            const std::string& period_str = args[++i];
            // 使用 std::from_chars 解析整数（不抛出异常）
            int period = 0;
            const char* const period_begin = period_str.data();
            const char* const period_end = period_begin + period_str.size();
            auto period_result = std::from_chars(period_begin, period_end, period);
            if (period_result.ec != std::errc() || period_result.ptr != period_end) {
                return make_error(ArgParseErrorCode::invalid_stats_period_format,
                                 "无效的统计周期: " + period_str);
            }
            if (period <= 0) {
                return make_error(ArgParseErrorCode::invalid_stats_period,
                                 "统计周期必须大于 0");
            }
            config.stats_period = static_cast<uint32_t>(period);
            continue;
        }

        // 处理 --no-mac-updating
        if (arg == "--no-mac-updating") {
            config.no_mac_updating = true;
            continue;
        }

        // 处理 --portmap=CONFIG
        if (arg.find("--portmap=") == 0) {
            config.portmap = arg.substr(10); // 跳过 "--portmap="
            continue;
        }

        // 处理 --portmap CONFIG
        if (arg == "--portmap") {
            if (i + 1 >= args.size()) {
                return make_error(ArgParseErrorCode::missing_portmap_value,
                                 "参数 --portmap 需要配置值");
            }
            config.portmap = args[++i];
            continue;
        }

        // 未知参数
        return make_error(ArgParseErrorCode::unknown_argument,
                         "未知参数: " + arg);
    }

    return common::ok<ArgParseError>();
}


bool ArgParser::validate_portmask(const std::string& mask) const {
    if (mask.empty()) {
        return false;
    }

    // 检查是否以 0x 或 0X 开头
    size_t start = 0;
    if (mask.size() >= 2 && mask[0] == '0' && (mask[1] == 'x' || mask[1] == 'X')) {
        start = 2;
    }

    if (start == mask.size()) {
        return false; // 只有 "0x" 前缀
    }

    // 检查剩余字符是否都是有效的十六进制数字
    for (size_t i = start; i < mask.size(); ++i) {
        char c = mask[i];
        if (!((c >= '0' && c <= '9') ||
              (c >= 'a' && c <= 'f') ||
              (c >= 'A' && c <= 'F'))) {
            return false;
        }
    }

    // 检查数值是否在合理范围内（使用 parse_hex）
    uint64_t value = parse_hex(mask);
    if (value == 0) {
        return false; // 至少需要启用一个端口
    }
    // 检查是否超出最大端口数
    if (value > (1ULL << common::MAX_PORTS) - 1) {
        return false;
    }

    return true;
}


bool ArgParser::validate_queues(uint16_t nq) const {
    return nq > 0 && nq <= common::MAX_RX_QUEUES;
}


bool ArgParser::validate_stats_period(uint32_t period) const {
    return period > 0 && period <= 3600; // 最多 1 小时
}


uint64_t ArgParser::parse_hex(const std::string& hex_str) const noexcept {
    uint64_t result = 0;
    size_t start = 0;

    // 跳过 0x 前缀
    if (hex_str.size() >= 2 && hex_str[0] == '0' &&
        (hex_str[1] == 'x' || hex_str[1] == 'X')) {
        start = 2;
    }

    for (size_t i = start; i < hex_str.size(); ++i) {
        char c = hex_str[i];
        result <<= 4;
        if (c >= '0' && c <= '9') {
            result += static_cast<uint64_t>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            result += static_cast<uint64_t>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            result += static_cast<uint64_t>(c - 'A' + 10);
        }
    }

    return result;
}


} // namespace cli
} // namespace l2fwd
