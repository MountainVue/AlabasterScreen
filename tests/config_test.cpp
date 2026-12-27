#include "alabaster_screen/config.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;

TEST_CASE("reads the KlipperScreen.conf shape") {
    const Config config = parse_config(R"(
# comment
[main]
language: nb
screen = touch-landscape
rotation: 180

[printer frankenforge]
moonraker_host: frankenforge.local
moonraker_port: 7125
moonraker_api_key: abc:def

[preset PLA]
extruder: 215
heater_bed: 60
)");
    CHECK(config.warnings.empty());
    CHECK(config.language == "nb");
    CHECK(config.screen == "touch-landscape");
    CHECK(config.rotation == 180);
    REQUIRE(config.printers.size() == 1);
    CHECK(config.printers[0].name == "frankenforge");
    CHECK(config.printers[0].moonraker_host == "frankenforge.local");
    CHECK(config.printers[0].moonraker_api_key == "abc:def");
    REQUIRE(config.presets.size() == 1);
    CHECK(config.presets[0].extruder == 215);
    CHECK(config.presets[0].bed == 60);
}

TEST_CASE("falls back to Alabaster's presets when the file defines none") {
    const Config config = parse_config("[main]\n");
    REQUIRE(config.presets.size() == 3);
    CHECK(config.presets[1].name == "PETG");
    CHECK(config.screen == "auto");
}

TEST_CASE("a preset without a bed temperature leaves the bed alone") {
    const Config config = parse_config("[preset TPU]\nextruder: 230\n");
    REQUIRE(config.presets.size() == 1);
    CHECK(config.presets[0].extruder == 230);
    CHECK_FALSE(config.presets[0].bed.has_value());
}

TEST_CASE("bad lines become warnings and keep their defaults") {
    const Config config =
        parse_config("[main]\nrotation: 45\nwhat\n[printer x]\nmoonraker_port: abc\n[nonsense]\nkey: 1\n");
    CHECK(config.rotation == 0);
    CHECK(config.printers[0].moonraker_port == 7125);
    CHECK(config.warnings.size() == 4);
}
