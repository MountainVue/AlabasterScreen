#include "alabaster_screen/printer_state.hpp"

#include <algorithm>
#include <cctype>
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
}

void apply_optional_int(std::optional<int>& target, JsonObjectConst object, const char* key) {
    if (object[key].isUnbound()) return;
    JsonVariantConst value = object[key];
    target = value.is<int>() ? std::optional<int>(value.as<int>()) : std::nullopt;
}

constexpr std::string_view kSensorPrefixes[] = {"temperature_sensor ", "temperature_fan ", "heater_generic "};

std::string sensor_name(std::string_view object) {
    std::string name(object.substr(object.find(' ') + 1));
    bool start = true;
    for (char& c : name) {
        if (c == '_') c = ' ';
        if (start) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        start = c == ' ';
    }
    return name;
}

void apply_sensor(std::vector<Sensor>& sensors, std::string_view object, JsonVariantConst temperature) {
    if (!temperature.is<double>()) return;
    auto sensor = std::find_if(sensors.begin(), sensors.end(), [&](const Sensor& s) { return s.object == object; });
    if (sensor == sensors.end()) {
        sensor = sensors.insert(sensors.end(), Sensor{std::string(object), sensor_name(object), 0});
    }
    sensor->temperature = temperature;
}

double clamp01(double value) { return std::clamp(value, 0.0, 1.0); }

} // namespace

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
    for (JsonPairConst entry : status) {
        const std::string_view object = entry.key().c_str();
        if (is_sensor(object)) apply_sensor(state.sensors, object, entry.value()["temperature"]);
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

    // The smallest picture that still fills a card, else the largest there is.
    constexpr int kCardWidth = 300;
    int chosen = 0;
    for (JsonObjectConst thumbnail : metadata["thumbnails"].as<JsonArrayConst>()) {
        const int width = thumbnail["width"] | 0;
        const char* path = thumbnail["relative_path"] | "";
        const bool better = chosen < kCardWidth ? width > chosen : width >= kCardWidth && width < chosen;
        if (*path != '\0' && better) {
            chosen = width;
            result.thumbnail = path;
        }
    }
    return result;
}

void apply_settings(PrinterState& state, JsonObjectConst settings) {
    auto limit = [&](Heater& heater, const char* section) {
        JsonVariantConst value = settings[section]["max_temp"];
        heater.max_temperature = value.is<double>() ? std::optional<double>(value.as<double>()) : std::nullopt;
    };
    limit(state.extruder, "extruder");
    limit(state.bed, "heater_bed");
}

std::optional<LastJob> parse_last_job(JsonObjectConst job) {
    const std::string_view status = job["status"] | "";
    if (status.empty() || status == "in_progress") return std::nullopt;
    LastJob result;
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

std::optional<double> filament_grams(const FileMetadata& metadata, double filament_used) {
    if (!metadata.filament_weight_total || !metadata.filament_total || *metadata.filament_total <= 0) {
        return std::nullopt;
    }
    return *metadata.filament_weight_total * filament_used / *metadata.filament_total;
}

bool has_active_job(const PrinterState& state) {
    return state.job == JobState::Printing || state.job == JobState::Paused;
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
