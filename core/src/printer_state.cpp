#include "alabaster_screen/printer_state.hpp"

#include <algorithm>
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
    return result;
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
