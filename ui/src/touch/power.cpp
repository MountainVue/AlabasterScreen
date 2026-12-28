#include "touch/screen.hpp"

#include <algorithm>

namespace alabaster_screen::ui {

const PowerDevice* Screen::power_device(const std::string& id) const {
    if (view_.power_devices == nullptr) return nullptr;
    const auto found = std::find_if(view_.power_devices->begin(), view_.power_devices->end(),
                                    [&](const PowerDevice& d) { return d.id == id; });
    return found == view_.power_devices->end() ? nullptr : &*found;
}

bool Screen::can_toggle(const PowerDevice& device) const { return reached() && can_switch(s_, live_, device); }

void Screen::power() {
    constexpr int kRow = 76;
    const Rect area = subpage(t_(Text::Power));
    if (view_.power_devices == nullptr || view_.power_devices->empty()) return;
    const auto& devices = *view_.power_devices;
    const int height = std::min(area.h, static_cast<int>(devices.size()) * kRow + 2);
    const auto is_switching = [&](std::size_t i) {
        return view_.is_pending({Action::TogglePower, static_cast<int>(i)}) ||
               view_.is_pending({Action::ConfirmPowerOff, static_cast<int>(i)});
    };
    rows({area.x, area.y, area.w, height}, "power", devices.size(), kRow,
         [&](std::size_t i) {
             return can_toggle(devices[i]) && !is_switching(i)
                        ? std::optional(Command{Action::TogglePower, static_cast<int>(i)})
                        : std::nullopt;
         },
         [&](const Rect& r, std::size_t i) { power_row(r, devices[i], is_switching(i)); });
}

void Screen::power_row(const Rect& r, const PowerDevice& device, bool switching) {
    const int middle = r.y + r.h / 2;
    const bool on = device.status == PowerStatus::On;
    const bool failed = device.status == PowerStatus::Failed;

    p_.set_dimmed(!can_toggle(device));
    const int toggle_x = r.right() - kInset - 56;
    toggle(toggle_x, middle, on);
    p_.set_dimmed(false);

    std::string value = t_(on ? Text::On : Text::Off);
    if (switching) value = t_(on ? Text::TurningOff : Text::TurningOn);
    if (failed) value = "?";
    if (device.status == PowerStatus::Starting) value = t_(Text::StartingUp);
    const int value_right = toggle_x - 12;
    const int value_width = p_.text(value_right, middle, value, kValue,
                                    {switching ? kActionPrimary : kWhite, LV_OPA_COVER, Align::Right});

    p_.icon(r.x + kInset, middle - kIcon / 2, icon_power_24, on ? kActionPrimary : kWhite,
            on ? std::uint8_t{LV_OPA_COVER} : kMutedText);
    const int x = r.x + kInset + kIcon + 12;
    const int room = value_right - value_width - kGap - x;
    const bool locked = is_locked(s_, live_, device);
    p_.text(x, failed || locked ? middle - 13 : middle, device.name, kTitle, at_most(room));
    if (failed) {
        p_.text(x, middle + 13, t_(Text::NotResponding), kBody, colored(kCautionText, room));
    } else if (locked) {
        p_.text(x, middle + 13, t_(Text::LockedWhilePrinting), kBody, muted(room));
    }
}

} // namespace alabaster_screen::ui
