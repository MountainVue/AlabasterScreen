#include "alabaster_screen/network.hpp"

#include <algorithm>
#include <cstdlib>

namespace alabaster_screen {

namespace {

WifiSecurity parse_security(const std::string& text) {
    const auto has = [&](const char* word) { return text.find(word) != std::string::npos; };
    if (text.empty() || text == "--") return WifiSecurity::Open;
    if (has("802.1X")) return WifiSecurity::Unsupported;
    if (has("WPA")) return WifiSecurity::Password;
    // "Enhanced open" is encrypted, but has no password.
    return has("OWE") ? WifiSecurity::Open : WifiSecurity::Unsupported;
}

} // namespace

const WifiNetwork* Network::connected() const {
    const auto found = std::find_if(wifi.begin(), wifi.end(), [](const WifiNetwork& n) { return n.connected; });
    return found == wifi.end() ? nullptr : &*found;
}

const WifiNetwork* Network::find(const std::string& ssid) const {
    const auto found = std::find_if(wifi.begin(), wifi.end(), [&](const WifiNetwork& n) { return n.ssid == ssid; });
    return found == wifi.end() ? nullptr : &*found;
}

std::vector<std::string> split_terse(std::string_view line) {
    std::vector<std::string> fields(1);
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '\\' && i + 1 < line.size()) {
            fields.back() += line[++i];
        } else if (line[i] == ':') {
            fields.emplace_back();
        } else {
            fields.back() += line[i];
        }
    }
    return fields;
}

std::vector<WifiNetwork> parse_wifi_list(std::string_view output) {
    std::vector<WifiNetwork> result;
    while (!output.empty()) {
        const std::size_t end = std::min(output.find('\n'), output.size());
        const std::vector<std::string> fields = split_terse(output.substr(0, end));
        output.remove_prefix(std::min(end + 1, output.size()));
        if (fields.size() < 4 || fields[1].empty()) continue; // a hidden network has no name
        const WifiNetwork next{fields[1], std::atoi(fields[2].c_str()), parse_security(fields[3]), fields[0] == "*", {}};
        // A name with several access points is one network; the one in use speaks for it, else the strongest.
        const auto same =
            std::find_if(result.begin(), result.end(), [&](const WifiNetwork& n) { return n.ssid == next.ssid; });
        if (same == result.end()) {
            result.push_back(next);
        } else if (!same->connected && (next.connected || next.signal > same->signal)) {
            *same = next;
        }
    }
    std::stable_sort(result.begin(), result.end(), [](const WifiNetwork& a, const WifiNetwork& b) {
        return a.connected != b.connected ? a.connected : a.signal > b.signal;
    });
    return result;
}

} // namespace alabaster_screen
