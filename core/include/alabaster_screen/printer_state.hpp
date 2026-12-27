#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace alabaster_screen {

enum class JobState { Standby, Printing, Paused, Complete, Cancelled, Error, Unknown };

/** Klipper's own state, from `webhooks.state`. */
enum class KlippyState { Unknown, Startup, Ready, Shutdown, Error };

struct Heater {
    bool present = false;
    double temperature = 0;
    double target = 0;
    /** Klipper's `max_temp`, once the configuration has been read. */
    std::optional<double> max_temperature;
};

/** A temperature that is only shown: a sensor, a temperature fan or a generic heater. */
struct Sensor {
    std::string object; // Klipper's name, such as "temperature_sensor raspberry_pi"
    std::string name;   // as shown, such as "Raspberry Pi"
    double temperature = 0;
};

/** The slicer facts the remaining-time estimate needs, from `server.files.metadata`. */
struct FileMetadata {
    std::optional<double> estimated_time;
    std::optional<std::int64_t> gcode_start_byte;
    std::optional<std::int64_t> gcode_end_byte;
    std::optional<double> filament_total;
    std::optional<int> layer_count;
    std::optional<double> filament_weight_total;
    std::string filament_type;
    /** The slicer's picture, relative to the file's own folder; empty when there is none. */
    std::string thumbnail;
};

/** The most recent finished job in Moonraker's history. */
struct LastJob {
    std::string filename;
    JobState outcome = JobState::Unknown;
    double print_duration = 0;
    double filament_used = 0;
    std::optional<double> end_time; // seconds since the epoch
    FileMetadata metadata;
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
    std::vector<Sensor> sensors;
    /** Part cooling, 0-1. Absent on a printer without a `[fan]`. */
    std::optional<double> fan_speed;

    KlippyState klippy = KlippyState::Unknown;
    std::string klippy_message;

    std::string metadata_for;
    std::optional<FileMetadata> metadata;
    std::optional<LastJob> last_job;
};

/** Merges one `printer.objects.subscribe` result or `notify_status_update` payload. */
void apply_status(PrinterState& state, JsonObjectConst status);

/** Reads the heater limits from a `configfile.settings` object. */
void apply_settings(PrinterState& state, JsonObjectConst settings);

FileMetadata parse_metadata(JsonObjectConst metadata);

/** One entry of `server.history.list`; empty while that job is still running. */
std::optional<LastJob> parse_last_job(JsonObjectConst job);

/** True for the Klipper objects that become a `Sensor`. */
bool is_sensor(std::string_view object);

/** The chamber's sensor, else the first one, else null. */
const Sensor* primary_sensor(const PrinterState& state);

/** Grams used, from the slicer's weight for the whole file and the share of it extruded. */
std::optional<double> filament_grams(const FileMetadata& metadata, double filament_used);

bool has_active_job(const PrinterState& state);

/** The job "Print again" repeats: the one just finished, else the newest in the history. */
std::optional<LastJob> finished_job(const PrinterState& state);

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
