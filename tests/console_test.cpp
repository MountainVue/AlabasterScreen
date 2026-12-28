#include "alabaster_screen/console.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;
using Kind = ConsoleLine::Kind;

TEST_CASE("the console hides temperature reports and marks errors") {
    ConsoleLog log;
    log.add_reply("ok T:24.1 /0.0 B:23.8 /0.0", 1);
    log.add_reply("T0:24.1 /0.0", 1);
    log.add_reply("B:60.0 /60.0", 1);
    log.add_reply("// Tool ready\n!! Must home axis first\necho: hello  ", 2);
    REQUIRE(log.lines().size() == 3);
    CHECK(log.lines()[0].text == "Tool ready");
    CHECK(log.lines()[1].kind == Kind::Error);
    CHECK(log.lines()[1].text == "Must home axis first");
    CHECK(log.lines()[2].text == "hello");
}

TEST_CASE("Moonraker's history replaces the lines, and a line keeps its id while others go") {
    JsonDocument store;
    deserializeJson(store, R"([{"message":"M105","time":1,"type":"command"},{"message":"B:1","time":2,"type":"response"},
                               {"message":"// done","time":3,"type":"response"}])");
    ConsoleLog log;
    log.add_command("old", 0);
    log.load(store.as<JsonArrayConst>());
    REQUIRE(log.lines().size() == 2);
    CHECK(log.lines()[0].kind == Kind::Command);
    const int id = log.lines()[1].id;
    for (std::size_t i = 0; i < ConsoleLog::kLines - 1; ++i) log.add_command("G28", 4);
    REQUIRE(log.find(id));
    CHECK(log.find(id)->text == "done");
    log.add_command("G28", 5);
    CHECK_FALSE(log.find(id));
}

TEST_CASE("typed G-code waits for a print, a pause and the paper test") {
    PrinterState state;
    CHECK_FALSE(can_send_gcode(state));
    state.job = JobState::Standby;
    CHECK(can_send_gcode(state));
    state.z_calibration.active = true;
    CHECK_FALSE(can_send_gcode(state));
    state.z_calibration.active = false;
    for (JobState job : {JobState::Printing, JobState::Paused}) {
        state.job = job;
        CHECK_FALSE(can_send_gcode(state));
    }
}
