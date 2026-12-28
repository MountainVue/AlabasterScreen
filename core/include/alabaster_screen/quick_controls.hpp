#pragma once

#include "alabaster_screen/power.hpp"
#include "alabaster_screen/printer_state.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace alabaster_screen {

/** A button that Home can show under Quick controls. */
struct QuickControl {
    enum class Kind { Files, HomeAll, Filament, BedMesh, Macros, Output, Power, MotorsOff, Outputs, Camera };
    /** How the configuration names it. */
    std::string id;
    Kind kind;
    /** In `PrinterState::outputs` or the list of power devices. */
    std::size_t place = 0;
};

inline constexpr std::size_t kMaxQuickControls = 8;

/** Everything this printer has a button for, in the order Home shows them. */
std::vector<QuickControl> quick_controls(const PrinterState& state, const std::vector<PowerDevice>& devices, bool camera);

/** Those that `show` names, or the first ones; never more than there is room for. */
std::vector<QuickControl> shown_quick_controls(const std::vector<QuickControl>& all,
                                               const std::optional<std::vector<std::string>>& show);

} // namespace alabaster_screen
