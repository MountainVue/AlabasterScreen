#include "touch/screen.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace alabaster_screen::ui {

void Screen::settings() {
    constexpr int kRow = 80;
    constexpr int kControlHeight = 52;
    const Rect area = subpage(t_(Text::Settings));
    const auto row = [&](int place, Text label, std::optional<Command> command = std::nullopt) {
        const Rect r{area.x, area.y + place * (kRow + kGap), area.w, kRow};
        card(r, command);
        p_.text(r.x + kInset, r.y + kRow / 2, t_(label), kTitle);
        return r;
    };
    const auto control = [&](const Rect& r, int width) {
        return Rect{r.right() - kInset - width, r.y + (kRow - kControlHeight) / 2, width, kControlHeight};
    };

    std::vector<std::string> names;
    std::size_t current = 0;
    for (const Strings& language : languages()) {
        if (std::string(language.code()) == t_.code()) current = names.size();
        names.push_back(language(Text::LanguageName));
    }
    segments(control(row(0, Text::Language), 160 * static_cast<int>(names.size())), names, current,
             Action::ChooseLanguage);

    const ButtonSpec flip{t_(Text::FlipScreen), {Action::FlipScreen}};
    button(control(row(1, Text::Picture), 160), flip);

    const Rect invert = row(2, Text::InvertZ, Command{Action::ToggleInvertZ});
    toggle(invert.right() - 71, invert.y + kRow / 2, view_.invert_z);

    const Rect presets = row(3, Text::MaterialPresets, Command{Action::ShowPage, static_cast<int>(Page::Presets)});
    p_.icon(presets.right() - 39, presets.y + (kRow - kIcon) / 2, icon_forward_24, kWhite, kMutedText);
}

void Screen::presets() {
    constexpr int kButton = 200;
    const Rect area = subpage(t_(Text::MaterialPresets));
    rows(area, "presets", view_.presets->size(), 84, [](std::size_t) { return std::nullopt; },
         [&](const Rect& r, std::size_t i) {
             const Preset& preset = view_.presets->at(i);
             const auto temperature = [&](int x, HeaterId heater, Text label, const std::optional<int>& value) {
                 button({x, r.y + 14, kButton, 56},
                        {std::string(t_(label)) + " " + (value ? degrees(*value) : "-"),
                         {Action::EditPreset, 2 * static_cast<int>(i) + static_cast<int>(heater)}});
             };
             const int bed_x = r.right() - kInset - kButton;
             const int extruder_x = bed_x - kGap - kButton;
             p_.text(r.x + kInset, r.y + r.h / 2, preset.name, kTitle, at_most(extruder_x - r.x - kInset - kGap));
             temperature(extruder_x, HeaterId::Extruder, Text::Hotend, preset.extruder);
             temperature(bed_x, HeaterId::Bed, Text::Bed, preset.bed);
         });
}

void Screen::graph_settings() {
    constexpr int kChoiceRow = 76;
    constexpr int kToggleRow = 60;
    const Rect area = subpage(t_(Text::TemperatureGraph));
    card(area);
    p_.begin_scroll({area.x + 1, area.y + 1, area.w - 2, area.h - 2}, "graph");
    int top = area.y + 1;
    const auto row = [&](int height, std::optional<Command> command = std::nullopt) {
        const Rect r{area.x, top, area.w, height};
        if (command) p_.box({r.x + 1, r.y, r.w - 2, r.h - 1}, {kSurfaceRaised, LV_OPA_COVER, std::nullopt, 0, 0, 7}, command);
        p_.box({r.x + 1, r.bottom() - 1, r.w - 2, 1}, {kWhite, kSubtleBorder});
        top = r.bottom();
        return r;
    };
    const auto choice = [&](Text label, const std::vector<std::string>& labels, std::size_t chosen, Action action) {
        const Rect r = row(kChoiceRow);
        const int width = 84 * static_cast<int>(labels.size());
        p_.text(r.x + kInset, r.y + r.h / 2, t_(label), kTitle, at_most(r.w - 2 * kInset - width - kGap));
        segments({r.right() - kInset - width, r.y + 12, width, 52}, labels, chosen, action);
    };
    const auto place = [](const auto& values, int value) {
        return static_cast<std::size_t>(std::find(values.begin(), values.end(), value) - values.begin());
    };

    std::vector<std::string> minutes, maximums;
    for (int value : kGraphMinutes) minutes.push_back(std::to_string(value));
    for (int value : kGraphMaximums) maximums.push_back(value == 0 ? t_(Text::GraphAuto) : degrees(value));
    choice(Text::GraphMinutes, minutes, place(kGraphMinutes, view_.graph.minutes), Action::ChooseGraphMinutes);
    choice(Text::GraphMaximum, maximums, place(kGraphMaximums, view_.graph.maximum), Action::ChooseGraphMaximum);

    const Rect power = row(kToggleRow, Command{Action::ToggleGraphPower});
    p_.icon(power.x + kInset, power.y + (power.h - kIcon) / 2, icon_bolt_24, kWhite);
    p_.text(power.x + 51, power.y + power.h / 2, t_(Text::HeaterPower), kTitle);
    toggle(power.right() - 71, power.y + power.h / 2, view_.graph.power);

    int line = 0;
    for (const Reading& reading : readings()) {
        const Rect r = row(kToggleRow, Command{Action::ToggleGraphLine, line++});
        p_.icon(r.x + kInset, r.y + (r.h - kIcon) / 2, *reading.icon, reading.color,
                reading.drawn ? std::uint8_t{LV_OPA_COVER} : kMutedText);
        p_.text(r.x + 51, r.y + r.h / 2, reading.name, kTitle, at_most(r.w - 51 - 71 - kGap));
        toggle(r.right() - 71, r.y + r.h / 2, reading.drawn);
    }
    p_.end_scroll();
}

} // namespace alabaster_screen::ui
