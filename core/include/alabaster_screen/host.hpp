#pragma once

#include "alabaster_screen/printer_state.hpp"

#include <ArduinoJson.h>

#include <optional>
#include <string>

namespace alabaster_screen {

/** What the firmware of a Raspberry Pi says about its power supply. */
enum class HostPower {
    Good,
    /** Good now, but the voltage has been too low since the computer started. */
    WasLow,
    Low,
    /** The processor is slowed down, by heat for instance. */
    Throttled,
};

/** The computer that runs Klipper. Sizes are in bytes. */
struct Host {
    /** Moonraker has answered with its readings. */
    bool loaded = false;
    /** The computer's model, or its operating system when it does not say. */
    std::string model;
    int cores = 0;
    /** 0-100 */
    double cpu = 0;
    double memory_used = 0;
    double memory_total = 0;
    std::optional<double> temperature;
    /** Seconds. */
    double uptime = 0;
    /** None: not a Raspberry Pi. */
    std::optional<HostPower> power;
    double disk_free = 0;
    /** 0 until it is known. */
    double disk_total = 0;
};

/** Moonraker's `machine.proc_stats`. */
void apply_host_stats(Host& host, JsonVariantConst stats);

/** Moonraker's `machine.system_info`. */
void apply_system_info(Host& host, JsonVariantConst info);

enum class Restart { Klipper, Firmware, Moonraker, Screen, Host, ShutDown };

/** Only this screen may restart in the middle of a print or a calibration. */
bool can_restart(const PrinterState& state, Restart restart);

} // namespace alabaster_screen
