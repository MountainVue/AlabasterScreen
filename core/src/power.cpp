#include "alabaster_screen/power.hpp"

namespace alabaster_screen {

namespace {

PowerStatus parse_status(const std::string& status) {
    if (status == "on") return PowerStatus::On;
    if (status == "off") return PowerStatus::Off;
    return status == "init" ? PowerStatus::Starting : PowerStatus::Failed;
}

} // namespace

std::optional<PowerDevice> parse_power_device(JsonVariantConst device) {
    const std::string id = device["device"] | "";
    if (id.empty()) return std::nullopt;
    return PowerDevice{id, display_label("power " + id), parse_status(device["status"] | ""),
                       device["locked_while_printing"] | false};
}

bool is_locked(const PrinterState& state, bool klipper_ready, const PowerDevice& device) {
    return klipper_ready && device.locked_while_printing && state.job == JobState::Printing;
}

bool can_switch(const PrinterState& state, bool klipper_ready, const PowerDevice& device) {
    const bool known = device.status == PowerStatus::On || device.status == PowerStatus::Off;
    return known && !is_locked(state, klipper_ready, device);
}

} // namespace alabaster_screen
