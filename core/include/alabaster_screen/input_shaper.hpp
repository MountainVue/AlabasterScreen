#pragma once

#include <ArduinoJson.h>

#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace alabaster_screen {

inline constexpr std::array<const char*, 6> kShaperTypes{"ZV", "MZV", "ZVD", "EI", "2HUMP_EI", "3HUMP_EI"};

/** What one axis measured with one type of shaper. */
struct ShaperFit {
    /** Percent. */
    std::optional<double> vibration;
    /** The highest acceleration that does not smooth too much, in mm/s². */
    std::optional<double> max_acceleration;
};

struct ShaperAxis {
    enum class Phase { Idle, Waiting, Testing, Calculating };

    /** One of `kShaperTypes`, another that Klipper knows, or empty until it is known. */
    std::string type;
    /** Hz; 0 when the axis has no shaper. */
    double frequency = 0;
    /** Of the values above, when they were measured since Klipper started. */
    ShaperFit fit;
    Phase phase = Phase::Idle;
    std::map<std::string, ShaperFit> fits;
};

struct InputShaper {
    /** There is an `[input_shaper]`, whose values can be changed. */
    bool present = false;
    /** There is a `[resonance_tester]`. */
    bool can_measure = false;
    /** X and Y. */
    std::array<ShaperAxis, 2> axes;
    /** What the axis under test is shaken at, in Hz. */
    int testing_frequency = 0;

    bool measuring() const;
};

enum class ShaperAxes { X, Y, Both };

/** The values Klipper started with. */
void apply_shaper_settings(InputShaper& shaper, JsonObjectConst settings);

void begin_measuring(InputShaper& shaper, ShaperAxes axes);
void end_measuring(InputShaper& shaper);

/** Klipper has no status for the shaper, so its lines on the console are the only source. */
void apply_shaper_reply(InputShaper& shaper, std::string_view line);

/** One press away, within 20-150 Hz. */
double turn_shaper_frequency(double value, double step, bool up);

} // namespace alabaster_screen
