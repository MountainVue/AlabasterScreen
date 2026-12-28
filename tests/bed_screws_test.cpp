#include "alabaster_screen/printer_state.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;

namespace {
JsonDocument json(const char* text) {
    JsonDocument document;
    REQUIRE_FALSE(deserializeJson(document, text));
    return document;
}
} // namespace

TEST_CASE("screws have short names, and those without one are named by their place") {
    const JsonDocument section = json(R"({"screw1":[30,40],"screw1_name":"front left screw","screw2":"250, 40",
        "screw2_name":"screw at 250.000,40.000","screw3":[250,260],"screw3_fine_adjust":[240,250]})");
    const auto screws = parse_screws(section.as<JsonObjectConst>());
    REQUIRE(screws.size() == 3);
    CHECK(screws[0].name == "Front left");
    CHECK(screws[1].name == "250, 40");
    CHECK(screws[1].x == 250);
    CHECK(parse_screws(section.as<JsonObjectConst>(), true).size() == 1);
}

TEST_CASE("screws are laid out as on the bed, the back row first") {
    const std::vector<BedScrew> corners{{"", 30, 30}, {"", 300, 32}, {"", 300, 300}, {"", 30, 298}};
    CHECK(screw_rows(corners) == std::vector<std::vector<std::size_t>>{{3, 2}, {0, 1}});
    const std::vector<BedScrew> three{{"", 150, 280}, {"", 30, 30}, {"", 270, 30}};
    CHECK(screw_rows(three) == std::vector<std::vector<std::size_t>>{{0}, {1, 2}});
    CHECK(screw_rows({}).empty());
}

TEST_CASE("the measured turns follow the screws' numbers") {
    ScrewTilt tilt;
    apply_screw_tilt(tilt, json(R"({"results":{"screw2":{"sign":"CCW","adjust":"01:15","is_base":false},
        "screw1":{"sign":"CW","adjust":"00:00","is_base":true},"screw3":{"sign":"CW","adjust":"00:05","is_base":false}}})")
                               .as<JsonObjectConst>());
    REQUIRE(tilt.turns.size() == 3);
    CHECK(tilt.turns[0]->reference);
    CHECK_FALSE(tilt.turns[0]->level());
    CHECK(tilt.turns[1]->minutes == 75);
    CHECK_FALSE(tilt.turns[1]->clockwise);
    CHECK(tilt.turns[2]->level());
    apply_screw_tilt(tilt, json("{}").as<JsonObjectConst>());
    CHECK(tilt.turns.size() == 3);
}

TEST_CASE("accepted screws are those just behind the nozzle, around the bed") {
    ScrewRound round;
    round.screws = {{"", 0, 0}, {"", 1, 0}, {"", 1, 1}, {"", 0, 1}};
    apply_screw_round(round, json(R"({"is_active":true,"state":"adjust","current_screw":1,"accepted_screws":2})").as<JsonObjectConst>());
    CHECK(round.is_accepted(0));
    CHECK(round.is_accepted(3));
    CHECK_FALSE(round.is_accepted(1));
    CHECK_FALSE(round.is_accepted(2));
    apply_screw_round(round, json(R"({"accepted_screws":-1})").as<JsonObjectConst>());
    CHECK(round.accepted == 0);
    apply_screw_reply(round, "// Bed screws tool completed successfully");
    CHECK(round.finished);
    apply_screw_round(round, json(R"({"is_active":true})").as<JsonObjectConst>());
    CHECK_FALSE(round.finished);
}

TEST_CASE("a round of the bed screws or a measurement locks everything that moves") {
    PrinterState state;
    state.job = JobState::Standby;
    state.motion.homed = {true, true, true};
    REQUIRE(can_jog(state, Axis::X));
    REQUIRE(is_free(state));
    state.screw_round.emplace();
    state.screw_round->active = true;
    CHECK_FALSE(can_jog(state, Axis::X));
    CHECK_FALSE(is_free(state));
    state.screw_round->active = false;
    CHECK(can_jog(state, Axis::X));
    begin_measuring(state.shaper, ShaperAxes::X);
    CHECK_FALSE(can_jog(state, Axis::X));
    CHECK_FALSE(can_extrude(state));
    end_measuring(state.shaper);
    CHECK(is_free(state));
}
