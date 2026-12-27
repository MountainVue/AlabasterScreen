#include "touch/screen.hpp"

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

} // namespace alabaster_screen::ui
