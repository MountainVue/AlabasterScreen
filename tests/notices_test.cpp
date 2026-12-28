#include "alabaster_screen/notices.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;

TEST_CASE("warnings keep their line breaks and come once") {
    JsonDocument info;
    deserializeJson(info, R"({"warnings":["one<br/>two","one<br/>two"],"failed_components":["timelapse"]})");
    const auto notices = parse_moonraker_warnings(info.as<JsonVariantConst>());
    REQUIRE(notices.size() == 2);
    CHECK(notices[0].kind == Notice::Kind::FailedComponent);
    CHECK(notices[1].text == "one\ntwo");
    CHECK(notices[1].is_warning());
}

TEST_CASE("dismissed announcements are left out") {
    JsonDocument entries;
    deserializeJson(entries, R"([{"entry_id":"a","title":"A","feed":"klipper","date":12.5,"dismissed":false},
                                 {"entry_id":"b","title":"B","dismissed":true},{"title":"no id"}])");
    const auto news = parse_announcements(entries.as<JsonArrayConst>());
    REQUIRE(news.size() == 1);
    CHECK(news[0].source == "Klipper");
    CHECK(news[0].date == 12.5);
    CHECK_FALSE(news[0].is_warning());
}
