#include "alabaster_screen/network.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;

TEST_CASE("names with colons and backslashes survive nmcli's format") {
    CHECK(split_terse(R"(a\:b:c\\d::)") == std::vector<std::string>{"a:b", "c\\d", "", ""});
}

TEST_CASE("the Wi-Fi list has each network once, the one in use first") {
    const auto wifi = parse_wifi_list(" :Weak:20:WPA2\n"
                                      " :Strong:90:WPA1 WPA2\n"
                                      " :Mine:80:WPA2\n"
                                      "*:Mine:40:WPA2 WPA3\n"
                                      " :Mine:95:WPA2\n"
                                      " ::99:WPA2\n"
                                      " :Cafe:50:\n"
                                      " :Work:45:WPA2 802.1X\n"
                                      " :Old:44:WEP\n");
    REQUIRE(wifi.size() == 6);
    CHECK(wifi[0].ssid == "Mine");
    CHECK(wifi[0].connected);
    CHECK(wifi[0].signal == 40);
    CHECK(wifi[1].ssid == "Strong");
    CHECK(wifi[1].security == WifiSecurity::Password);
    CHECK(wifi[2].security == WifiSecurity::Open);
    CHECK(wifi[3].security == WifiSecurity::Unsupported);
    CHECK(wifi[4].security == WifiSecurity::Unsupported);
    CHECK(wifi[5].ssid == "Weak");
}
