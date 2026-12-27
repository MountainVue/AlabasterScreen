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

TEST_CASE("changing an option leaves the rest of the file alone") {
    const std::string file = "# mine\n[main]\n# en or nb\nlanguage:\nscreen = auto\n\n[printer x]\nlanguage: no\n";
    CHECK(with_main_option(file, "language", "nb") ==
          "# mine\n[main]\n# en or nb\nlanguage: nb\nscreen = auto\n\n[printer x]\nlanguage: no\n");
    CHECK(parse_config(with_main_option(file, "rotation", "180")).rotation == 180);
    CHECK(parse_config(with_main_option("", "language", "nb")).language == "nb");
}

TEST_CASE("a changed preset is written to its own section") {
    const std::string file = "[preset PLA]\nextruder: 210\n# stays\n[preset TPU]\nextruder: 230\nheater_bed: 40";
    std::vector<Preset> presets = parse_config(file).presets;
    presets[1] = {"TPU", 235, std::nullopt};
    CHECK(with_preset(file, presets, 1) == "[preset PLA]\nextruder: 210\n# stays\n[preset TPU]\nextruder: 235\n");
    presets[0].bed = 55;
    CHECK(parse_config(*with_preset(file, presets, 0)).presets[0].bed == 55);

    // Edited elsewhere meanwhile: that place is another material now.
    CHECK_FALSE(with_preset("[preset ABS]\nextruder: 250\n", presets, 0).has_value());
}

TEST_CASE("changing a default preset writes out all of them") {
    std::vector<Preset> presets = default_presets();
    presets[1].extruder = 235;
    const Config config = parse_config(*with_preset("[main]\nlanguage: nb\n", presets, 1));
    CHECK(config.language == "nb");
    REQUIRE(config.presets.size() == 3);
    CHECK(config.presets[0].extruder == 210);
    CHECK(config.presets[1].extruder == 235);
    CHECK(config.presets[1].bed == 80);
}

TEST_CASE("the graph's options are read back as they were written") {
    std::string file = "[main]\nlanguage: nb\n";
    CHECK_FALSE(parse_config(file).graph.show.has_value());
    file = with_graph_option(file, "minutes", "20");
    file = with_graph_option(file, "maximum", "300");
    file = with_graph_option(file, "power", "true");
    const std::vector<std::string> names{"heater_bed", "temperature_sensor chamber"};
    const Config config = parse_config(with_graph_option(file, "show", join_names(names)));
    CHECK(config.warnings.empty());
    CHECK(config.graph.minutes == 20);
    CHECK(config.graph.maximum == 300);
    CHECK(config.graph.power);
    CHECK(config.graph.show == names);
    CHECK(parse_config(with_graph_option(file, "show", join_names({}))).graph.show->empty());
    CHECK(parse_config("[graph]\nminutes: 90\nmaximum: 5\npower: maybe\n").warnings.size() == 3);
}

TEST_CASE("a preset is added at the end and removed without touching the others") {
    const std::string file = "[main]\nlanguage: nb\n\n[preset PLA]\nextruder: 210\n\n[preset TPU]\n# soft\nextruder: 230\n"
                             "\n# hot\n[preset ABS]\nextruder: 250\n";
    const std::vector<Preset> presets = parse_config(file).presets;
    CHECK(without_preset(file, presets, 1) ==
          "[main]\nlanguage: nb\n\n[preset PLA]\nextruder: 210\n\n# hot\n[preset ABS]\nextruder: 250\n");
    const std::string added = with_new_preset(file, "PLA Å ");
    CHECK(added == file + "\n[preset PLA Å]\n");
    CHECK(without_preset(added, parse_config(added).presets, 3) == file);
    CHECK_FALSE(without_preset(file, default_presets(), 1).has_value());
}

TEST_CASE("adding to or deleting from the default presets keeps the rest of them") {
    const auto names = [](const std::string& file) {
        std::string result;
        for (const Preset& preset : parse_config(file).presets) result += preset.name + " ";
        return result;
    };
    CHECK(names(with_new_preset("[main]", "TPU")) == "PLA PETG ABS TPU ");
    CHECK(names(*without_preset("[main]", default_presets(), 0)) == "PETG ABS ");
}

TEST_CASE("the last preset stays and a name is used once") {
    const std::string file = "[preset PLA]\nextruder: 210\n";
    CHECK_FALSE(without_preset(file, parse_config(file).presets, 0).has_value());
    CHECK_FALSE(can_name_preset(default_presets(), " pla "));
    CHECK_FALSE(can_name_preset(default_presets(), "  "));
    CHECK(can_name_preset(default_presets(), "PLA+"));
}
