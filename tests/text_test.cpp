#include "alabaster_screen/text.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace alabaster_screen;

TEST_CASE("strings come from Alabaster's catalogue") {
    const Strings nb("nb_NO.UTF-8");
    CHECK(std::string(nb.code()) == "nb");
    CHECK(std::string(nb(Text::Printing)) == "Skriver ut");
    CHECK(std::string(nb(Text::KeepPrinting)) == "Fortsett utskriften");
}

TEST_CASE("an unknown language falls back to English") {
    const Strings unknown("tlh");
    CHECK(std::string(unknown.code()) == "en");
    CHECK(std::string(unknown(Text::Paused)) == "Paused");
}

TEST_CASE("a language is found by its own code and by the system's") {
    for (const Strings& strings : languages()) CHECK(std::string(Strings(strings.code()).code()) == strings.code());
    const auto found = [](const char* code) { return std::string(Strings(code).code()); };
    CHECK(found("de_AT.UTF-8") == "de");
    CHECK(found("zh_CN.UTF-8") == "zh-Hans");
    CHECK(found("zh_TW.UTF-8") == "zh-Hant");
    CHECK(found("zh_HK.UTF-8") == "zh-Hant");
    CHECK(found("yue_HK.UTF-8") == "yue");
}

TEST_CASE("durations use the catalogue's patterns") {
    CHECK(format_duration(Strings("nb"), 4320) == "1 t 12 min");
    CHECK(format_duration(Strings("en"), 4320) == "1h 12m");
    CHECK(format_duration(Strings("en"), 59 * 60) == "59m");
}

TEST_CASE("placeholders without an argument stay as written") {
    CHECK(format("{a} and {b}", {{"a", "1"}}) == "1 and {b}");
}
