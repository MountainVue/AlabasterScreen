#include "touch/screen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace alabaster_screen::ui {

namespace {

std::string reading(Limit limit, double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.1f", limit == Limit::MinimumCruise ? value * 100 : value);
    std::string result = text;
    if (result.size() > 2 && result.compare(result.size() - 2, 2, ".0") == 0) result.erase(result.size() - 2);
    return result;
}

} // namespace

void Screen::limits() {
    struct Row {
        Limit limit;
        Text label;
        const char* unit;
        double now;
        double configured;
    };
    constexpr struct {
        Text label;
        const char* unit;
    } kLabels[] = {{Text::Velocity, "mm/s"}, {Text::Acceleration, "mm/s\u00b2"}, {Text::SquareCorner, "mm/s"}, {Text::MinimumCruise, "%"}};

    const Rect area = subpage(t_(Text::Limits));
    std::vector<Row> shown;
    bool same = true;
    for (Limit limit : kLimits) {
        const auto place = static_cast<std::size_t>(limit);
        const auto& now = s_.limits.now[place];
        const auto& configured = s_.limits.configured[place];
        if (!now || !configured) continue;
        const auto wanted = view_.wanted_values.find(limit_key(limit));
        const double value = wanted != view_.wanted_values.end() ? wanted->second : *now;
        same = same && std::abs(value - *configured) < 0.0005;
        shown.push_back({limit, kLabels[place].label, kLabels[place].unit, value, *configured});
    }
    const bool usable = live_ && !is_calibrating(s_);
    const ButtonSpec reset{t_(Text::Reset), {Action::ResetLimits}, &icon_refresh_24, ButtonKind::Neutral, usable && !same};
    const int reset_x = body_.right() - natural_width(reset);
    button({reset_x, body_.y, natural_width(reset), 44}, reset);
    p_.text(reset_x - 16, body_.y + 22, t_(Text::NowAndConfigured), kBody, {kWhite, LV_OPA_COVER, Align::Right});
    if (shown.empty()) return;

    constexpr int kReading = 200;
    constexpr int kTurn = 72;
    const double step = (area.h + kGap) / 4.0;
    for (std::size_t i = 0; i < shown.size(); ++i) {
        const Row& row = shown[i];
        const int top = area.y + round(step * static_cast<double>(i));
        const Rect r{area.x, top, area.w, area.y + round(step * static_cast<double>(i + 1)) - kGap - top};
        card(r);
        const int middle = r.y + r.h / 2;
        const int up_x = r.right() - 12 - kTurn;
        const int down_x = up_x - kReading - kTurn;
        const int room = down_x - r.x - kInset - kGap;
        p_.text(r.x + kInset, middle - 12, t_(row.label), kTitle, at_most(room));
        p_.text(r.x + kInset, middle + 13, row.unit, kBody, at_most(room));
        const auto turn = [&](int x, bool up) {
            button({x, r.y + 10, kTurn, r.h - 20},
                   {"", {Action::TurnLimit, 2 * static_cast<int>(row.limit) + up}, up ? &icon_add_24 : &icon_minus_24,
                    ButtonKind::Neutral, usable && turn_limit(s_.limits, row.limit, row.now, up) != row.now});
        };
        turn(down_x, false);
        const bool above = row.now > row.configured + 0.0005 && row.limit != Limit::MinimumCruise;
        p_.text(down_x + kTurn + kReading / 2, middle, reading(row.limit, row.now) + " / " + reading(row.limit, row.configured),
                kValue, {above ? kCautionText : kWhite, LV_OPA_COVER, Align::Center, kReading - 8});
        turn(up_x, true);
    }
}

} // namespace alabaster_screen::ui
