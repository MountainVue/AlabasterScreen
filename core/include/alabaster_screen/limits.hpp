#pragma once

#include <ArduinoJson.h>

#include <array>
#include <optional>

namespace alabaster_screen {

enum class Limit { Velocity, Acceleration, SquareCorner, MinimumCruise };

inline constexpr std::array<Limit, 4> kLimits{Limit::Velocity, Limit::Acceleration, Limit::SquareCorner,
                                              Limit::MinimumCruise};

/** In Klipper's units, by `Limit`; the cruise ratio is 0-1. None: Klipper does not report it. */
using LimitValues = std::array<std::optional<double>, kLimits.size()>;

struct MotionLimits {
    LimitValues now;
    /** From `printer.cfg`. */
    LimitValues configured;

    /** Known, and different from `printer.cfg`. */
    bool changed(Limit limit) const;
};

/** Reads the limits in a `toolhead` status or a `[printer]` section. */
void apply_limits(LimitValues& values, JsonObjectConst source);

/** The highest the screen sets a limit to. */
double highest_limit(const MotionLimits& limits, Limit limit);

/**
 * One press away from `value`. A limit above `printer.cfg`, set by a macro or
 * the print, only goes down.
 */
double turn_limit(const MotionLimits& limits, Limit limit, double value, bool up);

} // namespace alabaster_screen
