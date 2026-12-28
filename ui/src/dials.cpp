#include "alabaster_screen/ui/profile.hpp"

#include <algorithm>
#include <cmath>

namespace alabaster_screen::ui {

namespace {

struct Range {
    double step;
    double lowest;
    double highest;
};

/** The ranges are Alabaster's. */
Range range(Dial dial) {
    switch (dial) {
    case Dial::Speed: return {0.05, 0.1, 3};
    case Dial::Flow: return {0.01, 0.5, 1.5};
    case Dial::PartFan: return {0.05, 0, 1};
    case Dial::ZOffset: return {0.005, -2, 2};
    }
    return {};
}

} // namespace

double dial_value(const PrinterState& state, Dial dial) {
    switch (dial) {
    case Dial::Speed: return state.speed_factor;
    case Dial::Flow: return state.flow_factor;
    case Dial::PartFan: return state.fan_speed.value_or(0);
    case Dial::ZOffset: return state.z_offset;
    }
    return 0;
}

double turn_dial(Dial dial, double value, bool up) {
    const Range r = range(dial);
    // A value already outside, set elsewhere, is not dragged back in by a press the other way.
    const double lowest = std::min(r.lowest, value), highest = std::max(r.highest, value);
    return std::clamp(std::round((value + (up ? r.step : -r.step)) * 1000) / 1000, lowest, highest);
}

std::string row_picture_key(const GcodeFile& file) {
    return beside(file.path, file.metadata.small_thumbnail) + "?" + std::to_string(file.modified);
}

std::string limit_key(Limit limit) { return "limit " + std::to_string(static_cast<int>(limit)); }

std::string shaper_key(std::size_t axis) { return "shaper " + std::to_string(axis); }

std::string card_picture_key(const GcodeFile& file) {
    return beside(file.path, file.metadata.thumbnail) + "?" + std::to_string(file.modified);
}

} // namespace alabaster_screen::ui
