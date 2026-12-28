#include "alabaster_screen/host.hpp"

namespace alabaster_screen {

namespace {

/** The bits of `vcgencmd get_throttled`. */
HostPower parse_power(std::uint32_t bits) {
    constexpr std::uint32_t kLowNow = 0x1;
    constexpr std::uint32_t kSlowedNow = 0xE;
    constexpr std::uint32_t kLowBefore = 0x10000;
    if (bits & kLowNow) return HostPower::Low;
    if (bits & kSlowedNow) return HostPower::Throttled;
    return bits & kLowBefore ? HostPower::WasLow : HostPower::Good;
}

} // namespace

void apply_host_stats(Host& host, JsonVariantConst stats) {
    constexpr double kKilobyte = 1024;
    host.loaded = true;
    host.cpu = stats["system_cpu_usage"]["cpu"] | 0.0;
    host.memory_used = (stats["system_memory"]["used"] | 0.0) * kKilobyte;
    host.memory_total = (stats["system_memory"]["total"] | 0.0) * kKilobyte;
    host.uptime = stats["system_uptime"] | 0.0;
    JsonVariantConst temperature = stats["cpu_temp"];
    host.temperature = temperature.is<double>() ? std::optional(temperature.as<double>()) : std::nullopt;
    JsonVariantConst bits = stats["throttled_state"]["bits"];
    host.power = bits.is<std::uint32_t>() ? std::optional(parse_power(bits.as<std::uint32_t>())) : std::nullopt;
}

void apply_system_info(Host& host, JsonVariantConst info) {
    host.model = info["cpu_info"]["model"] | "";
    if (host.model.empty()) host.model = info["distribution"]["name"] | "";
    host.cores = info["cpu_info"]["cpu_count"] | 0;
}

bool can_restart(const PrinterState& state, Restart restart) {
    if (restart == Restart::Screen) return true;
    return state.job != JobState::Unknown && !has_active_job(state) && !state.z_calibration.active;
}

} // namespace alabaster_screen
