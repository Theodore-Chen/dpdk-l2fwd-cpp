#include <app/app_context.hpp>
#include <sstream>
#include <algorithm>


namespace l2fwd {
namespace app {


namespace {
    // 常量定义
    constexpr uint32_t MIN_STATS_PERIOD_MS = 100;        // 100ms
    constexpr uint32_t MAX_STATS_PERIOD_MS = 3600000;    // 1 小时
    constexpr uint16_t MAX_QUEUES_PER_LCORE = 16;
}


void AppContext::validate() const {
    // 验证端口掩码
    if (port_mask == 0) {
        throw ConfigValidationException("端口掩码不能为 0");
    }

    // 验证队列数量
    if (queues_per_lcore == 0) {
        throw ConfigValidationException("队列数量不能为 0");
    }
    if (queues_per_lcore > MAX_QUEUES_PER_LCORE) {
        throw ConfigValidationException("队列数量超过最大值: " +
                                        std::to_string(MAX_QUEUES_PER_LCORE));
    }

    // 验证统计周期
    if (stats_period_ms < MIN_STATS_PERIOD_MS) {
        throw ConfigValidationException("统计周期过小: 最小值 " +
                                        std::to_string(MIN_STATS_PERIOD_MS) + " ms");
    }
    if (stats_period_ms > MAX_STATS_PERIOD_MS) {
        throw ConfigValidationException("统计周期过大: 最大值 " +
                                        std::to_string(MAX_STATS_PERIOD_MS) + " ms");
    }
}


std::string AppContext::get_summary() const {
    std::ostringstream oss;

    // 统计启用端口数量
    uint32_t port_count = 0;
    uint32_t mask = port_mask;
    while (mask) {
        port_count += mask & 1;
        mask >>= 1;
    }

    oss << "端口数量: " << port_count << ", ";
    oss << "队列数/lcore: " << queues_per_lcore << ", ";
    oss << "统计周期: " << (stats_period_ms / 1000) << "s, ";
    oss << "MAC 更新: " << (mac_updating ? "启用" : "禁用");

    return oss.str();
}


} // namespace app
} // namespace l2fwd
