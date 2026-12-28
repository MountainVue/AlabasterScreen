#include "alabaster_screen/input_shaper.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace alabaster_screen {

namespace {

std::string upper(std::string text) {
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

ShaperAxis* find_axis(InputShaper& shaper, char letter) {
    if (letter == 'x' || letter == 'X') return &shaper.axes[0];
    if (letter == 'y' || letter == 'Y') return &shaper.axes[1];
    return nullptr;
}

/** A value from another source than the measurement says nothing about vibration. */
void set_values(ShaperAxis& axis, const std::string& type, double frequency) {
    constexpr double kRounding = 0.06;
    if (axis.type != type || std::abs(axis.frequency - frequency) > kRounding) axis.fit = {};
    axis.type = type;
    axis.frequency = frequency;
}

void finish_testing(InputShaper& shaper) {
    for (ShaperAxis& axis : shaper.axes) {
        if (axis.phase == ShaperAxis::Phase::Testing) axis.phase = ShaperAxis::Phase::Calculating;
    }
}

} // namespace

bool InputShaper::measuring() const {
    return std::any_of(axes.begin(), axes.end(), [](const ShaperAxis& a) { return a.phase != ShaperAxis::Phase::Idle; });
}

void apply_shaper_settings(InputShaper& shaper, JsonObjectConst settings) {
    JsonObjectConst section = settings["input_shaper"];
    shaper.present = !section.isNull();
    shaper.can_measure = !settings["resonance_tester"].isNull();
    for (std::size_t i = 0; i < shaper.axes.size(); ++i) {
        const std::string suffix = i == 0 ? "_x" : "_y";
        ShaperAxis& axis = shaper.axes[i];
        axis.type = upper(section["shaper_type" + suffix] | (section["shaper_type"] | ""));
        axis.frequency = section["shaper_freq" + suffix] | 0.0;
        axis.fit = {};
    }
}

void begin_measuring(InputShaper& shaper, ShaperAxes axes) {
    using Phase = ShaperAxis::Phase;
    shaper.testing_frequency = 0;
    const bool x = axes != ShaperAxes::Y, y = axes != ShaperAxes::X;
    // Klipper names the axis under test only when there is more than one.
    shaper.axes[0].phase = x ? Phase::Testing : Phase::Idle;
    shaper.axes[1].phase = !y ? Phase::Idle : x ? Phase::Waiting : Phase::Testing;
}

void end_measuring(InputShaper& shaper) {
    for (ShaperAxis& axis : shaper.axes) axis.phase = ShaperAxis::Phase::Idle;
}

void apply_shaper_reply(InputShaper& shaper, std::string_view text) {
    using Phase = ShaperAxis::Phase;
    const std::string line(text);
    const auto contains = [&](const char* part) { return line.find(part); };
    char letter = 0, other = 0, type[24] = "";
    double frequency = 0;

    if (std::sscanf(line.c_str(), "// shaper_type_%c:%23s shaper_freq_%c:%lf", &letter, type, &other, &frequency) == 4) {
        if (ShaperAxis* axis = find_axis(shaper, letter)) set_values(*axis, upper(type), frequency);
    } else if (std::sscanf(line.c_str(), "// Recommended shaper_type_%c = %23[^,], shaper_freq_%c = %lf", &letter, type,
                           &other, &frequency) == 4) {
        ShaperAxis* axis = find_axis(shaper, letter);
        if (axis == nullptr) return;
        set_values(*axis, upper(type), frequency);
        axis->fit = axis->fits[axis->type];
        axis->phase = Phase::Idle;
    } else if (std::sscanf(line.c_str(), "// Calculating the best input shaper parameters for %c axis", &letter) == 1) {
        for (ShaperAxis& axis : shaper.axes) axis.fits.clear();
        finish_testing(shaper);
        ShaperAxis* axis = find_axis(shaper, letter);
        if (axis != nullptr && axis->phase != Phase::Idle) axis->phase = Phase::Calculating;
    } else if (std::sscanf(line.c_str(), "// Fitted shaper '%23[^']'", type) == 1) {
        double vibration = 0;
        const auto place = contains("vibrations = ");
        if (place == std::string::npos || std::sscanf(line.c_str() + place, "vibrations = %lf", &vibration) != 1) return;
        for (ShaperAxis& axis : shaper.axes) axis.fits[upper(type)].vibration = vibration;
    } else if (std::sscanf(line.c_str(), "// To avoid too much smoothing with '%23[^']'", type) == 1) {
        double acceleration = 0;
        const auto place = contains("max_accel <= ");
        if (place == std::string::npos || std::sscanf(line.c_str() + place, "max_accel <= %lf", &acceleration) != 1) return;
        for (ShaperAxis& axis : shaper.axes) axis.fits[upper(type)].max_acceleration = acceleration;
    } else if (!shaper.measuring()) {
        return;
    } else if (std::sscanf(line.c_str(), "// Testing axis %c", &letter) == 1) {
        finish_testing(shaper);
        shaper.testing_frequency = 0;
        if (ShaperAxis* axis = find_axis(shaper, letter)) axis->phase = Phase::Testing;
    } else if (std::sscanf(line.c_str(), "// Testing frequency %lf", &frequency) == 1) {
        shaper.testing_frequency = static_cast<int>(std::lround(frequency));
    } else if (contains("Wait for calculations") != std::string::npos) {
        finish_testing(shaper);
    }
}

double turn_shaper_frequency(double value, double step, bool up) {
    constexpr double kLowest = 20, kHighest = 150;
    const double next = std::round((value + (up ? step : -step)) * 10) / 10;
    if (up ? value >= kHighest : value <= kLowest) return value;
    return std::clamp(next, kLowest, kHighest);
}

} // namespace alabaster_screen
