#include "alabaster_screen/quick_controls.hpp"

#include <algorithm>

namespace alabaster_screen {

std::vector<QuickControl> quick_controls(const PrinterState& state, const std::vector<PowerDevice>& devices, bool camera) {
    using Kind = QuickControl::Kind;
    std::vector<QuickControl> result{{"files", Kind::Files}, {"home", Kind::HomeAll}, {"filament", Kind::Filament}};
    if (state.mesh) result.push_back({"bed_mesh", Kind::BedMesh});
    if (!state.macros.empty()) result.push_back({"macros", Kind::Macros});
    for (std::size_t i = 0; i < state.outputs.size(); ++i) {
        const Output& output = state.outputs[i];
        const bool toggles = output.kind == OutputKind::Switch || output.kind == OutputKind::Light;
        if (toggles) result.push_back({output.object, Kind::Output, i});
    }
    for (std::size_t i = 0; i < devices.size(); ++i) result.push_back({"power " + devices[i].id, Kind::Power, i});
    result.push_back({"motors_off", Kind::MotorsOff});
    result.push_back({"outputs", Kind::Outputs});
    if (camera) result.push_back({"camera", Kind::Camera});
    return result;
}

std::vector<QuickControl> shown_quick_controls(const std::vector<QuickControl>& all,
                                               const std::optional<std::vector<std::string>>& show) {
    std::vector<QuickControl> result;
    for (const QuickControl& control : all) {
        if (result.size() == kMaxQuickControls) break;
        if (!show || std::find(show->begin(), show->end(), control.id) != show->end()) result.push_back(control);
    }
    return result;
}

} // namespace alabaster_screen
