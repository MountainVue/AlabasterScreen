#include "alabaster_screen/power.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;

namespace {

PowerDevice device(const char* status, bool locked) {
    JsonDocument json;
    json["device"] = "psu_24v";
    json["status"] = status;
    json["locked_while_printing"] = locked;
    return *parse_power_device(json);
}

} // namespace

TEST_CASE("a power device keeps Moonraker's name and gets a readable one") {
    CHECK(device("on", false).id == "psu_24v");
    CHECK(device("on", false).name == "Psu 24v");
    CHECK(device("error", false).status == PowerStatus::Failed);
    CHECK_FALSE(parse_power_device(JsonDocument()));
}

TEST_CASE("a locked device cannot be switched during a print, or one whose state is unknown at all") {
    PrinterState printing;
    printing.job = JobState::Printing;
    CHECK_FALSE(can_switch(printing, true, device("on", true)));
    CHECK(can_switch(printing, true, device("on", false)));
    CHECK(can_switch(printing, false, device("on", true)));
    CHECK_FALSE(can_switch({}, true, device("init", false)));
    CHECK_FALSE(can_switch({}, true, device("error", false)));
}
