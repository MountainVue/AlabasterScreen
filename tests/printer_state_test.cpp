#include "alabaster_screen/printer_state.hpp"
#include "alabaster_screen/subscription.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;

namespace {
void apply_json(PrinterState& state, const char* json) {
    JsonDocument doc;
    deserializeJson(doc, json);
    apply_status(state, doc.as<JsonObjectConst>());
}
} // namespace

TEST_CASE("a partial update leaves other fields alone") {
    PrinterState state;
    apply_json(state, R"({"print_stats":{"state":"printing","filename":"a.gcode","print_duration":10},
                          "extruder":{"temperature":200.4,"target":210}})");
    apply_json(state, R"({"extruder":{"temperature":205.1}})");
    CHECK(state.job == JobState::Printing);
    CHECK(state.filename == "a.gcode");
    CHECK(state.extruder.temperature == doctest::Approx(205.1));
    CHECK(state.extruder.target == 210);
}

TEST_CASE("a heater Klipper answers with null is absent") {
    PrinterState state;
    apply_json(state, R"({"heater_bed":{"temperature":null,"target":null}})");
    CHECK_FALSE(state.bed.present);
}

TEST_CASE("progress uses the slicer's byte range when it is known") {
    PrinterState state;
    state.file_position = 600;
    state.sd_progress = 0.6;
    CHECK(progress(state) == doctest::Approx(0.6));
    state.metadata = FileMetadata{std::nullopt, 100, 1100, std::nullopt, std::nullopt};
    CHECK(progress(state) == doctest::Approx(0.5));
}

TEST_CASE("remaining time prefers the slicer, then file position, then filament") {
    PrinterState state;
    state.job = JobState::Printing;
    state.print_duration = 600;
    state.sd_progress = 0.25;
    CHECK(*remaining_seconds(state) == doctest::Approx(1800));

    state.metadata = FileMetadata{3000.0, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    CHECK(*remaining_seconds(state) == doctest::Approx(2400));

    state.metadata = FileMetadata{std::nullopt, std::nullopt, std::nullopt, 1000.0, std::nullopt};
    state.sd_progress = 0;
    state.filament_used = 200;
    CHECK(*remaining_seconds(state) == doctest::Approx(2400));

    state.print_duration = 30;
    CHECK_FALSE(remaining_seconds(state).has_value());
}

TEST_CASE("no remaining time without an active job") {
    PrinterState state;
    state.job = JobState::Complete;
    state.sd_progress = 1;
    CHECK_FALSE(remaining_seconds(state).has_value());
}

TEST_CASE("layer total falls back to the slicer's layer count") {
    PrinterState state;
    apply_json(state, R"({"print_stats":{"info":{"current_layer":3,"total_layer":null}}})");
    state.metadata = FileMetadata{std::nullopt, std::nullopt, std::nullopt, std::nullopt, 180};
    CHECK(*layer(state).current == 3);
    CHECK(*layer(state).total == 180);
}

TEST_CASE("the printer's own sensors are named for reading, and the chamber comes first") {
    PrinterState state;
    JsonDocument status;
    deserializeJson(status, R"({"temperature_sensor raspberry_pi":{"temperature":42},
                                "heater_generic chamber":{"temperature":50},"fan":{"speed":0.4}})");
    apply_status(state, status.as<JsonObjectConst>());
    REQUIRE(state.sensors.size() == 2);
    CHECK(state.sensors[0].name == "Raspberry Pi");
    CHECK(primary_sensor(state)->name == "Chamber");
    CHECK(state.fan_speed.value_or(0) == doctest::Approx(0.4));

    deserializeJson(status, R"({"temperature_sensor raspberry_pi":{"temperature":43}})");
    apply_status(state, status.as<JsonObjectConst>());
    CHECK(state.sensors.size() == 2);
    CHECK(state.sensors[0].temperature == 43);
}

TEST_CASE("filament grams follow the share of the file that was extruded") {
    FileMetadata metadata;
    CHECK_FALSE(filament_grams(metadata, 100).has_value());
    metadata.filament_total = 200;
    metadata.filament_weight_total = 10;
    CHECK(filament_grams(metadata, 100) == 5);
}

TEST_CASE("a press moves no further than the axis goes, and never below the bed") {
    PrinterState state;
    state.job = JobState::Standby;
    state.motion.homed = {true, true, true};
    state.motion.minimum = {0, 0, -2};
    state.motion.maximum = {305, 240, 305};
    state.motion.toolhead = {300, 5, 1.5};
    state.motion.position = {300, 5, 1.4};
    CHECK(jog_distance(state, Axis::X, 10, true) == doctest::Approx(5));
    CHECK(jog_distance(state, Axis::X, 10, false) == doctest::Approx(-10));
    CHECK(jog_distance(state, Axis::Y, 50, false) == doctest::Approx(-5));
    CHECK(jog_distance(state, Axis::Z, 10, false) == doctest::Approx(-1.4));
    state.motion.position[2] = -0.1;
    CHECK(jog_distance(state, Axis::Z, 1, false) == 0);
    CHECK(jog_distance(state, Axis::Z, 1, true) == doctest::Approx(1));
}

TEST_CASE("extruding needs a hot nozzle, also where Klipper's own limit is off") {
    PrinterState state;
    state.job = JobState::Standby;
    state.extruder = {true, 28, 0, 300.0};
    state.min_extrude_temperature = 0;
    CHECK_FALSE(can_extrude(state));
    state.extruder.temperature = 171;
    CHECK(can_extrude(state));
    state.job = JobState::Printing;
    CHECK_FALSE(can_extrude(state));
}

TEST_CASE("outputs and macros come from the printer's objects") {
    PrinterState state;
    apply_objects(state, {"heater_fan hotend_fan", "output_pin Beeper", "output_pin _hidden", "fan", "neopixel bar",
                          "gcode_macro _HELPER", "gcode_macro PAUSE", "gcode_macro M109", "gcode_macro Park_Front",
                          "gcode_macro LOAD_FILAMENT"});
    REQUIRE(state.outputs.size() == 4);
    CHECK(state.outputs[0].kind == OutputKind::PartFan);
    CHECK_FALSE(state.outputs[1].known);
    CHECK(state.outputs[3].kind == OutputKind::Automatic);
    REQUIRE(state.macros.size() == 2);
    CHECK(state.macros[1].name == "PARK_FRONT");
    CHECK(state.macros[1].label == "Park Front");
    CHECK(state.load_macro == "LOAD_FILAMENT");
    CHECK(state.unload_macro.empty());
    apply_objects(state, {"gcode_macro UNLOAD_FILAMENT", "gcode_macro filament_unload", "gcode_macro Filament_Load"});
    CHECK(state.load_macro == "FILAMENT_LOAD");
    CHECK(state.unload_macro == "UNLOAD_FILAMENT");
    apply_objects(state, {"heater_fan hotend_fan", "output_pin Beeper", "fan", "neopixel bar", "gcode_macro Park_Front",
                          "gcode_macro LOAD_FILAMENT"});

    JsonDocument doc;
    deserializeJson(doc, R"({"output_pin beeper":{"pwm":true,"scale":2},"neopixel bar":{"color_order":["GRBW"]},
                             "bltouch":{},"gcode_macro park_front":{"description":"Front"}})");
    apply_settings(state, doc.as<JsonObjectConst>());
    CHECK(state.outputs[1].kind == OutputKind::Dimmer);
    CHECK(state.outputs[1].scale == 2);
    CHECK(state.outputs[2].channels == "GRBW");
    CHECK(state.macros[1].description == "Front");
    CHECK(state.z_offset_home == ZOffsetHome::Probe);
    deserializeJson(doc, R"({"output_pin Beeper":{"value":1},"neopixel bar":{"color_data":[[0,0,0,0.8]]}})");
    apply_status(state, doc.as<JsonObjectConst>());
    CHECK(state.outputs[1].value == doctest::Approx(0.5));
    CHECK(state.outputs[2].value == doctest::Approx(0.8));
}

TEST_CASE("filament sensors come from the printer's objects and say whether they see filament") {
    PrinterState state;
    apply_objects(state, {"filament_switch_sensor Tool_Head", "filament_motion_sensor encoder", "filament_switch_sensor _spare"});
    REQUIRE(state.filament_sensors.size() == 2);
    CHECK(state.filament_sensors[0].name == "Tool Head");
    CHECK_FALSE(state.filament_sensors[0].detected.has_value());

    JsonDocument request;
    write_subscription(request.to<JsonObject>(), state, {});
    CHECK(request["filament_switch_sensor Tool_Head"][0] == "filament_detected");
    CHECK(request["filament_motion_sensor encoder"][0] == "filament_detected");

    JsonDocument doc;
    deserializeJson(doc, R"({"filament_switch_sensor Tool_Head":{"filament_detected":false},
                             "filament_motion_sensor encoder":{"filament_detected":true}})");
    apply_status(state, doc.as<JsonObjectConst>());
    deserializeJson(doc, R"({"filament_motion_sensor encoder":{"enabled":false}})");
    apply_status(state, doc.as<JsonObjectConst>());
    CHECK(state.filament_sensors[0].detected == false);
    CHECK(state.filament_sensors[1].detected == true);
    apply_objects(state, {"fan"});
    CHECK(state.filament_sensors.empty());
}

TEST_CASE("the paper test uses what decides where Z is 0") {
    PrinterState state;
    JsonDocument doc;
    const auto read = [&](const char* json) {
        deserializeJson(doc, json);
        apply_settings(state, doc.as<JsonObjectConst>());
        return state.z_calibration.command;
    };
    CHECK(read(R"({"probe":{},"stepper_z":{"position_endstop":-0.5}})") == "Z_ENDSTOP_CALIBRATE");
    CHECK(state.z_offset_home == ZOffsetHome::Endstop);
    CHECK(read(R"({"probe":{},"safe_z_home":{"home_xy_position":[150,100]}})") ==
          "PROBE_CALIBRATE");
    CHECK(state.z_calibration.over_bed == std::array<double, 2>{150, 100});
    CHECK(read(R"({"beacon":{}})").empty());
}

TEST_CASE("a paper test step is cut short above the bed, but never upwards") {
    PrinterState state;
    CHECK(paper_distance(state, 5, true) == doctest::Approx(-0.1));
    state.z_calibration.height = 6.4;
    CHECK(paper_distance(state, 5, true) == doctest::Approx(-5));
    state.z_calibration.height = 3;
    CHECK(paper_distance(state, 5, true) == doctest::Approx(-2));
    state.z_calibration.height = -0.3;
    CHECK(paper_distance(state, 1, true) == doctest::Approx(-0.1));
    CHECK(paper_distance(state, 0.01, true) == doctest::Approx(-0.01));
    CHECK(paper_distance(state, 5, false) == doctest::Approx(5));
}
