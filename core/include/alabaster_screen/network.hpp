#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace alabaster_screen {

enum class WifiSecurity {
    Open,
    Password,
    /** Needs a user name, or is too old to be safe. */
    Unsupported,
};

struct WifiNetwork {
    std::string ssid;
    /** 0-100 */
    int signal = 0;
    WifiSecurity security = WifiSecurity::Open;
    bool connected = false;
    /** NetworkManager's id of the saved connection; empty when there is none. */
    std::string saved;
};

/** How the computer the screen is connected to reaches the network. */
struct Network {
    bool loaded = false;
    std::string hostname;
    /** Empty: not connected. */
    std::string address;
    /** The address belongs to a Wi-Fi adapter. */
    bool wireless = false;
    /** NetworkManager answers, so Wi-Fi can be chosen here. */
    bool managed = false;
    bool has_wifi = false;
    /** The one in use first, then the strongest. */
    std::vector<WifiNetwork> wifi;

    const WifiNetwork* connected() const;
    const WifiNetwork* find(const std::string& ssid) const;
};

/** One line of `nmcli --terse`, whose fields are divided by colons and escaped with backslashes. */
std::vector<std::string> split_terse(std::string_view line);

/** `nmcli --terse --fields IN-USE,SSID,SIGNAL,SECURITY device wifi list`. One entry for each name. */
std::vector<WifiNetwork> parse_wifi_list(std::string_view output);

/** WPA allows no others. */
inline constexpr std::size_t kShortestWifiPassword = 8;
inline constexpr std::size_t kLongestWifiPassword = 63;

enum class JoinResult {
    Joined,
    WrongPassword,
    /** The installer has not given this screen the permission. */
    NotAllowed,
    Failed,
};

} // namespace alabaster_screen
