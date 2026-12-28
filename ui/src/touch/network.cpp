#include "touch/screen.hpp"

namespace alabaster_screen::ui {

void Screen::network() {
    constexpr int kSide = 240;
    constexpr int kRow = 68;
    const Rect area = subpage(t_(Text::Network));
    if (view_.network == nullptr || !view_.network->network.loaded) {
        card(area);
        return message(area, t_(Text::LoadingNetwork));
    }
    const NetworkView& view = *view_.network;
    const Network& network = view.network;
    connection({area.x, area.y, kSide, area.h});

    const Rect list{area.x + kSide + kGap, area.y, area.w - kSide - kGap, area.h};
    if (!network.managed) {
        card(list);
        const int center = list.x + list.w / 2;
        const int middle = list.y + list.h / 2;
        const int room = list.w - 2 * kInset;
        p_.text(center, middle - 28, t_(Text::WifiElsewhere), kTitle, {kWhite, LV_OPA_COVER, Align::Center, room});
        p_.paragraph(list.x + kInset, middle + 2, room, kBodyLine, 3, t_(Text::WifiElsewhereDetail), kBody,
                     {kWhite, kMutedText, Align::Center});
        return;
    }
    if (!network.has_wifi) {
        card(list);
        return message(list, t_(Text::NoWifi));
    }

    const bool busy = view.searching || !view.joining.empty();
    const ButtonSpec search{t_(view.searching ? Text::Searching : Text::SearchNetworks), {Action::SearchNetworks},
                            &icon_refresh_24, ButtonKind::Neutral, !busy};
    const int width = natural_width(search);
    button({body_.right() - width, body_.y, width, 44}, search);
    if (network.wifi.empty()) {
        card(list);
        return message(list, t_(view.searching ? Text::Searching : Text::NoNetworks));
    }
    rows(list, "wifi", network.wifi.size(), kRow,
         [&](std::size_t i) {
             const bool usable = view.joining.empty() && network.wifi[i].security != WifiSecurity::Unsupported;
             return usable ? std::optional(Command{Action::ChooseNetwork, static_cast<int>(i)}) : std::nullopt;
         },
         [&](const Rect& r, std::size_t i) { network_row(r, network.wifi[i]); });
}

void Screen::connection(const Rect& r) {
    const Network& network = view_.network->network;
    const bool joining = !view_.network->joining.empty();
    const bool connected = !network.address.empty() && !(joining && network.wireless);
    const int x = r.x + kInset;
    const int room = r.w - 2 * kInset;
    card(r);
    p_.icon(x, r.y + 16, connected ? icon_check_24 : joining ? icon_refresh_24 : icon_warning_24,
            connected ? kGreen : joining ? kWhite : kCautionText);
    p_.text(x + kIcon + kGap, r.y + 28, t_(connected ? Text::Connected : joining ? Text::Connecting : Text::NotConnected),
            kTitle, at_most(room - kIcon - kGap));
    if (connected) {
        p_.text(x, r.y + 62, network.address, kValue, at_most(room));
    } else if (live_) {
        p_.paragraph(x, r.y + 60, room, kBodyLine, 3, t_(Text::WorksOffline), kBody, {});
    }

    const auto fact = [&](int bottom, Text label, const std::string& value) {
        p_.text(x, bottom - 38, t_(label), kBody, muted());
        p_.text(x, bottom - 14, value, kTitle, at_most(room));
    };
    fact(r.bottom() - 8, Text::Computer, network.hostname);
    const WifiNetwork* wifi = network.connected();
    int bottom = r.bottom() - 78;
    if (wifi != nullptr && !joining) {
        fact(bottom, Text::Wifi, wifi->ssid);
        bottom -= 70;
    }
    if (connected && (!network.wireless || wifi == nullptr)) {
        fact(bottom, Text::Connection, t_(network.wireless ? Text::Wifi : Text::Cable));
    }
}

void Screen::signal_bars(int x, int middle, int signal) {
    const int strength = signal > 75 ? 4 : signal > 55 ? 3 : signal > 30 ? 2 : 1;
    constexpr int kBar = 4;
    for (int i = 0; i < 4; ++i) {
        const int height = 5 * (i + 1);
        const bool lit = i < strength;
        p_.box({x + i * (kBar + 3), middle + 10 - height, kBar, height},
               {kWhite, lit ? std::uint8_t{LV_OPA_COVER} : opacity(23), std::nullopt, 0, 0, 1});
    }
}

void Screen::network_row(const Rect& r, const WifiNetwork& network) {
    const int middle = r.y + r.h / 2;
    const bool usable = network.security != WifiSecurity::Unsupported;
    const bool saved = !network.saved.empty();
    signal_bars(r.x + kInset, middle, network.signal);

    int right = r.right() - kInset;
    if (view_.network->joining == network.ssid) {
        right -= p_.text(right, middle, t_(Text::Connecting), kControl, {kActionPrimary, LV_OPA_COVER, Align::Right}) + kGap;
    } else if (network.connected) {
        right -= kIcon + kGap;
        p_.icon(right + kGap, middle - kIcon / 2, icon_check_24, kGreen);
    } else if (usable && network.security == WifiSecurity::Password && !saved) {
        right -= kIcon + kGap;
        p_.icon(right + kGap, middle - kIcon / 2, icon_lock_24, kWhite, kMutedText);
    }

    std::string detail;
    if (!usable) detail = t_(Text::NetworkUnsupported);
    else if (saved && !network.connected) detail = t_(Text::SavedNetwork);
    else if (network.security == WifiSecurity::Open) detail = t_(Text::OpenNetwork);
    const int x = r.x + kInset + kIcon + 12;
    const int room = right - x;
    p_.text(x, detail.empty() ? middle : middle - 12, network.ssid, kTitle, usable ? at_most(room) : muted(room));
    if (!detail.empty()) p_.text(x, middle + 12, detail, kBody, muted(room));
}

} // namespace alabaster_screen::ui
