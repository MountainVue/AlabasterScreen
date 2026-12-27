#include "alabaster_screen/printer_state.hpp"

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
