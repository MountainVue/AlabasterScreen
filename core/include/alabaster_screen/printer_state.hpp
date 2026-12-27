#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <optional>
#include <string>

namespace alabaster_screen {

enum class JobState { Standby, Printing, Paused, Complete, Cancelled, Error, Unknown };

/** Klipper's own state, from `webhooks.state`. */
enum class KlippyState { Unknown, Startup, Ready, Shutdown, Error };

struct Heater {
    bool present = false;
    double temperature = 0;
    double target = 0;
};

/** The slicer facts the remaining-time estimate needs, from `server.files.metadata`. */
struct FileMetadata {
    std::optional<double> estimated_time;
    std::optional<std::int64_t> gcode_start_byte;
    std::optional<std::int64_t> gcode_end_byte;
    std::optional<double> filament_total;
    std::optional<int> layer_count;
};

/**
 * Everything the screens draw from, as Klipper last reported it. Values are
 * kept across a reconnect; `Availability` says whether they are current.
 */
struct PrinterState {
    JobState job = JobState::Unknown;
    std::string filename;
    double print_duration = 0;
    double filament_used = 0;
    std::optional<int> current_layer;
    std::optional<int> total_layer;

    double sd_progress = 0;
    std::int64_t file_position = 0;
    double display_progress = 0;
    std::string display_message;

    Heater extruder;
    Heater bed;

    KlippyState klippy = KlippyState::Unknown;
    std::string klippy_message;

    std::string metadata_for;
    std::optional<FileMetadata> metadata;
};

/** Merges one `printer.objects.subscribe` result or `notify_status_update` payload. */
void apply_status(PrinterState& state, JsonObjectConst status);

FileMetadata parse_metadata(JsonObjectConst metadata);

bool has_active_job(const PrinterState& state);

/** Fraction of the G-code done, bracketed by the slicer's byte range when known. */
double progress(const PrinterState& state);

/**
 * Seconds left: the slicer's estimate, else extrapolation from file position,
 * else from filament consumed. The same order and the same 60-second floor as
 * Alabaster's Print card, so both show the same figure.
 */
std::optional<double> remaining_seconds(const PrinterState& state);

struct Layer {
    std::optional<int> current;
    std::optional<int> total;
};

Layer layer(const PrinterState& state);

} // namespace alabaster_screen
