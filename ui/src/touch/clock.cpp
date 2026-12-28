#include "touch/screen.hpp"

namespace alabaster_screen::ui {

void Screen::clock() {
    constexpr int kIconGap = 10;
    constexpr int kReadingGap = 44;
    p_.box({0, 0, width_, height_}, {kSurfaceCanvas}, Command{Action::CloseClock});
    header(true, 0, false);

    const int room = height_ - kHead;
    const int middle = width_ / 2;
    const int clock_y = kHead + round(room * 0.35);
    const Painter::TextStyle centred{kWhite, LV_OPA_COVER, Align::Center, width_ - 2 * kPad};
    p_.text(middle, clock_y, view_.clock, kClock, centred);
    p_.text(middle, clock_y + 98, view_.date, kValue, centred);

    std::vector<Reading> shown = readings();
    if (shown.size() > 3) shown.resize(3);
    const auto target = [](const Reading& r) {
        return r.target.value_or(0) > 0 ? " / " + degrees(*r.target) : std::string();
    };
    int width = -kReadingGap;
    for (const Reading& r : shown) {
        width += kReadingGap + kIcon + kIconGap + kHero.width(degrees(r.temperature)) + kValue.width(target(r));
    }
    int x = middle - width / 2;
    const int y = kHead + round(room * 0.8);
    for (const Reading& r : shown) {
        p_.icon(x, y - kIcon / 2, *r.icon, r.color);
        x += kIcon + kIconGap;
        x += p_.text(x, y, degrees(r.temperature), kHero);
        x += p_.text(x, y + 6, target(r), kValue) + kReadingGap;
    }
}

} // namespace alabaster_screen::ui
