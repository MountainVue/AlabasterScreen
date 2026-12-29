#pragma once

#include "alabaster_screen/bed_screws.hpp"
#include "alabaster_screen/input_shaper.hpp"
#include "alabaster_screen/limits.hpp"
#include "alabaster_screen/notices.hpp"

#include <ArduinoJson.h>

#include <array>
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
    double power = 0; // 0 to 1
};

/** A temperature that is only shown: a sensor, a temperature fan or a generic heater. */
struct Sensor {
    std::string object; // Klipper's name, such as "temperature_sensor raspberry_pi"
    std::string name;   // as shown, such as "Raspberry Pi"
    double temperature = 0;
    std::optional<double> power; // generic heaters only, 0 to 1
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
    std::optional<double> layer_height;
    std::optional<double> extruder_temperature;
    std::optional<double> bed_temperature;
    /** The slicer's picture, relative to the file's own folder; empty when there is none. */
    std::string thumbnail;
    /** The same for a row in a list. */
    std::string small_thumbnail;
    /** Seconds since the epoch. Tells files apart that have had the same name. */
    double modified = 0;
};

/** The most recent finished job in Moonraker's history. */
struct LastJob {
    /** Moonraker's name for it; empty until the history has it. */
    std::string id;
    std::string filename;
    JobState outcome = JobState::Unknown;
    double print_duration = 0;
    double filament_used = 0;
    std::optional<double> end_time; // seconds since the epoch
    FileMetadata metadata;
};

enum class Axis { X, Y, Z };

struct Motion {
    std::array<bool, 3> homed{};
    /** Where the toolhead is, in the coordinates its travel limits use. */
    std::array<double, 3> toolhead{};
    /** The same position as G-code sees it, with offsets applied. */
    std::array<double, 3> position{};
    std::array<std::optional<double>, 3> minimum{};
    std::array<std::optional<double>, 3> maximum{};
};

enum class OutputKind {
    PartFan,
    Fan,
    Dimmer, // a PWM pin
    Switch, // a digital pin
    Light,  // addressable or PWM LEDs, switched as one
    Automatic,
};

/** Something the user can switch or dim, or a fan Klipper runs on its own. */
struct Output {
    std::string object; // Klipper's name, such as "output_pin interior_lights"
    std::string name;   // as shown; empty for the part fan
    OutputKind kind = OutputKind::Automatic;
    /** 0-1. */
    double value = 0;
    /** What `SET_PIN` calls full. */
    double scale = 1;
    /** The colours a light has, such as "GRBW". */
    std::string channels;
    /** False until the configuration says what the pin is. */
    bool known = true;
};

/** A `[filament_switch_sensor]` or `[filament_motion_sensor]`. */
struct FilamentSensor {
    std::string object;
    std::string name; // as shown
    /** Absent until Klipper has said. */
    std::optional<bool> detected;
};

struct Macro {
    std::string name;  // as Klipper runs it
    std::string label; // as shown
    std::string description;
};

struct BedMesh {
    std::string profile; // empty when none is loaded
    std::vector<std::vector<double>> points; // as probed, rows from the front of the bed
    std::vector<std::vector<double>> surface; // what Klipper corrects by, interpolated between the points
    std::array<double, 2> minimum{}; // the corners of the probed area
    std::array<double, 2> maximum{};
    std::vector<std::string> profiles;
};

/** Which command keeps the live Z offset; Klipper has at most one of them. */
enum class ZOffsetHome { None, Probe, Endstop };

/** The paper test: Klipper's manual probe, which finds where the nozzle meets the bed. */
struct ZCalibration {
    /** `PROBE_CALIBRATE` or `Z_ENDSTOP_CALIBRATE`; empty when the printer has neither. */
    std::string command;
    /** Where homing puts the probe over the bed; absent: the middle of the travel. */
    std::optional<std::array<double, 2>> over_bed;
    bool active = false;
    /** The nozzle's height by the offset Klipper has now. */
    std::optional<double> height;
};

/** A spool of filament in Spoolman. */
struct Spool {
    int id = 0;
    std::string name;
    std::string vendor;
    std::string material;
    std::optional<std::uint32_t> color; // 0xRRGGBB
    std::optional<double> remaining_grams;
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

    Motion motion;
    double speed_factor = 1;
    double flow_factor = 1;
    double z_offset = 0;
    ZOffsetHome z_offset_home = ZOffsetHome::None;
    ZCalibration z_calibration;
    std::optional<ScrewTilt> screw_tilt;   // absent on a printer without a `[screws_tilt_adjust]`
    std::optional<ScrewRound> screw_round; // absent on a printer without a `[bed_screws]`
    InputShaper shaper;
    MotionLimits limits;
    /** What Klipper says about its configuration. */
    std::vector<Notice> warnings;
    /** Klipper has results that only `SAVE_CONFIG` writes to its configuration. */
    bool config_pending = false;
    /** `min_extrude_temp`. Zero turns Klipper's own protection off. */
    double min_extrude_temperature = 170;

    std::vector<Output> outputs;
    std::vector<FilamentSensor> filament_sensors;
    std::vector<Macro> macros;
    /** The macros behind Load and Unload on Filament; empty on a printer without one. */
    std::string load_macro;
    std::string unload_macro;
    std::optional<BedMesh> mesh; // absent on a printer without a `[bed_mesh]`

    /** Spoolman is set up and answering. */
    bool spoolman = false;
    std::optional<Spool> spool;

    KlippyState klippy = KlippyState::Unknown;
    std::string klippy_message;

    std::string metadata_for;
    std::optional<FileMetadata> metadata;
    std::optional<LastJob> last_job;
};

/** Rebuilds what depends on the printer's configuration from `printer.objects.list`. */
void apply_objects(PrinterState& state, const std::vector<std::string>& objects);

/** Merges one `printer.objects.subscribe` result or `notify_status_update` payload. */
void apply_status(PrinterState& state, JsonObjectConst status);

/** Reads limits, pin types and macro descriptions from a `configfile.settings` object. */
void apply_settings(PrinterState& state, JsonObjectConst settings);

FileMetadata parse_metadata(JsonObjectConst metadata);

/** One entry of `server.history.list`; empty while that job is still running. */
std::optional<LastJob> parse_last_job(JsonObjectConst job);

std::optional<Spool> parse_spool(JsonObjectConst spool);

/** True for the Klipper objects that become a `Sensor`. */
bool is_sensor(std::string_view object);

/** The chamber's sensor, else the first one, else null. */
const Sensor* primary_sensor(const PrinterState& state);

/** Everything with a temperature, by Klipper's name, in the order lists show it. */
std::vector<std::string> temperature_objects(const PrinterState& state);

/** What the graph draws: `show`, or the heaters and the primary sensor. */
bool is_drawn(const PrinterState& state, const std::optional<std::vector<std::string>>& show, const std::string& object);

/** Grams used, from the slicer's weight for the whole file and the share of it extruded. */
std::optional<double> filament_grams(const FileMetadata& metadata, double filament_used);

bool has_active_job(const PrinterState& state);

/** The job "Print again" repeats on Home: the one just finished, else the newest in the history. */
std::optional<LastJob> finished_job(const PrinterState& state);

bool all_homed(const PrinterState& state);

/**
 * A paper test, a round of the bed screws or a measurement of vibrations has
 * the toolhead, and nothing else may move it. The first two count whichever
 * client started them; Klipper does not tell about the third.
 */
bool is_calibrating(const PrinterState& state);

/** No print, not even a paused one, and no calibration. */
bool is_free(const PrinterState& state);

/** Every calibration moves all three axes, so they must be homed first. */
bool can_calibrate(const PrinterState& state);

/** A paused print may be jogged, to reach the nozzle; a running one may not. */
bool can_jog(const PrinterState& state, Axis axis);

/**
 * How far one press moves an axis: `step`, cut short at the end of its travel.
 * Z also stops at 0, although Klipper would often let the nozzle go a little
 * below the bed.
 */
double jog_distance(const PrinterState& state, Axis axis, double step, bool forward);

/**
 * How far one press of the paper test moves the nozzle, negative towards the
 * bed. The bed can be anywhere near 0 until the test is done, so the last
 * millimetre goes in steps of at most 0.1.
 */
double paper_distance(const PrinterState& state, double step, bool closer);

/**
 * The hotend temperature extruding needs: Klipper's limit, or its default when
 * the printer has turned the limit off.
 */
double extrude_floor(const PrinterState& state);
bool hot_enough(const PrinterState& state);
bool can_extrude(const PrinterState& state);

/** New targets for the heaters, 0 for off. A missing one leaves that heater alone. */
struct Targets {
    std::optional<int> extruder;
    std::optional<int> bed;
};

/** A heater is not turned off under a running print. */
bool can_set_targets(const PrinterState& state, const Targets& targets);

/**
 * The change could ruin the print under way, even a paused one: it is more than
 * 30 degrees, or lowers the hotend to where it cannot extrude.
 */
bool should_confirm_targets(const PrinterState& state, const Targets& targets);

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

/** "temperature_sensor raspberry_pi" and "gcode_macro RASPBERRY_PI" both read "Raspberry Pi". */
std::string display_label(std::string_view object);

} // namespace alabaster_screen
