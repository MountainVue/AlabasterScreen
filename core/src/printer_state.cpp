#include "alabaster_screen/printer_state.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace alabaster_screen {

namespace {

constexpr double kMinimumExtrapolationSeconds = 60;

JobState parse_job(const char* value) {
    if (value == nullptr) return JobState::Unknown;
    if (std::strcmp(value, "standby") == 0) return JobState::Standby;
    if (std::strcmp(value, "printing") == 0) return JobState::Printing;
    if (std::strcmp(value, "paused") == 0) return JobState::Paused;
    if (std::strcmp(value, "complete") == 0) return JobState::Complete;
    if (std::strcmp(value, "cancelled") == 0) return JobState::Cancelled;
    if (std::strcmp(value, "error") == 0) return JobState::Error;
    return JobState::Unknown;
}

KlippyState parse_klippy(const char* value) {
    if (value == nullptr) return KlippyState::Unknown;
    if (std::strcmp(value, "startup") == 0) return KlippyState::Startup;
    if (std::strcmp(value, "ready") == 0) return KlippyState::Ready;
    if (std::strcmp(value, "shutdown") == 0) return KlippyState::Shutdown;
    if (std::strcmp(value, "error") == 0) return KlippyState::Error;
    return KlippyState::Unknown;
}

template <typename T>
void assign_if_number(T& target, JsonVariantConst value) {
    if (value.is<double>()) {
        target = value.as<T>();
    }
}

// Klipper answers a subscribed field the object does not have with null, so a
// heater is present only once it has reported a number.
void apply_heater(Heater& heater, JsonObjectConst object) {
    if (object.isNull()) return;
    if (object["temperature"].is<double>()) {
        heater.present = true;
        heater.temperature = object["temperature"];
    }
    assign_if_number(heater.target, object["target"]);
    assign_if_number(heater.power, object["power"]);
}

void apply_optional_int(std::optional<int>& target, JsonObjectConst object, const char* key) {
    if (object[key].isUnbound()) return;
    JsonVariantConst value = object[key];
    target = value.is<int>() ? std::optional<int>(value.as<int>()) : std::nullopt;
}

constexpr std::string_view kSensorPrefixes[] = {"temperature_sensor ", "temperature_fan ", "heater_generic "};

std::string lower(std::string_view text) {
    std::string result(text);
    for (char& c : result) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return result;
}

void apply_sensor(std::vector<Sensor>& sensors, std::string_view object, JsonVariantConst values) {
    auto sensor = std::find_if(sensors.begin(), sensors.end(), [&](const Sensor& s) { return s.object == object; });
    if (sensor == sensors.end()) {
        if (!values["temperature"].is<double>()) return;
        sensor = sensors.insert(sensors.end(), Sensor{std::string(object), display_label(object), 0, std::nullopt});
    }
    assign_if_number(sensor->temperature, values["temperature"]);
    if (values["power"].is<double>()) sensor->power = values["power"].as<double>();
}

bool starts_with(std::string_view text, std::string_view prefix) { return text.substr(0, prefix.size()) == prefix; }

std::optional<OutputKind> output_kind(std::string_view object) {
    if (object == "fan") return OutputKind::PartFan;
    if (starts_with(object, "fan_generic ")) return OutputKind::Fan;
    if (starts_with(object, "output_pin ")) return OutputKind::Switch;
    for (std::string_view prefix : {"neopixel ", "dotstar ", "led ", "pca9533 ", "pca9632 "}) {
        if (starts_with(object, prefix)) return OutputKind::Light;
    }
    if (starts_with(object, "heater_fan ") || starts_with(object, "controller_fan ")) return OutputKind::Automatic;
    return std::nullopt;
}

bool is_filament_sensor(std::string_view object) {
    return starts_with(object, "filament_switch_sensor ") || starts_with(object, "filament_motion_sensor ");
}

/** Alabaster's rule: helpers, the print controls and overridden G-codes are not the user's to run. */
bool is_user_macro(std::string_view name) {
    if (name.empty() || name[0] == '_') return false;
    for (std::string_view own : {"PAUSE", "RESUME", "CANCEL_PRINT", "SET_PAUSE_NEXT_LAYER", "SET_PAUSE_AT_LAYER",
                                 "SET_PRINT_STATS_INFO"}) {
        if (name == own) return false;
    }
    const bool overrides_gcode = (name[0] == 'G' || name[0] == 'M') && name.size() > 1 &&
                                 name.find_first_not_of("0123456789.", 1) == std::string_view::npos;
    return !overrides_gcode;
}

void apply_axes(std::array<double, 3>& target, JsonVariantConst values) {
    for (std::size_t i = 0; i < 3; ++i) assign_if_number(target[i], values[i]);
}

void apply_axes(std::array<std::optional<double>, 3>& target, JsonVariantConst values) {
    for (std::size_t i = 0; i < 3; ++i) {
        if (values[i].is<double>()) target[i] = values[i].as<double>();
    }
}

void apply_output(Output& output, JsonObjectConst status) {
    if (status.isNull()) return;
    switch (output.kind) {
    case OutputKind::Switch:
    case OutputKind::Dimmer:
        if (status["value"].is<double>()) output.value = status["value"].as<double>() / output.scale;
        break;
    case OutputKind::Light:
        if (JsonArrayConst leds = status["color_data"]; !leds.isNull()) {
            output.value = 0;
            for (JsonArrayConst led : leds) {
                for (JsonVariantConst channel : led) output.value = std::max(output.value, channel | 0.0);
            }
        }
        break;
    default: assign_if_number(output.value, status["speed"]);
    }
}

void apply_matrix(std::vector<std::vector<double>>& matrix, JsonArrayConst rows) {
    if (rows.isNull()) return;
    matrix.clear();
    for (JsonArrayConst row : rows) {
        std::vector<double> values;
        for (JsonVariantConst value : row) values.push_back(value | 0.0);
        if (!values.empty()) matrix.push_back(std::move(values));
    }
}

void apply_mesh(BedMesh& mesh, JsonObjectConst status) {
    if (status.isNull()) return;
    if (status["profile_name"].is<const char*>()) mesh.profile = status["profile_name"].as<const char*>();
    apply_matrix(mesh.points, status["probed_matrix"]);
    apply_matrix(mesh.surface, status["mesh_matrix"]);
    for (std::size_t axis = 0; axis < 2; ++axis) {
        assign_if_number(mesh.minimum[axis], status["mesh_min"][axis]);
        assign_if_number(mesh.maximum[axis], status["mesh_max"][axis]);
    }
    if (JsonObjectConst profiles = status["profiles"]; !profiles.isNull()) {
        mesh.profiles.clear();
        for (JsonPairConst entry : profiles) mesh.profiles.emplace_back(entry.key().c_str());
    }
}

std::size_t index(Axis axis) { return static_cast<std::size_t>(axis); }

double clamp01(double value) { return std::clamp(value, 0.0, 1.0); }

} // namespace

std::string display_label(std::string_view object) {
    std::string name = lower(object.substr(object.find(' ') + 1));
    bool start = true;
    for (char& c : name) {
        if (c == '_') c = ' ';
        if (start) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        start = c == ' ';
    }
    return name;
}

void apply_objects(PrinterState& state, const std::vector<std::string>& objects) {
    state.sensors.clear();
    state.fan_speed.reset();
    state.outputs.clear();
    state.filament_sensors.clear();
    state.macros.clear();
    state.load_macro.clear();
    state.unload_macro.clear();
    state.mesh.reset();
    state.screw_tilt.reset();
    state.screw_round.reset();
    for (const std::string& object : objects) {
        constexpr std::string_view kMacro = "gcode_macro ";
        if (object == "bed_mesh") state.mesh.emplace();
        if (object == "screws_tilt_adjust") state.screw_tilt.emplace();
        if (object == "bed_screws") state.screw_round.emplace();
        if (is_filament_sensor(object) && object.find(" _") == std::string::npos) {
            state.filament_sensors.push_back({object, display_label(object), std::nullopt});
        }
        if (starts_with(object, kMacro)) {
            std::string name = object.substr(kMacro.size());
            for (char& c : name) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (name == "LOAD_FILAMENT" || (name == "FILAMENT_LOAD" && state.load_macro.empty())) state.load_macro = name;
            if (name == "UNLOAD_FILAMENT" || (name == "FILAMENT_UNLOAD" && state.unload_macro.empty())) {
                state.unload_macro = name;
            }
            if (is_user_macro(name)) state.macros.push_back({name, display_label(object), {}});
        } else if (const auto kind = output_kind(object); kind && object.find(" _") == std::string::npos) {
            Output output;
            output.object = object;
            if (*kind != OutputKind::PartFan) output.name = display_label(object);
            output.kind = *kind;
            output.known = *kind != OutputKind::Switch;
            state.outputs.push_back(std::move(output));
        }
    }
    std::sort(state.macros.begin(), state.macros.end(), [](const Macro& a, const Macro& b) { return a.name < b.name; });
    const auto rank = [](const Output& o) {
        return o.kind == OutputKind::PartFan ? 0 : o.kind == OutputKind::Automatic ? 2 : 1;
    };
    std::stable_sort(state.outputs.begin(), state.outputs.end(),
                     [&](const Output& a, const Output& b) { return rank(a) < rank(b); });
}

void apply_status(PrinterState& state, JsonObjectConst status) {
    if (JsonObjectConst stats = status["print_stats"]; !stats.isNull()) {
        if (stats["state"].is<const char*>()) state.job = parse_job(stats["state"]);
        if (stats["filename"].is<const char*>()) state.filename = stats["filename"].as<const char*>();
        assign_if_number(state.print_duration, stats["print_duration"]);
        assign_if_number(state.filament_used, stats["filament_used"]);
        if (JsonObjectConst info = stats["info"]; !info.isNull()) {
            apply_optional_int(state.current_layer, info, "current_layer");
            apply_optional_int(state.total_layer, info, "total_layer");
        }
    }
    if (JsonObjectConst sd = status["virtual_sdcard"]; !sd.isNull()) {
        assign_if_number(state.sd_progress, sd["progress"]);
        assign_if_number(state.file_position, sd["file_position"]);
    }
    if (JsonObjectConst display = status["display_status"]; !display.isNull()) {
        assign_if_number(state.display_progress, display["progress"]);
        if (!display["message"].isUnbound()) {
            const char* message = display["message"];
            state.display_message = message != nullptr ? message : "";
        }
    }
    apply_heater(state.extruder, status["extruder"]);
    apply_heater(state.bed, status["heater_bed"]);
    if (status["fan"]["speed"].is<double>()) state.fan_speed = status["fan"]["speed"].as<double>();
    for (Output& output : state.outputs) apply_output(output, status[output.object]);
    for (FilamentSensor& sensor : state.filament_sensors) {
        JsonVariantConst detected = status[sensor.object]["filament_detected"];
        if (detected.is<bool>()) sensor.detected = detected.as<bool>();
    }
    if (state.mesh) apply_mesh(*state.mesh, status["bed_mesh"]);
    if (JsonObjectConst toolhead = status["toolhead"]; !toolhead.isNull()) {
        if (toolhead["homed_axes"].is<const char*>()) {
            const std::string_view homed = toolhead["homed_axes"].as<const char*>();
            for (std::size_t i = 0; i < 3; ++i) state.motion.homed[i] = homed.find("xyz"[i]) != std::string_view::npos;
        }
        apply_axes(state.motion.minimum, toolhead["axis_minimum"]);
        apply_axes(state.motion.maximum, toolhead["axis_maximum"]);
        apply_limits(state.limits.now, toolhead);
    }
    if (JsonObjectConst move = status["gcode_move"]; !move.isNull()) {
        assign_if_number(state.speed_factor, move["speed_factor"]);
        assign_if_number(state.flow_factor, move["extrude_factor"]);
        assign_if_number(state.z_offset, move["homing_origin"][2]);
        apply_axes(state.motion.toolhead, move["position"]);
        apply_axes(state.motion.position, move["gcode_position"]);
    }
    if (JsonObjectConst probe = status["manual_probe"]; !probe.isNull()) {
        if (probe["is_active"].is<bool>()) state.z_calibration.active = probe["is_active"];
        if (!probe["z_position"].isUnbound()) {
            JsonVariantConst height = probe["z_position"];
            state.z_calibration.height = height.is<double>() ? std::optional(height.as<double>()) : std::nullopt;
        }
    }
    if (state.screw_tilt) apply_screw_tilt(*state.screw_tilt, status["screws_tilt_adjust"]);
    if (state.screw_round) apply_screw_round(*state.screw_round, status["bed_screws"]);
    if (JsonVariantConst pending = status["configfile"]["save_config_pending"]; pending.is<bool>()) {
        state.config_pending = pending;
    }
    if (JsonArrayConst warnings = status["configfile"]["warnings"]; !warnings.isNull()) {
        state.warnings = parse_klipper_warnings(warnings);
    }
    for (JsonPairConst entry : status) {
        const std::string_view object = entry.key().c_str();
        if (is_sensor(object)) apply_sensor(state.sensors, object, entry.value());
    }
    if (JsonObjectConst webhooks = status["webhooks"]; !webhooks.isNull()) {
        if (webhooks["state"].is<const char*>()) state.klippy = parse_klippy(webhooks["state"]);
        if (webhooks["state_message"].is<const char*>()) {
            state.klippy_message = webhooks["state_message"].as<const char*>();
        }
    }
}

FileMetadata parse_metadata(JsonObjectConst metadata) {
    FileMetadata result;
    if (metadata["estimated_time"].is<double>()) result.estimated_time = metadata["estimated_time"];
    if (metadata["gcode_start_byte"].is<std::int64_t>()) result.gcode_start_byte = metadata["gcode_start_byte"];
    if (metadata["gcode_end_byte"].is<std::int64_t>()) result.gcode_end_byte = metadata["gcode_end_byte"];
    if (metadata["filament_total"].is<double>()) result.filament_total = metadata["filament_total"];
    if (metadata["layer_count"].is<int>()) result.layer_count = metadata["layer_count"];
    if (metadata["filament_weight_total"].is<double>()) {
        result.filament_weight_total = metadata["filament_weight_total"];
    }
    if (metadata["filament_type"].is<const char*>()) result.filament_type = metadata["filament_type"].as<const char*>();

    if (metadata["layer_height"].is<double>()) result.layer_height = metadata["layer_height"];
    if (metadata["first_layer_extr_temp"].is<double>()) result.extruder_temperature = metadata["first_layer_extr_temp"];
    if (metadata["first_layer_bed_temp"].is<double>()) result.bed_temperature = metadata["first_layer_bed_temp"];

    // The smallest picture that still fills the space, else the largest there is.
    const auto thumbnail_for = [&](int space) {
        std::string result_path;
        int chosen = 0;
        for (JsonObjectConst thumbnail : metadata["thumbnails"].as<JsonArrayConst>()) {
            const int width = thumbnail["width"] | 0;
            const char* path = thumbnail["relative_path"] | "";
            const bool better = chosen < space ? width > chosen : width >= space && width < chosen;
            if (*path != '\0' && better) {
                chosen = width;
                result_path = path;
            }
        }
        return result_path;
    };
    result.thumbnail = thumbnail_for(300);
    result.small_thumbnail = thumbnail_for(64);
    assign_if_number(result.modified, metadata["modified"]);
    return result;
}

void apply_settings(PrinterState& state, JsonObjectConst settings) {
    auto limit = [&](Heater& heater, const char* section) {
        JsonVariantConst value = settings[section]["max_temp"];
        heater.max_temperature = value.is<double>() ? std::optional<double>(value.as<double>()) : std::nullopt;
    };
    limit(state.extruder, "extruder");
    limit(state.bed, "heater_bed");
    assign_if_number(state.min_extrude_temperature, settings["extruder"]["min_extrude_temp"]);

    const bool endstop =
        settings["stepper_z"]["position_endstop"].is<double>() || settings["printer"]["kinematics"] == "delta";
    state.z_offset_home = endstop ? ZOffsetHome::Endstop : ZOffsetHome::None;
    for (const char* probe : {"probe", "bltouch", "smart_effector", "dockable_probe", "beacon", "cartographer", "scanner",
                              "probe_eddy_current", "load_cell_probe"}) {
        // A probe next to an endstop measures the mesh; the endstop still decides where Z is 0.
        if (!endstop && !settings[probe].isNull()) state.z_offset_home = ZOffsetHome::Probe;
    }

    ZCalibration& calibration = state.z_calibration;
    calibration.command = endstop ? "Z_ENDSTOP_CALIBRATE" : "";
    calibration.over_bed.reset();
    for (const char* probe : {"probe", "bltouch", "smart_effector", "dockable_probe"}) {
        if (endstop || settings[probe].isNull()) continue;
        calibration.command = "PROBE_CALIBRATE";
        JsonVariantConst home = settings["safe_z_home"]["home_xy_position"];
        if (home[0].is<double>() && home[1].is<double>()) {
            calibration.over_bed = {home[0].as<double>(), home[1].as<double>()};
        }
    }

    if (state.screw_tilt) state.screw_tilt->screws = parse_screws(settings["screws_tilt_adjust"]);
    if (state.screw_round) {
        state.screw_round->screws = parse_screws(settings["bed_screws"]);
        state.screw_round->fine_screws = parse_screws(settings["bed_screws"], true);
    }
    apply_shaper_settings(state.shaper, settings);
    apply_limits(state.limits.configured, settings["printer"]);

    // Klipper lists the settings under lower-case names.
    for (Output& output : state.outputs) {
        JsonObjectConst section = settings[lower(output.object)];
        if (section.isNull()) continue;
        if (output.kind == OutputKind::Light) {
            JsonVariantConst order = section["color_order"];
            output.channels = order.is<JsonArrayConst>() ? order[0] | "RGB" : order | "RGBW";
        }
        if (output.known) continue;
        output.known = true;
        const double scale = section["scale"] | 1.0;
        if (section["pwm"] | false) {
            output.kind = OutputKind::Dimmer;
            output.scale = scale > 0 ? scale : 1;
            output.value /= output.scale;
        }
    }
    for (Macro& macro : state.macros) {
        const std::string_view description = settings["gcode_macro " + lower(macro.name)]["description"] | "";
        if (description != "G-Code macro") macro.description = description;
    }
}

std::optional<Spool> parse_spool(JsonObjectConst spool) {
    if (!spool["id"].is<int>()) return std::nullopt;
    Spool result;
    result.id = spool["id"];
    JsonObjectConst filament = spool["filament"];
    result.name = filament["name"] | "";
    result.vendor = filament["vendor"]["name"] | "";
    result.material = filament["material"] | "";
    const std::string hex = filament["color_hex"] | "";
    if (hex.size() >= 6 && hex.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos) {
        result.color = static_cast<std::uint32_t>(std::stoul(hex.substr(0, 6), nullptr, 16));
    }
    if (spool["remaining_weight"].is<double>()) result.remaining_grams = spool["remaining_weight"].as<double>();
    return result;
}

std::optional<LastJob> parse_last_job(JsonObjectConst job) {
    const std::string_view status = job["status"] | "";
    if (status.empty() || status == "in_progress") return std::nullopt;
    LastJob result;
    result.id = job["job_id"] | "";
    result.filename = job["filename"] | "";
    result.outcome = status == "completed"   ? JobState::Complete
                     : status == "cancelled" ? JobState::Cancelled
                                             : JobState::Error;
    assign_if_number(result.print_duration, job["print_duration"]);
    assign_if_number(result.filament_used, job["filament_used"]);
    if (job["end_time"].is<double>()) result.end_time = job["end_time"].as<double>();
    result.metadata = parse_metadata(job["metadata"]);
    return result;
}

bool is_sensor(std::string_view object) {
    return std::any_of(std::begin(kSensorPrefixes), std::end(kSensorPrefixes),
                       [&](std::string_view prefix) { return object.substr(0, prefix.size()) == prefix; });
}

const Sensor* primary_sensor(const PrinterState& state) {
    for (const Sensor& sensor : state.sensors) {
        if (sensor.object.find("chamber") != std::string::npos) return &sensor;
    }
    return state.sensors.empty() ? nullptr : &state.sensors.front();
}

std::vector<std::string> temperature_objects(const PrinterState& state) {
    std::vector<std::string> objects;
    if (state.extruder.present) objects.emplace_back("extruder");
    if (state.bed.present) objects.emplace_back("heater_bed");
    const Sensor* primary = primary_sensor(state);
    if (primary != nullptr) objects.push_back(primary->object);
    for (const Sensor& sensor : state.sensors) {
        if (&sensor != primary) objects.push_back(sensor.object);
    }
    return objects;
}

bool is_drawn(const PrinterState& state, const std::optional<std::vector<std::string>>& show, const std::string& object) {
    if (show) return std::find(show->begin(), show->end(), object) != show->end();
    const Sensor* primary = primary_sensor(state);
    return object == "extruder" || object == "heater_bed" || (primary != nullptr && object == primary->object);
}

std::optional<double> filament_grams(const FileMetadata& metadata, double filament_used) {
    if (!metadata.filament_weight_total || !metadata.filament_total || *metadata.filament_total <= 0) {
        return std::nullopt;
    }
    return *metadata.filament_weight_total * filament_used / *metadata.filament_total;
}

bool has_active_job(const PrinterState& state) {
    return state.job == JobState::Printing || state.job == JobState::Paused;
}

bool all_homed(const PrinterState& state) {
    return std::all_of(state.motion.homed.begin(), state.motion.homed.end(), [](bool homed) { return homed; });
}

std::optional<LastJob> finished_job(const PrinterState& state) {
    const std::optional<LastJob>& last = state.last_job;
    if (state.job == JobState::Standby || state.filename.empty()) return last;
    if (last && last->filename == state.filename && last->outcome == state.job) return last;
    LastJob job;
    job.filename = state.filename;
    job.outcome = state.job;
    job.print_duration = state.print_duration;
    job.filament_used = state.filament_used;
    if (state.metadata) job.metadata = *state.metadata;
    return job;
}

bool is_calibrating(const PrinterState& state) {
    return state.z_calibration.active || (state.screw_round && state.screw_round->active) || state.shaper.measuring();
}

bool is_free(const PrinterState& state) {
    return state.job != JobState::Unknown && !has_active_job(state) && !is_calibrating(state);
}

bool can_calibrate(const PrinterState& state) { return is_free(state) && all_homed(state); }

bool can_jog(const PrinterState& state, Axis axis) {
    return state.job != JobState::Printing && state.job != JobState::Unknown && !is_calibrating(state) &&
           state.motion.homed[index(axis)];
}

double jog_distance(const PrinterState& state, Axis axis, double step, bool forward) {
    const std::size_t i = index(axis);
    const double at = state.motion.toolhead[i];
    double room = step;
    if (forward) {
        if (state.motion.maximum[i]) room = std::min(room, *state.motion.maximum[i] - at);
    } else {
        if (state.motion.minimum[i]) room = std::min(room, at - *state.motion.minimum[i]);
        if (axis == Axis::Z) room = std::min(room, state.motion.position[i]);
    }
    const double distance = std::floor(std::max(0.0, room) * 1000 + 1e-6) / 1000;
    return forward ? distance : -distance;
}

double paper_distance(const PrinterState& state, double step, bool closer) {
    constexpr double kNearBed = 1;
    constexpr double kFineStep = 0.1;
    if (!closer) return step;
    if (step <= kFineStep) return -step;
    const double room = state.z_calibration.height.value_or(0) - kNearBed;
    return -std::clamp(std::floor(room * 100 + 1e-3) / 100, kFineStep, step);
}

double extrude_floor(const PrinterState& state) {
    constexpr double kKlipperDefault = 170;
    return state.min_extrude_temperature > 0 ? state.min_extrude_temperature : kKlipperDefault;
}

bool hot_enough(const PrinterState& state) {
    return state.extruder.present && state.extruder.temperature >= extrude_floor(state);
}

bool can_extrude(const PrinterState& state) {
    return state.job != JobState::Printing && state.job != JobState::Unknown && !is_calibrating(state) &&
           hot_enough(state);
}

bool can_set_targets(const PrinterState& state, const Targets& targets) {
    return state.job != JobState::Printing || (targets.extruder != 0 && targets.bed != 0);
}

bool should_confirm_targets(const PrinterState& state, const Targets& targets) {
    constexpr double kLargeChange = 30;
    if (!has_active_job(state)) return false;
    const auto large = [](const Heater& heater, const std::optional<int>& target) {
        return target && std::abs(*target - heater.target) > kLargeChange;
    };
    const bool too_cold = targets.extruder && *targets.extruder < state.extruder.target &&
                          *targets.extruder < extrude_floor(state);
    return too_cold || large(state.extruder, targets.extruder) || large(state.bed, targets.bed);
}

double progress(const PrinterState& state) {
    if (state.metadata && state.metadata->gcode_start_byte && state.metadata->gcode_end_byte) {
        const auto start = *state.metadata->gcode_start_byte;
        const auto end = *state.metadata->gcode_end_byte;
        if (end > start) {
            if (state.file_position <= start) return 0;
            if (state.file_position >= end) return 1;
            return clamp01(static_cast<double>(state.file_position - start) / static_cast<double>(end - start));
        }
    }
    const double reported = state.sd_progress > 0 ? state.sd_progress : state.display_progress;
    return clamp01(reported);
}

std::optional<double> remaining_seconds(const PrinterState& state) {
    if (!has_active_job(state)) return std::nullopt;
    const double elapsed = state.print_duration;

    if (state.metadata && state.metadata->estimated_time && *state.metadata->estimated_time > 0) {
        return std::max(0.0, *state.metadata->estimated_time - elapsed);
    }
    const double fraction = progress(state);
    if (fraction > 0) {
        return std::max(0.0, elapsed / fraction - elapsed);
    }
    if (state.metadata && state.metadata->filament_total && *state.metadata->filament_total > 0 &&
        elapsed >= kMinimumExtrapolationSeconds) {
        const double filament_fraction = clamp01(state.filament_used / *state.metadata->filament_total);
        if (filament_fraction > 0) {
            return std::max(0.0, elapsed / filament_fraction - elapsed);
        }
    }
    return std::nullopt;
}

Layer layer(const PrinterState& state) {
    Layer result{state.current_layer, state.total_layer};
    if (!result.total && state.metadata && state.metadata->layer_count) {
        result.total = state.metadata->layer_count;
    }
    return result;
}

} // namespace alabaster_screen
