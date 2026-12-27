#include "alabaster_screen/ui/profile.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace alabaster_screen::ui;

TEST_CASE("small e-paper panels are detected at any common size and orientation") {
    for (DisplayInfo display :
         {DisplayInfo{296, 128, ColorDepth::Mono, true}, DisplayInfo{128, 296, ColorDepth::Mono, true},
          DisplayInfo{250, 122, ColorDepth::Mono, true}, DisplayInfo{212, 104, ColorDepth::Mono, true},
          DisplayInfo{296, 152, ColorDepth::Grey, true}}) {
        const ProfileChoice choice = choose_profile(display, "auto");
        REQUIRE(choice.profile != nullptr);
        CHECK(std::string(choice.profile->id) == "epaper-strip");
    }
}

TEST_CASE("a display nothing fits says so") {
    const ProfileChoice choice = choose_profile({800, 480, ColorDepth::Color, false}, "auto");
    CHECK(choice.profile == nullptr);
    CHECK(choice.reason == "no profile fits a 800x480 display");
}

TEST_CASE("a profile named in the config wins over detection") {
    const ProfileChoice choice = choose_profile({800, 480, ColorDepth::Color, false}, "epaper-strip");
    REQUIRE(choice.profile != nullptr);
    CHECK(choice.reason == "selected in the config");
}

TEST_CASE("an unknown profile name is an error, not a silent fallback") {
    CHECK(choose_profile({296, 128, ColorDepth::Mono, true}, "nope").profile == nullptr);
}

TEST_CASE("square and large e-paper panels are not strips") {
    CHECK(choose_profile({200, 200, ColorDepth::Mono, true}, "auto").profile == nullptr);
    CHECK(choose_profile({800, 480, ColorDepth::Mono, true}, "auto").profile == nullptr);
}
