#pragma once

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace alabaster_screen {

struct BedScrew {
    std::string name; // as shown
    double x = 0;
    double y = 0;
};

/** How far to turn one screw, from `screws_tilt_adjust`. */
struct ScrewTurn {
    /** The screw the others are measured against. */
    bool reference = false;
    bool clockwise = false;
    /** Sixtieths of a turn. */
    int minutes = 0;

    /** Within the 6 minutes Klipper's manual calls good enough. */
    bool level() const { return !reference && minutes < 6; }
};

/** Measuring the screws with the probe. */
struct ScrewTilt {
    std::vector<BedScrew> screws;
    /** One for each screw, or none before the first measurement. */
    std::vector<std::optional<ScrewTurn>> turns;
};

/** Adjusting the screws one by one against a sheet of paper. */
struct ScrewRound {
    std::vector<BedScrew> screws;
    /** Where the second, finer pass goes; may be empty. */
    std::vector<BedScrew> fine_screws;
    /** The nozzle stands at a screw, and nothing else may move it. */
    bool active = false;
    bool fine = false;
    int current = 0;
    /** In a row, up to `current`. */
    int accepted = 0;
    /** The last round ended with every screw accepted. */
    bool finished = false;

    const std::vector<BedScrew>& visited() const { return fine ? fine_screws : screws; }
    bool is_accepted(std::size_t screw) const;
};

/** The screws in a section of the configuration. */
std::vector<BedScrew> parse_screws(JsonObjectConst section, bool fine = false);

void apply_screw_tilt(ScrewTilt& tilt, JsonObjectConst status);
void apply_screw_round(ScrewRound& round, JsonObjectConst status);

/** Klipper says only on the console that a round was finished and not aborted. */
void apply_screw_reply(ScrewRound& round, std::string_view line);

/** The places of the screws as they lie on the bed: rows from the back, each from the left. */
std::vector<std::vector<std::size_t>> screw_rows(const std::vector<BedScrew>& screws);

} // namespace alabaster_screen
