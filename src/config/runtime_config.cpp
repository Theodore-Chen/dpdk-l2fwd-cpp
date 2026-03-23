#include "config/runtime_config.hpp"

#include <sstream>

#include "common/constants.hpp"


namespace l2fwd {
namespace config {


// ============================================================================
// 构造函数和析构函数实现
// ============================================================================

RuntimeConfig::RuntimeConfig()
    : port_mask_(DEFAULT_PORT_MASK),
      queue_count_(DEFAULT_QUEUE_COUNT),
      stats_period_(DEFAULT_STATS_PERIOD),
      mac_updating_(DEFAULT_MAC_UPDATING),
      port_mapping_()
{
}


RuntimeConfig::~RuntimeConfig() = default;


// ============================================================================
// 端口掩码配置实现
// ============================================================================

void RuntimeConfig::set_port_mask(uint32_t mask) {
    std::string error_msg;
    if (!do_validate_port_mask(mask, error_msg)) {
        throw ValidationException("无效的端口掩码: " + error_msg);
    }

    std::lock_guard<std::mutex> lock(mutex_);
    port_mask_ = mask;
}


uint32_t RuntimeConfig::get_port_mask() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return port_mask_;
}


// ============================================================================
// 队列数量配置实现
// ============================================================================

void RuntimeConfig::set_queue_count(uint16_t count) {
    std::string error_msg;
    if (!do_validate_queue_count(count, error_msg)) {
        throw ValidationException("无效的队列数量: " + error_msg);
    }

    std::lock_guard<std::mutex> lock(mutex_);
    queue_count_ = count;
}


uint16_t RuntimeConfig::get_queue_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_count_;
}


// ============================================================================
// 统计周期配置实现
// ============================================================================

void RuntimeConfig::set_stats_period(uint32_t period) {
    std::string error_msg;
    if (!do_validate_stats_period(period, error_msg)) {
        throw ValidationException("无效的统计周期: " + error_msg);
    }

    std::lock_guard<std::mutex> lock(mutex_);
    stats_period_ = period;
}


uint32_t RuntimeConfig::get_stats_period() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return stats_period_;
}


// ============================================================================
// MAC 地址更新配置实现
// ============================================================================

void RuntimeConfig::set_mac_updating(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    mac_updating_ = enabled;
}


bool RuntimeConfig::get_mac_updating() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return mac_updating_;
}


// ============================================================================
// 端口映射配置实现
// ============================================================================

void RuntimeConfig::set_port_mapping(const std::map<uint16_t, uint16_t>& mapping) {
    std::lock_guard<std::mutex> lock(mutex_);
    port_mapping_ = mapping;
}


void RuntimeConfig::set_port_mapping(uint16_t physical_port, uint16_t logical_port) {
    std::lock_guard<std::mutex> lock(mutex_);
    port_mapping_[physical_port] = logical_port;
}


std::map<uint16_t, uint16_t> RuntimeConfig::get_port_mapping() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return port_mapping_;
}


bool RuntimeConfig::get_port_mapping(uint16_t physical_port,
                                     uint16_t& logical_port) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto& it = port_mapping_.find(physical_port);
    if (it != port_mapping_.end()) {
        logical_port = it->second;
        return true;
    }
    return false;
}


void RuntimeConfig::clear_port_mapping() {
    std::lock_guard<std::mutex> lock(mutex_);
    port_mapping_.clear();
}


// ============================================================================
// 配置验证实现
// ============================================================================

bool RuntimeConfig::validate() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::string error_msg;
    if (!do_validate_port_mask(port_mask_, error_msg)) {
        return false;
    }
    if (!do_validate_queue_count(queue_count_, error_msg)) {
        return false;
    }
    if (!do_validate_stats_period(stats_period_, error_msg)) {
        return false;
    }

    return true;
}


void RuntimeConfig::validate_or_throw() const {
    if (!validate()) {
        throw ValidationException("配置验证失败");
    }
}


bool RuntimeConfig::validate_port_mask(uint32_t mask) {
    // 端口掩码不能为 0
    if (mask == 0) {
        return false;
    }

    // 检查是否超出最大端口数范围
    if (mask > (1ULL << common::MAX_PORTS) - 1) {
        return false;
    }

    return true;
}


bool RuntimeConfig::validate_queue_count(uint16_t count) {
    return count > 0 && count <= common::MAX_RX_QUEUES;
}


bool RuntimeConfig::validate_stats_period(uint32_t period) {
    return period >= MIN_STATS_PERIOD && period <= MAX_STATS_PERIOD;
}


// ============================================================================
// 配置重置实现
// ============================================================================

void RuntimeConfig::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    port_mask_ = DEFAULT_PORT_MASK;
    queue_count_ = DEFAULT_QUEUE_COUNT;
    stats_period_ = DEFAULT_STATS_PERIOD;
    mac_updating_ = DEFAULT_MAC_UPDATING;
    port_mapping_.clear();
}


std::string RuntimeConfig::get_summary() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::ostringstream oss;
    oss << "运行时配置摘要:\n";
    oss << "  端口掩码:        0x" << std::hex << port_mask_ << std::dec << "\n";
    oss << "  队列数量:        " << queue_count_ << "\n";
    oss << "  统计周期:        " << stats_period_ << " 秒\n";
    oss << "  MAC 地址更新:    " << (mac_updating_ ? "启用" : "禁用") << "\n";
    oss << "  端口映射数量:    " << port_mapping_.size();

    return oss.str();
}


// ============================================================================
// 私有验证方法实现
// ============================================================================

bool RuntimeConfig::do_validate_port_mask(uint32_t mask, std::string& error_msg) const {
    if (mask == 0) {
        error_msg = "端口掩码不能为 0";
        return false;
    }

    // 检查是否设置了超出 MAX_PORTS 范围的位
    // 对于 MAX_PORTS = 32，所有 uint32_t 的位都是有效的（无需检查）
    // 对于 MAX_PORTS < 32，需要检查高位是否被设置
    if (common::MAX_PORTS < 32) {
        // 使用 uint64_t 进行位移以避免溢出
        uint64_t max_mask = (static_cast<uint64_t>(1) << common::MAX_PORTS) - 1;
        if (static_cast<uint64_t>(mask) > max_mask) {
            error_msg = "端口掩码超出最大端口数范围 (最多支持 " +
                        std::to_string(common::MAX_PORTS) + " 个端口)";
            return false;
        }
    }

    return true;
}


bool RuntimeConfig::do_validate_queue_count(uint16_t count,
                                            std::string& error_msg) const {
    if (count == 0) {
        error_msg = "队列数量必须大于 0";
        return false;
    }

    if (count > common::MAX_RX_QUEUES) {
        error_msg = "队列数量超过最大值 (" +
                    std::to_string(common::MAX_RX_QUEUES) + ")";
        return false;
    }

    return true;
}


bool RuntimeConfig::do_validate_stats_period(uint32_t period,
                                             std::string& error_msg) const {
    if (period < MIN_STATS_PERIOD) {
        error_msg = "统计周期不能小于 " + std::to_string(MIN_STATS_PERIOD) + " 秒";
        return false;
    }

    if (period > MAX_STATS_PERIOD) {
        error_msg = "统计周期不能大于 " + std::to_string(MAX_STATS_PERIOD) + " 秒";
        return false;
    }

    return true;
}


} // namespace config
} // namespace l2fwd
