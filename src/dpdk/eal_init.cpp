#include "dpdk/eal_init.hpp"

#include <cstring>
#include <iostream>

// DPDK 头文件
extern "C" {
#include <rte_lcore.h>
}


namespace l2fwd {
namespace dpdk {


// ============================================================================
// 默认 EAL 参数常量
// ============================================================================

namespace {
    // 默认程序名
    constexpr const char* DEFAULT_PROGRAM_NAME = "l2fwd";

    // 默认核心掩码（使用 core 0）
    constexpr const char* DEFAULT_CORE_MASK = "0x1";

    // 默认内存通道数
    constexpr const char* DEFAULT_MEMORY_CHANNELS = "1";

    // 默认进程类型（auto）
    constexpr const char* DEFAULT_PROC_TYPE = "auto";
} // namespace


// ============================================================================
// 构造函数和析构函数实现
// ============================================================================

EalInitializer::EalInitializer()
    : initialized_(false),
      argc_(0),
      args_(),
      argv_()
{
    // 构造默认参数
    std::vector<std::string> default_args = {
        DEFAULT_PROGRAM_NAME,
        "-c", DEFAULT_CORE_MASK,
        "-n", DEFAULT_MEMORY_CHANNELS,
        "--proc-type", DEFAULT_PROC_TYPE
    };

    initialize(default_args);
}


EalInitializer::EalInitializer(const std::vector<std::string>& args)
    : initialized_(false),
      argc_(0),
      args_(),
      argv_()
{
    if (args.empty()) {
        throw InvalidArgumentsException("EAL 参数列表不能为空");
    }

    initialize(args);
}


EalInitializer::~EalInitializer() {
    if (initialized_) {
        rte_eal_cleanup();
        initialized_ = false;
    }
}


// ============================================================================
// 状态查询实现
// ============================================================================

bool EalInitializer::is_initialized() const {
    return initialized_;
}


int EalInitializer::get_argc() const {
    return argc_;
}


std::vector<std::string> EalInitializer::get_args() const {
    return args_;
}


// ============================================================================
// 静态工具方法实现
// ============================================================================

bool EalInitializer::is_eal_global_initialized() {
    // 检查 EAL 是否已初始化
    // rte_eal_process_type() 在库加载后可能返回默认值，不可靠
    // 更可靠的方法是检查 lcore_count 是否大于 0
    // 注意：必须在首次初始化后才能正确检测

    // 检查 lcore 配置
    // 如果 EAL 已初始化，rte_lcore_count() 应该返回可用的 lcore 数量
    unsigned int lcore_count = rte_lcore_count();
    return (lcore_count > 0);
}


// ============================================================================
// 内部初始化方法实现
// ============================================================================

void EalInitializer::initialize(const std::vector<std::string>& args) {
    // 检查是否已经初始化
    if (is_eal_global_initialized()) {
        throw AlreadyInitializedException("EAL 已经初始化，不能重复初始化");
    }

    // 保存参数副本
    args_ = args;

    // 转换为 C 风格参数数组
    // 注意：必须使用 args_ 而不是 args，因为 c_str() 返回的指针需要指向
    // 生命周期足够长的字符串（args_ 是成员变量，会一直存在）
    argv_ = convert_args(args_);

    // argc 应该是不包括 nullptr 的参数数量
    argc_ = static_cast<int>(args_.size());

    // 调用 DPDK EAL 初始化
    // rte_eal_init 返回处理后的参数数量，-1 表示失败
    int ret = rte_eal_init(argc_, argv_.data());

    if (ret < 0) {
        // 获取可能的错误信息
        const char* error_msg = std::strerror(errno);
        std::string error = "EAL 初始化失败";
        if (error_msg != nullptr) {
            error += ": ";
            error += error_msg;
        }
        throw InitFailureException(error);
    }

    // rte_eal_init 成功
    initialized_ = true;

    // 打印初始化信息（可选）
    std::cout << "EAL 初始化成功" << std::endl;
    std::cout << "  参数数量: " << argc_ << std::endl;
    std::cout << "  程序名: " << args_[0] << std::endl;
}


std::vector<char*> EalInitializer::convert_args(
    const std::vector<std::string>& args) {

    std::vector<char*> result;
    result.reserve(args.size());

    for (const std::string& arg : args) {
        // const_cast 是必要的，因为 rte_eal_init 接受 char*[]
        // 但 DPDK 不会修改这些字符串
        result.push_back(const_cast<char*>(arg.c_str()));
    }

    // DPDK 要求 argv 数组以 nullptr 结尾
    result.push_back(nullptr);

    return result;
}


} // namespace dpdk
} // namespace l2fwd
