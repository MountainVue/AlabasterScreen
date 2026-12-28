#include "alabaster_screen/input_shaper.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;
using Phase = ShaperAxis::Phase;

TEST_CASE("the shaper follows both axes through a measurement") {
    InputShaper shaper;
    begin_measuring(shaper, ShaperAxes::Both);
    CHECK(shaper.axes[0].phase == Phase::Testing);
    CHECK(shaper.axes[1].phase == Phase::Waiting);
    apply_shaper_reply(shaper, "// Testing axis x");
    apply_shaper_reply(shaper, "// Testing frequency 62 Hz");
    CHECK(shaper.testing_frequency == 62);
    apply_shaper_reply(shaper, "// Testing axis y");
    CHECK(shaper.axes[0].phase == Phase::Calculating);
    CHECK(shaper.axes[1].phase == Phase::Testing);
    CHECK(shaper.testing_frequency == 0);

    apply_shaper_reply(shaper, "// Calculating the best input shaper parameters for x axis");
    CHECK(shaper.axes[1].phase == Phase::Calculating);
    apply_shaper_reply(shaper, "// Fitted shaper 'zv' frequency = 61.0 Hz (vibrations = 9.1%, smoothing ~= 0.05)");
    apply_shaper_reply(shaper, "// To avoid too much smoothing with 'zv', suggested max_accel <= 14200 mm/sec^2");
    apply_shaper_reply(shaper, "// Fitted shaper 'mzv' frequency = 58.2 Hz (vibrations = 1.7%, smoothing ~= 0.09)");
    apply_shaper_reply(shaper, "// To avoid too much smoothing with 'mzv', suggested max_accel <= 6600 mm/sec^2");
    apply_shaper_reply(shaper, "// Recommended shaper_type_x = mzv, shaper_freq_x = 58.2 Hz");
    const ShaperAxis& x = shaper.axes[0];
    CHECK(x.type == "MZV");
    CHECK(x.frequency == doctest::Approx(58.2));
    CHECK(x.fit.vibration == 1.7);
    CHECK(x.fit.max_acceleration == 6600);
    CHECK(x.phase == Phase::Idle);
    CHECK(shaper.measuring());
    end_measuring(shaper);
    CHECK_FALSE(shaper.measuring());

    apply_shaper_reply(shaper, "// shaper_type_x:mzv shaper_freq_x:58.200 damping_ratio_x:0.100000");
    CHECK(shaper.axes[0].fit.vibration.has_value());
    apply_shaper_reply(shaper, "// shaper_type_x:ei shaper_freq_x:58.200 damping_ratio_x:0.100000");
    CHECK_FALSE(shaper.axes[0].fit.vibration.has_value());
}

TEST_CASE("another client's measurement does not start one here") {
    InputShaper shaper;
    apply_shaper_reply(shaper, "// Testing axis x");
    apply_shaper_reply(shaper, "// Testing frequency 62 Hz");
    CHECK_FALSE(shaper.measuring());
}

TEST_CASE("the shaper's frequency stays between 20 and 150 Hz") {
    CHECK(turn_shaper_frequency(48.2, 0.1, true) == doctest::Approx(48.3));
    CHECK(turn_shaper_frequency(148, 5, true) == 150);
    CHECK(turn_shaper_frequency(21, 5, false) == 20);
    CHECK(turn_shaper_frequency(0, 1, true) == 20);
    CHECK(turn_shaper_frequency(170, 5, true) == 170);
    CHECK(turn_shaper_frequency(170, 5, false) == 150);
}
