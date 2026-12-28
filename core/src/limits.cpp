#include "alabaster_screen/limits.hpp"

#include <algorithm>
#include <cmath>

namespace alabaster_screen {

namespace {

std::size_t index(Limit limit) { return static_cast<std::size_t>(limit); }

struct Range {
    double step;
    double lowest;
};

Range range(Limit limit) {
    switch (limit) {
    case Limit::Velocity: return {10, 10};
    case Limit::Acceleration: return {500, 500};
    case Limit::SquareCorner: return {0.5, 0.5};
    case Limit::MinimumCruise: return {0.05, 0};
    }
    return {};
}

} // namespace

bool MotionLimits::changed(Limit limit) const {
    const auto& a = now[index(limit)];
    const auto& b = configured[index(limit)];
    return a && b && std::abs(*a - *b) > 0.0005;
}

void apply_limits(LimitValues& values, JsonObjectConst source) {
    constexpr const char* kFields[] = {"max_velocity", "max_accel", "square_corner_velocity", "minimum_cruise_ratio"};
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (source[kFields[i]].is<double>()) values[i] = source[kFields[i]].as<double>();
    }
}

double highest_limit(const MotionLimits& limits, Limit limit) {
    constexpr double kHighestCruise = 0.95;
    if (limit == Limit::MinimumCruise) return kHighestCruise;
    return limits.configured[index(limit)].value_or(0);
}

double turn_limit(const MotionLimits& limits, Limit limit, double value, bool up) {
    const Range r = range(limit);
    const double end = up ? highest_limit(limits, limit) : r.lowest;
    if (up ? value >= end : value <= end) return value;
    const double next = std::round((value + (up ? r.step : -r.step)) * 1000) / 1000;
    return up ? std::min(next, end) : std::max(next, end);
}

} // namespace alabaster_screen
