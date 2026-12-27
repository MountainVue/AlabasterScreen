#include "alabaster_screen/ui/profile.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace alabaster_screen::ui;

TEST_CASE("a display nothing fits says so") {
    const ProfileChoice choice = choose_profile({480, 320}, "auto");
    CHECK(choice.profile == nullptr);
    CHECK(choice.reason == "no profile fits a 480x320 display");
}

TEST_CASE("landscape screens from 800x480 up get the touch layout") {
    for (DisplayInfo display : {DisplayInfo{800, 480}, DisplayInfo{1024, 600}, DisplayInfo{1280, 800}}) {
        const ProfileChoice choice = choose_profile(display, "auto");
        REQUIRE(choice.profile != nullptr);
        CHECK(std::string(choice.profile->id) == "touch-landscape");
    }
    CHECK(choose_profile({480, 800}, "auto").profile == nullptr);
}

TEST_CASE("a profile named in the config wins over detection") {
    const ProfileChoice choice = choose_profile({480, 320}, "touch-landscape");
    REQUIRE(choice.profile != nullptr);
    CHECK(choice.reason == "selected in the config");
}

TEST_CASE("an unknown profile name is an error, not a silent fallback") {
    CHECK(choose_profile({800, 480}, "nope").profile == nullptr);
}
