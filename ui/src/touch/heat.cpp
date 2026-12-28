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

    graph(cards[1], all, live_ ? std::optional(Command{Action::ShowPage, static_cast<int>(Page::GraphFullscreen)}) : std::nullopt);

    std::vector<double> shares(preset_count(), 1.0);
    shares.push_back(1.5);
    std::vector<Rect> row = buttons(body_.x, presets_y, body_.w, 56, shares);
    const Rect cooldown = row.back();
    row.pop_back();
    preset_buttons(row);
    cooldown_button(cooldown);
    preset_menu(row);
}

int Screen::graph_top(const std::vector<Reading>& all, std::size_t seconds) const {
    if (view_.graph.maximum > 0) return view_.graph.maximum;
    double highest = 0;
    for (const Reading& reading : all) {
        if (!reading.drawn) continue;
        // The target too, so the scale does not jump on the way there.
        highest = std::max(highest, reading.target.value_or(0));
        if (view_.temperatures == nullptr) continue;
        const auto& values = view_.temperatures->series(reading.object);
        for (std::size_t i = values.size() - std::min(values.size(), seconds); i < values.size(); ++i) {
            highest = std::max<double>(highest, values[i]);
        }
    }
    // Room above, or a heater that hovers around a round number would keep changing the scale.
    constexpr double kRoom = 10;
    for (int top : {100, 150, 200, 250, 300}) {
        if (highest + kRoom <= top) return top;
    }
    return static_cast<int>(std::ceil((highest + kRoom) / 100)) * 100;
}

void Screen::graph_fullscreen() {
    const std::vector<Reading> all = readings();
    const Rect bar = fullscreen_bar();
    const int middle = bar.y + bar.h / 2;
    int x = bar.x;
    for (const Reading& r : all) {
        if (!r.drawn) continue;
        const std::string value = degrees(r.temperature);
        const std::string suffix = target_suffix(r);
        const int value_x = x + kIcon + 6;
        const int suffix_x = value_x + kValue.width(value);
        const int right = suffix_x + (suffix.empty() ? 0 : kBody.width(suffix));
        if (right > bar.right()) break;
        p_.icon(x, middle - kIcon / 2, *r.icon, r.color);
        p_.text(value_x, middle - 1, value, kValue);
        if (!suffix.empty()) p_.text(suffix_x, middle + 1, suffix, kBody);
        x = right + 20;
    }
    graph(fullscreen_body(), all);
}

void Screen::graph(const Rect& r, const std::vector<Reading>& all, std::optional<Command> command) {
    card(r, command);
    const bool power = view_.graph.power;
    const Rect plot{r.x + 55, r.y + 15, r.w - (power ? 110 : 70), r.h - 55};
    const auto seconds = static_cast<std::size_t>(view_.graph.minutes) * 60;
    const int top = graph_top(all, seconds);
    const int step = top <= 100 ? 25 : top <= 250 ? 50 : 100;
    const int intervals = top % step == 0 ? top / step : 2;
    const auto height = [&](double share) { return plot.bottom() - round(plot.h * std::clamp(share, 0.0, 1.0)); };
    const auto label_middle = [&](int y) { return std::clamp(y, plot.y + 9, plot.bottom() - 9); };
    for (int i = 0; i <= intervals; ++i) {
        const int y = height(static_cast<double>(i) / intervals);
        p_.box({plot.x, y, plot.w, 1}, {kWhite, kSubtleBorder});
        p_.text(plot.x - 6, label_middle(y), std::to_string(i * top / intervals), kSmall, {kWhite, kMutedText, Align::Right});
    }
    if (power) {
        for (int percent : {0, 50, 100}) {
            p_.text(plot.right() + 6, label_middle(height(percent / 100.0)), std::to_string(percent) + "%", kSmall, muted());
        }
    }
    const int below = r.bottom() - 25;
    p_.text(plot.x, below, format(t_(Text::MinutesAgo), {{"minutes", std::to_string(view_.graph.minutes)}}), kSmall, muted());
    p_.text(plot.right(), below, t_(Text::NowLabel), kSmall, {kWhite, kMutedText, Align::Right});

    if (view_.temperatures == nullptr) return;
    const std::size_t stride = std::max<std::size_t>(1, 2 * seconds / static_cast<std::size_t>(plot.w));
    // Each point is the mean of the readings it stands for, which calms the jumps of the power.
    const auto draw = [&](const std::deque<float>& values, double full, Color color, int width) {
        std::vector<Painter::Point> points;
        const std::size_t known = std::min(values.size(), seconds);
        for (std::size_t age = 0; age < known; age += stride) {
            const std::size_t count = std::min(stride, known - age);
            double sum = 0;
            for (std::size_t i = 0; i < count; ++i) sum += values[values.size() - 1 - age - i];
            const double share = std::clamp(sum / static_cast<double>(count) / full, 0.0, 1.0);
            points.push_back({plot.right() - 1 - (plot.w - 1) * static_cast<double>(age) / static_cast<double>(seconds - 1),
                              plot.bottom() - plot.h * share});
        }
        if (points.size() > 1) p_.line(points, color, width);
    };
    // Drawn in reverse so the hotend ends up on top, and the power below every temperature.
    for (auto reading = all.rbegin(); power && reading != all.rend(); ++reading) {
        if (reading->drawn) draw(view_.temperatures->power(reading->object), 1, mix(reading->color, 50, kSurfaceRaised), 1);
    }
    for (auto reading = all.rbegin(); reading != all.rend(); ++reading) {
        if (reading->drawn) draw(view_.temperatures->series(reading->object), top, reading->color, 2);
    }
}

void Screen::keypad(const Keypad& pad) {
    const bool bed = pad.heater == HeaterId::Bed;
    const Heater& heater = bed ? s_.bed : s_.extruder;
    const Preset* preset = pad.preset ? &view_.presets->at(*pad.preset) : nullptr;
    const std::string name = t_(bed ? Text::Bed : Text::Hotend);
    const Rect info{body_.x, body_.y, body_.w - 372 - kGap, body_.h};
    const int x = info.x + kInset;
    const int room = info.w - 2 * kInset;
    card(info);
    p_.icon(x, info.y + 15, bed ? icon_heating_square_24 : icon_nozzle_heat_24, bed ? kSkyBlue : kOrange);
    p_.text(x + 34, info.y + 27, preset ? preset->name + ", " + name : format(t_(Text::HeaterTarget), {{"heater", name}}), kTitle, at_most(room - 34));
    // Until something is typed, the number is the one in use. A preset may leave the heater alone, and has none.
    const std::optional<int> current = !preset ? std::optional(static_cast<int>(std::lround(heater.target)))
                                       : bed   ? preset->bed
                                               : preset->extruder;
    const std::optional<int> shown = pad.digits.empty() ? current : std::stoi(pad.digits);
    const int value = shown.value_or(0);
    int end = x;
    if (!preset) {
        const long degrees_now = bed ? std::lround(heater.temperature) : reached_degrees(heater);
        end += p_.text(x, info.y + 90, std::to_string(degrees_now) + "/", kHero, muted());
    }
    if (shown) {
        end += p_.text(end, info.y + 83, std::to_string(value), kEntry);
        p_.text(end, info.y + 95, "°C", kUnit, muted());
    } else {
        p_.text(end, info.y + 90, "-", kHero, muted());
    }

    const bool too_high = !pad.digits.empty() && heater.max_temperature && value > *heater.max_temperature;
    if (heater.max_temperature) {
        p_.text(x, info.y + 140,
                format(t_(too_high ? Text::AboveLimit : Text::TemperatureLimit),
                       {{"limit", std::to_string(std::lround(*heater.max_temperature))}}),
                kBody, colored(too_high ? kCautionText : kWhite, room));
    }
    if (preset) {
        const std::string detail = t_(Text::NoTemperatureDetail);
        p_.paragraph(x, info.y + 172, room, kBodyLine, 3, detail, kBody, muted());
    }
    const Action set = preset ? Action::SetPresetTarget : bed ? Action::SetBedTarget : Action::SetExtruderTarget;
    const auto usable = [&](int target) {
        return preset || (live_ && can_set_targets(s_, targets_of({set, target}, *view_.presets)));
    };
    const int back_y = info.bottom() - kInset - 56;
    button({x, back_y - kGap - 56, room, 56}, {t_(preset ? Text::NoTemperature : Text::TurnOff), {set, preset ? -1 : 0}, nullptr, ButtonKind::Neutral, usable(0)});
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
                             usable(value) && !pad.digits.empty() && !too_high});
            }
        }
    }
}

void Screen::digit(const Rect& r, int value) {
    button(r, {std::to_string(value), {Action::Digit, value}, nullptr, ButtonKind::Neutral, true, &kDigitKey});
}

} // namespace alabaster_screen::ui
