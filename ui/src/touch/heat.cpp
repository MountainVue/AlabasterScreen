#include "touch/screen.hpp"

#include <algorithm>
#include <cmath>

namespace alabaster_screen::ui {

void Screen::heat() {
    const int presets_y = body_.bottom() - 56;
    const std::vector<Rect> cards =
        cells(body_.x, body_.y, body_.w, presets_y - kGap - body_.y, {1, 1});
    const std::vector<Reading> all = readings();
    const Rect& list = cards[0];
    card(list);
    const std::size_t fitting = std::min<std::size_t>(all.size(), static_cast<std::size_t>((list.h - 2) / 60));
    const double step = fitting ? (list.h - 2) / static_cast<double>(fitting) : 0;
    for (std::size_t i = 0; i < fitting; ++i) {
        const Reading& r = all[i];
        const int top = list.y + 1 + round(step * static_cast<double>(i));
        const int height = list.y + 1 + round(step * static_cast<double>(i + 1)) - top;
        const int middle = top + (height - 1) / 2;
        if (r.heater && live_) {
            p_.box({list.x + 1, top, list.w - 2, height - 1}, {kSurfaceRaised, LV_OPA_COVER, std::nullopt, 0, 0, 7},
                   Command{Action::EditTarget, static_cast<int>(*r.heater)});
        }
        if (i + 1 < fitting) p_.box({list.x + 1, top + height - 1, list.w - 2, 1}, {kWhite, kSubtleBorder});
        p_.icon(list.x + 15, middle - 12, *r.icon, r.color, r.color == kWhite ? kMutedText : LV_OPA_COVER);
        const std::string value = degrees(r.temperature);
        const std::string suffix = target_suffix(r);
        const int suffix_x = list.right() - 51 - (suffix.empty() ? 0 : kBody.width(suffix));
        const int value_x = suffix_x - kValue.width(value);
        p_.text(list.x + 51, middle, r.name, kTitle, at_most(value_x - list.x - 51 - kGap));
        p_.text(value_x, middle - 1, value, kValue);
        if (!suffix.empty()) p_.text(suffix_x, middle + 1, suffix, kBody, muted());
        if (r.heater) p_.icon(list.right() - 39, middle - 12, icon_edit_24, kWhite, kMutedText);
    }

    graph(cards[1], all, fitting);

    std::vector<double> shares(preset_count(), 1.0);
    shares.push_back(1.5);
    std::vector<Rect> row = buttons(body_.x, presets_y, body_.w, 56, shares);
    const Rect cooldown = row.back();
    row.pop_back();
    preset_buttons(row);
    const bool heating = s_.extruder.target > 0 || s_.bed.target > 0;
    button(cooldown, {t_(Text::Cooldown), {Action::Cooldown}, &icon_snowflake_24, ButtonKind::Neutral,
                      live_ && heating && s_.job != JobState::Printing});
}

void Screen::graph(const Rect& r, const std::vector<Reading>& all, std::size_t count) {
    card(r);
    const Rect plot{r.x + 55, r.y + 15, r.w - 70, r.h - 55};

    double highest = 0;
    if (view_.temperatures != nullptr) {
        for (std::size_t i = 0; i < count; ++i) {
            for (float value : view_.temperatures->series(all[i].object)) highest = std::max<double>(highest, value);
        }
    }
    const int step = highest <= 300 ? 100 : 200;
    const int intervals = highest <= 300 ? 3 : 1 + static_cast<int>(highest / step);
    const double span = step * intervals;
    for (int i = 0; i <= intervals; ++i) {
        const int y = plot.bottom() - round(plot.h * static_cast<double>(i) / intervals);
        p_.box({plot.x, y, plot.w, 1}, {kWhite, kSubtleBorder});
        const std::string label = std::to_string(i * step);
        const int label_y = std::clamp(y, plot.y + 9, plot.bottom() - 9);
        p_.text(plot.x - 6, label_y, label, kSmall, {kWhite, kMutedText, Align::Right});
    }
    p_.text(plot.x, r.bottom() - 25, t_(Text::MinutesAgo), kSmall, muted());
    p_.text(plot.right(), r.bottom() - 25, t_(Text::NowLabel), kSmall, {kWhite, kMutedText, Align::Right});

    if (view_.temperatures == nullptr) return;
    // Drawn in reverse so the hotend ends up on top. The board sensors are left out, as in the mockup.
    for (std::size_t i = count; i-- > 0;) {
        if (all[i].color == kWhite) continue;
        const auto& values = view_.temperatures->series(all[i].object);
        const std::size_t stride = std::max<std::size_t>(1, 2 * TemperatureHistory::kSeconds / static_cast<std::size_t>(plot.w));
        std::vector<lv_point_precise_t> points;
        for (std::size_t age = 0; age < values.size(); age += stride) {
            const double value = values[values.size() - 1 - age];
            lv_point_precise_t point;
            point.x = plot.right() - 1 -
                      round((plot.w - 1) * static_cast<double>(age) / (TemperatureHistory::kSeconds - 1));
            point.y = plot.bottom() - round(plot.h * std::clamp(value / span, 0.0, 1.0));
            points.push_back(point);
        }
        p_.line(std::move(points), all[i].color, 2);
    }
}

void Screen::keypad(const Keypad& pad) {
    const bool bed = pad.heater == HeaterId::Bed;
    const Heater& heater = bed ? s_.bed : s_.extruder;
    const Rect info{body_.x, body_.y, body_.w - 372 - kGap, body_.h};
    const int x = info.x + kInset;
    const int room = info.w - 2 * kInset;
    card(info);
    p_.icon(x, info.y + 15, bed ? icon_heating_square_24 : icon_nozzle_heat_24, bed ? kSkyBlue : kOrange);
    p_.text(x + 34, info.y + 27, format(t_(Text::HeaterTarget), {{"heater", t_(bed ? Text::Bed : Text::Hotend)}}),
            kTitle, at_most(room - 34));
    // Until something is typed, the number is the target the heater has.
    const int value = pad.digits.empty() ? static_cast<int>(std::lround(heater.target)) : std::stoi(pad.digits);
    const int digits = p_.text(x, info.y + 83, std::to_string(value), kEntry);
    p_.text(x + digits, info.y + 95, "°C", kUnit, muted());

    const bool too_high = !pad.digits.empty() && heater.max_temperature && value > *heater.max_temperature;
    const auto reading = [&](int middle, Text label, double temperature, Color color) {
        p_.text(x, middle, t_(label), kTitle);
        p_.text(x + room, middle, degrees(temperature), kValue, {color, LV_OPA_COVER, Align::Right});
    };
    reading(info.y + 146, Text::CurrentTemperature, heater.temperature, kWhite);
    if (heater.max_temperature) {
        reading(info.y + 182, Text::TemperatureLimit, *heater.max_temperature, too_high ? kCautionText : kWhite);
    }
    if (too_high) {
        p_.text(x, info.y + 216, format(t_(Text::AboveLimit), {{"limit", std::to_string(std::lround(*heater.max_temperature))}}),
                kBody, colored(kCautionText, room));
    }
    const Action set = bed ? Action::SetBedTarget : Action::SetExtruderTarget;
    const int back_y = info.bottom() - kInset - 56;
    button({x, back_y - kGap - 56, room, 56}, {t_(Text::TurnOff), {set, 0}, nullptr, ButtonKind::Neutral, live_});
    button({x, back_y, room, 56}, {t_(Text::Back), {Action::Back}, &icon_back_24});

    const double row_step = (body_.h + kGap) / 4.0;
    for (int row = 0; row < 4; ++row) {
        const int top = body_.y + round(row_step * row);
        const int height = body_.y + round(row_step * (row + 1)) - kGap - top;
        const std::vector<Rect> keys = cells(info.right() + kGap, top, 372, height, {1, 1, 1});
        for (int column = 0; column < 3; ++column) {
            const Rect& key = keys[static_cast<std::size_t>(column)];
            if (row < 3) {
                digit(key, row * 3 + column + 1);
            } else if (column == 0) {
                button(key, {t_(Text::DeleteDigit), {Action::DeleteDigit}, nullptr, ButtonKind::Neutral,
                             !pad.digits.empty()});
            } else if (column == 1) {
                digit(key, 0);
            } else {
                button(key, {t_(Text::Set), {set, value}, nullptr, ButtonKind::Primary,
                             live_ && !pad.digits.empty() && !too_high});
            }
        }
    }
}

void Screen::digit(const Rect& r, int value) {
    button(r, {std::to_string(value), {Action::Digit, value}, nullptr, ButtonKind::Neutral, true, &kDigitKey});
}

} // namespace alabaster_screen::ui
