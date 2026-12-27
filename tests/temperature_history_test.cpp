#include "alabaster_screen/temperature_history.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;

TEST_CASE("the graph keeps the last twenty minutes and nothing older") {
    TemperatureHistory history;
    PrinterState state;
    state.extruder.present = true;
    for (std::size_t i = 0; i < TemperatureHistory::kSeconds + 5; ++i) {
        state.extruder.temperature = static_cast<double>(i);
        history.sample(state);
    }
    CHECK(history.series("extruder").size() == TemperatureHistory::kSeconds);
    CHECK(history.series("extruder").front() == 5);
    CHECK(history.series("heater_bed").empty());
}

TEST_CASE("a new store replaces the old readings") {
    TemperatureHistory history;
    JsonDocument store;
    deserializeJson(store, R"({"extruder":{"temperatures":[20,21],"powers":[0.5]},"heater_bed":{"temperatures":[22,null]}})");
    history.load(store.as<JsonObjectConst>());
    history.load(store.as<JsonObjectConst>());
    CHECK(history.series("extruder").size() == 2);
    CHECK(history.series("heater_bed").size() == 1);
    CHECK(history.power("extruder").size() == 1);
    CHECK(history.power("heater_bed").empty());
}
