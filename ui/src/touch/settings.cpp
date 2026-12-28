#include "touch/screen.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace alabaster_screen::ui {

void Screen::settings() {
    constexpr int kControlRow = 76;
    constexpr int kSwitchRow = 60;
    constexpr int kHeadingRow = 40;
    constexpr int kControlHeight = 52;
    constexpr int kLanguageWidth = 240;
    constexpr int kPresetWidth = 170;
    constexpr int kTrashWidth = 56;

    const Rect area = subpage(t_(Text::Settings));
    p_.begin_scroll(area, "settings");
    int top = area.y;

    /** A heading and the card its rows go on. */
    const auto group = [&](const std::string& title, int height) {
        if (top > area.y) top += kGap;
        p_.text(area.x + 2, top + kHeadingRow / 2 - 2, title, kControl, muted(area.w));
        top += kHeadingRow;
        card({area.x, top, area.w, height});
    };
    const auto row = [&](int height, std::optional<Command> command = std::nullopt) {
        const Rect r{area.x, top, area.w, height};
        if (command) {
            p_.box({r.x + 1, r.y + 1, r.w - 2, r.h - 2}, {kSurfaceRaised, LV_OPA_COVER, std::nullopt, 0, 0, 7}, command);
        }
        top = r.bottom();
        return r;
    };
    const auto divider = [&] { p_.box({area.x + 1, top, area.w - 2, 1}, {kWhite, kSubtleBorder}); };
    const auto control = [&](const Rect& r, const std::string& label, int width) {
        p_.text(r.x + kInset, r.y + r.h / 2, label, kTitle, at_most(r.w - 2 * kInset - width - kGap));
        return Rect{r.right() - kInset - width, r.y + (r.h - kControlHeight) / 2, width, kControlHeight};
    };
    const auto choice = [&](Text label, const std::vector<std::string>& labels, std::size_t chosen, Action action) {
        segments(control(row(kControlRow), t_(label), 84 * static_cast<int>(labels.size())), labels, chosen, action);
    };
    const auto place = [](const auto& values, int value) {
        return static_cast<std::size_t>(std::find(values.begin(), values.end(), value) - values.begin());
    };
    const auto wait_choice = [&](Text label, const auto& values, int value, Action action) {
        std::vector<std::string> labels;
        for (int v : values) labels.push_back(v == 0 ? t_(Text::Off) : std::to_string(v));
        choice(label, labels, place(values, value), action);
    };

    group(t_(Text::General), 3 * kControlRow + kSwitchRow);
    const Rect language = control(row(kControlRow), t_(Text::Language), kLanguageWidth);
    button(language, {"", {Action::OpenLanguages}});
    p_.text(language.x + kInset, language.y + language.h / 2, t_(Text::LanguageName), kControl);
    p_.icon(language.right() - kInset - kIcon, language.y + (language.h - kIcon) / 2, icon_down_24, kWhite);
    divider();
    const Rect picture = control(row(kControlRow), t_(Text::Picture), kLanguageWidth);
    button(picture, {t_(Text::FlipScreen), {Action::FlipScreen}});
    divider();
    const Rect startup = row(kSwitchRow, Command{Action::ToggleStartupAnimation});
    p_.text(startup.x + kInset, startup.y + startup.h / 2, t_(Text::StartupAnimation), kTitle);
    toggle(startup.right() - 71, startup.y + startup.h / 2, view_.startup_animation);
    divider();
    wait_choice(Text::ClockAfter, kClockMinutes, view_.clock_minutes, Action::ChooseClockMinutes);

    group(t_(Text::ScreenUpdates), 2 * kControlRow);
    wait_choice(Text::UpdateCheckDays, kUpdateCheckDays, view_.update_check_days, Action::ChooseUpdateCheckDays);
    divider();
    p_.set_dimmed(view_.update_check_days == 0);
    wait_choice(Text::UpdateInstallMinutes, kUpdateInstallMinutes, view_.update_install_minutes,
                Action::ChooseUpdateInstallMinutes);
    p_.set_dimmed(false);

    group(t_(Text::Move), kSwitchRow);
    const Rect invert = row(kSwitchRow, Command{Action::ToggleInvertZ});
    p_.text(invert.x + kInset, invert.y + invert.h / 2, t_(Text::InvertZ), kTitle);
    toggle(invert.right() - 71, invert.y + invert.h / 2, view_.invert_z);

    group(t_(Text::Temperature), kSwitchRow);
    const Rect ask = row(kSwitchRow, Command{Action::ToggleConfirmTemperature});
    p_.text(ask.x + kInset, ask.y + ask.h / 2, t_(Text::ConfirmTemperature), kTitle, at_most(ask.w - kInset - 71 - kGap));
    toggle(ask.right() - 71, ask.y + ask.h / 2, view_.confirm_temperature);

    const std::vector<Preset>& presets = *view_.presets;
    group(t_(Text::MaterialPresets), static_cast<int>(presets.size()) * kControlRow + kSwitchRow);
    for (std::size_t i = 0; i < presets.size(); ++i) {
        if (i > 0) divider();
        const Rect both = control(row(kControlRow), presets[i].name, 2 * (kPresetWidth + kGap) + kTrashWidth);
        const auto temperature = [&](int x, HeaterId heater, Text label, const std::optional<int>& value) {
            button({x, both.y, kPresetWidth, both.h},
                   {value ? std::string(t_(label)) + " " + degrees(*value) : format(t_(Text::HeaterNotSet), {{"heater", t_(label)}}),
                    {Action::EditPreset, 2 * static_cast<int>(i) + static_cast<int>(heater)}});
        };
        temperature(both.x, HeaterId::Extruder, Text::Hotend, presets[i].extruder);
        temperature(both.x + kPresetWidth + kGap, HeaterId::Bed, Text::Bed, presets[i].bed);
        // The question it asks needs a connection, as every dialog does.
        button({both.right() - kTrashWidth, both.y, kTrashWidth, both.h},
               {"", {Action::DeletePreset, static_cast<int>(i)}, &icon_trash_24, ButtonKind::Neutral,
                live_ && can_delete_preset(presets)});
    }
    divider();
    const Rect add = row(kSwitchRow, Command{Action::AddPreset});
    p_.icon(add.x + kInset, add.y + (add.h - kIcon) / 2, icon_add_24, kWhite);
    p_.text(add.x + 51, add.y + add.h / 2, t_(Text::AddPreset), kTitle);

    const std::vector<Reading> lines = readings();
    group(t_(Text::TemperatureGraph), 2 * kControlRow + (1 + static_cast<int>(lines.size())) * kSwitchRow);
    std::vector<std::string> minutes, maximums;
    for (int value : kGraphMinutes) minutes.push_back(std::to_string(value));
    for (int value : kGraphMaximums) maximums.push_back(value == 0 ? t_(Text::GraphAuto) : degrees(value));
    choice(Text::GraphMinutes, minutes, place(kGraphMinutes, view_.graph.minutes), Action::ChooseGraphMinutes);
    divider();
    choice(Text::GraphMaximum, maximums, place(kGraphMaximums, view_.graph.maximum), Action::ChooseGraphMaximum);
    const auto line = [&](const lv_image_dsc_t& icon, Color color, const std::string& name, bool on, Command command) {
        divider();
        const Rect r = row(kSwitchRow, command);
        const int middle = r.y + r.h / 2;
        p_.icon(r.x + kInset, middle - kIcon / 2, icon, color, on ? std::uint8_t{LV_OPA_COVER} : kMutedText);
        p_.text(r.x + 51, middle, name, kTitle, at_most(r.w - 51 - 71 - kGap));
        toggle(r.right() - 71, middle, on);
    };
    line(icon_bolt_24, kWhite, t_(Text::HeaterPower), view_.graph.power, {Action::ToggleGraphPower});
    for (std::size_t i = 0; i < lines.size(); ++i) {
        line(*lines[i].icon, lines[i].color, lines[i].name, lines[i].drawn, {Action::ToggleGraphLine, static_cast<int>(i)});
    }

    group(t_(Text::BedMesh), kControlRow);
    mesh_views(control(row(kControlRow), t_(Text::MeshView), 2 * 84));

    if (view_.overlay == Overlay::Languages) {
        // Part of the page, so it stays under its button and a long list scrolls with it.
        p_.box({area.x, area.y, area.w, top - area.y}, {}, Command{Action::Back});
        const std::vector<Strings> all = languages();
        const Rect list{language.x, language.bottom() + 4, language.w, static_cast<int>(all.size()) * kControlHeight + 2};
        p_.box(list, {kSurfaceSoft, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 4});
        for (std::size_t i = 0; i < all.size(); ++i) {
            const Rect r{list.x + 1, list.y + 1 + static_cast<int>(i) * kControlHeight, list.w - 2, kControlHeight};
            p_.box(r, {kSurfaceSoft, LV_OPA_COVER, std::nullopt, 0, 0, 3}, Command{Action::ChooseLanguage, static_cast<int>(i)});
            p_.text(r.x + kInset, r.y + r.h / 2, all[i](Text::LanguageName), kControl, at_most(r.w - 2 * kInset - kIcon));
            if (std::string(all[i].code()) == t_.code()) {
                p_.icon(r.right() - kInset - kIcon, r.y + (r.h - kIcon) / 2, icon_check_24, kGreen);
            }
        }
    }
    p_.end_scroll();
}

} // namespace alabaster_screen::ui
