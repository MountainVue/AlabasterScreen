#pragma once

#include "alabaster_screen/printer_state.hpp"

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <vector>

namespace alabaster_screen {

enum class PowerStatus {
    On,
    Off,
    /** Moonraker is still finding out. */
    Starting,
    /** Moonraker cannot reach it. */
    Failed,
};

/** A relay, a smart plug or the like that Moonraker can switch. */
struct PowerDevice {
    /** What Moonraker calls it. */
    std::string id;
    std::string name;
    PowerStatus status = PowerStatus::Starting;
    bool locked_while_printing = false;
};

std::optional<PowerDevice> parse_power_device(JsonVariantConst device);

/**
 * Moonraker refuses to switch a locked device during a print. Without Klipper
 * `state` is the last known one, and there is no print left to protect.
 */
bool is_locked(const PrinterState& state, bool klipper_ready, const PowerDevice& device);

bool can_switch(const PrinterState& state, bool klipper_ready, const PowerDevice& device);

} // namespace alabaster_screen
