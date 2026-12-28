#pragma once

#include "alabaster_screen/printer_state.hpp"

#include <ArduinoJson.h>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace alabaster_screen {

enum class UpdateState {
    Current,
    Available,
    /** Moonraker refuses to update these. */
    LocalChanges,
    Damaged,
    Invalid,
};

/** What Moonraker calls this screen, see `scripts/moonraker_conf.py`. */
inline constexpr const char* kScreenSource = "AlabasterScreen";

/** One thing Moonraker's update manager keeps up to date. */
struct UpdateSource {
    /** What Moonraker calls it. */
    std::string id;
    std::string version;
    std::string remote_version;
    int commits_behind = 0;
    /** Only for the operating system's packages. */
    int packages = 0;
    bool system = false;
    /** Installed from one of MountainVue's repositories. */
    bool mountainvue = false;
    UpdateState state = UpdateState::Current;
};

struct Updates {
    /** Moonraker has answered with its list. */
    bool loaded = false;
    std::vector<UpdateSource> sources;
    /** The source being checked, or empty. */
    std::string checking;
    /** The sources to check after it, in order. */
    std::vector<std::string> queue;
    /** Whether the last check of a source succeeded; one without an entry has not been checked. */
    std::map<std::string, bool> checked;
    /** Something is being installed, by this screen or another client. */
    bool installing = false;
    /** What is being installed, or empty when Moonraker has not said. */
    std::string installing_id;
    /** Moonraker's latest line about it. */
    std::string output;

    const UpdateSource* find(const std::string& id) const;
    bool is_waiting(const std::string& id) const;
    /** One of MountainVue's sources, or one of the others, is being checked or waits for it. */
    bool is_checking(bool mountainvue) const;
};

/** Moonraker's `version_info`. */
std::vector<UpdateSource> parse_update_sources(JsonObjectConst version_info);

/** The last time this screen looked for a new version of itself without being asked. */
struct ScreenCheck {
    /** Seconds since the epoch; 0 for never. */
    double time = 0;
    bool succeeded = false;
};

/** This screen, when there is a new version of it; or null. */
const UpdateSource* screen_update(const Updates& updates);

std::optional<Notice> update_notice(const Updates& updates);

/** Moonraker refuses to check during a print. */
bool can_check_updates(const PrinterState& state);

/** An update may restart Klipper, which would end a paused print or a calibration too. */
bool can_install_updates(const PrinterState& state);

/** Without anyone asking for it: a heater that is on means the printer is about to be used. */
bool can_install_unattended(const PrinterState& state);

} // namespace alabaster_screen
