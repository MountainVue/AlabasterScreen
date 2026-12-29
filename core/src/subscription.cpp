#include "alabaster_screen/subscription.hpp"

#include <initializer_list>

namespace alabaster_screen {

namespace {

void fields(JsonObject objects, const char* object, std::initializer_list<const char*> names) {
    JsonArray list = objects[std::string(object)].to<JsonArray>();
    for (const char* name : names) {
        list.add(name);
    }
}

} // namespace

void write_subscription(JsonObject objects, const PrinterState& state, const std::vector<std::string>& sensors) {
    fields(objects, "print_stats", {"state", "filename", "print_duration", "filament_used", "info"});
    fields(objects, "virtual_sdcard", {"progress", "file_position", "is_active"});
    fields(objects, "display_status", {"progress", "message"});
    fields(objects, "extruder", {"temperature", "target", "power"});
    fields(objects, "heater_bed", {"temperature", "target", "power"});
    fields(objects, "fan", {"speed"});
    fields(objects, "webhooks", {"state", "state_message"});
    fields(objects, "toolhead", {"homed_axes", "axis_minimum", "axis_maximum", "max_velocity", "max_accel",
                                 "square_corner_velocity", "minimum_cruise_ratio"});
    fields(objects, "gcode_move", {"speed_factor", "extrude_factor", "homing_origin", "position", "gcode_position"});
    fields(objects, "manual_probe", {"is_active", "z_position"});
    fields(objects, "configfile", {"save_config_pending", "warnings"});
    if (state.mesh) fields(objects, "bed_mesh", {"profile_name", "probed_matrix", "mesh_matrix", "mesh_min", "mesh_max", "profiles"});
    if (state.screw_tilt) fields(objects, "screws_tilt_adjust", {"results"});
    if (state.screw_round) fields(objects, "bed_screws", {"is_active", "state", "current_screw", "accepted_screws"});
    for (const Output& output : state.outputs) {
        const bool pin = output.kind == OutputKind::Switch || output.kind == OutputKind::Dimmer;
        fields(objects, output.object.c_str(), {output.kind == OutputKind::Light ? "color_data" : pin ? "value" : "speed"});
    }
    for (const FilamentSensor& sensor : state.filament_sensors) {
        fields(objects, sensor.object.c_str(), {"filament_detected"});
    }
    for (const std::string& sensor : sensors) {
        if (sensor.rfind("heater_generic ", 0) == 0) {
            fields(objects, sensor.c_str(), {"temperature", "power"});
        } else {
            fields(objects, sensor.c_str(), {"temperature"});
        }
    }
}

} // namespace alabaster_screen
