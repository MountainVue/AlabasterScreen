#include "alabaster_screen/limits.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;

TEST_CASE("limits turn in steps between one step and printer.cfg") {
    MotionLimits limits;
    limits.configured = {{305, 10000, 5, 0.5}};
    CHECK(turn_limit(limits, Limit::Velocity, 300, true) == 305);
    CHECK(turn_limit(limits, Limit::Velocity, 305, true) == 305);
    CHECK(turn_limit(limits, Limit::Velocity, 10, false) == 10);
    CHECK(turn_limit(limits, Limit::Acceleration, 700, false) == 500);
    CHECK(turn_limit(limits, Limit::SquareCorner, 5, false) == 4.5);
    CHECK(turn_limit(limits, Limit::MinimumCruise, 0.05, false) == 0);
    CHECK(turn_limit(limits, Limit::MinimumCruise, 0.95, true) == 0.95);
}

TEST_CASE("a limit above printer.cfg only goes down") {
    MotionLimits limits;
    limits.configured = {{300, 10000, 5, 0.5}};
    limits.now = {{300, 12000, 5, std::nullopt}};
    CHECK(turn_limit(limits, Limit::Acceleration, 12000, true) == 12000);
    CHECK(turn_limit(limits, Limit::Acceleration, 12000, false) == 11500);
    CHECK(limits.changed(Limit::Acceleration));
    CHECK_FALSE(limits.changed(Limit::Velocity));
    CHECK_FALSE(limits.changed(Limit::MinimumCruise));
}
