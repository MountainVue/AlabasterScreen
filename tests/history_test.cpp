#include "alabaster_screen/history.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;

TEST_CASE("the history leaves out the running print, and any other end is a failure") {
    JsonDocument jobs;
    deserializeJson(jobs, R"([{"job_id":"3","filename":"c.gcode","status":"in_progress"},
        {"job_id":"2","filename":"b.gcode","status":"klippy_shutdown","exists":true,"start_time":100.5,"metadata":{"modified":7}},
        {"job_id":"1","filename":"a.gcode","status":"cancelled","exists":false,"filament_used":1200}])");
    PrintHistory history;
    history.prints = parse_history(jobs.as<JsonArrayConst>());
    REQUIRE(history.prints.size() == 2);
    CHECK(history.prints[0].outcome == JobState::Error);
    CHECK(history.prints[0].started == 100.5);
    CHECK(history.prints[0].file().modified == 7);
    REQUIRE(history.find("1") != nullptr);
    CHECK(history.find("1")->outcome == JobState::Cancelled);
    CHECK_FALSE(history.find("1")->file_exists);
    CHECK(history.find("3") == nullptr);
}
