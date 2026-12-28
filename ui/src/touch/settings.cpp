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
    constexpr int kDropdownWidth = 240;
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
    const auto dropdown = [&](Text label, const std::string& chosen, Action open) {
        const Rect r = control(row(kControlRow), t_(label), kDropdownWidth);
        button(r, {"", {open}});
        p_.text(r.x + kInset, r.y + r.h / 2, chosen, kControl, at_most(r.w - 2 * kInset - kIcon - kGap));
        p_.icon(r.right() - kInset - kIcon, r.y + (r.h - kIcon) / 2, icon_down_24, kWhite);
        return r;
    };
    const Rect language = dropdown(Text::Language, t_(Text::LanguageName), Action::OpenLanguages);
    divider();
    std::vector<std::string> rotations;
    for (int value : kRotations) rotations.push_back(degrees(value));
    segments(control(row(kControlRow), t_(Text::ScreenRotation), 84 * static_cast<int>(rotations.size())), rotations,
             place(kRotations, view_.rotation), Action::ChooseRotation,
             std::vector<bool>(view_.rotation_fits.begin(), view_.rotation_fits.end()));
    divider();
    const Rect startup = row(kSwitchRow, Command{Action::ToggleStartupAnimation});
    p_.text(startup.x + kInset, startup.y + startup.h / 2, t_(Text::StartupAnimation), kTitle);
    toggle(startup.right() - 71, startup.y + startup.h / 2, view_.startup_animation);
    divider();
    wait_choice(Text::ClockAfter, kClockMinutes, view_.clock_minutes, Action::ChooseClockMinutes);

    const std::vector<std::string> views{t_(Text::ReadyCheck), t_(Text::QuickControls), t_(Text::RecentFiles)};
    const auto view = static_cast<std::size_t>(view_.home_view);
    group(t_(Text::Home), kControlRow);
    const Rect home_view = dropdown(Text::BetweenPrints, views[view], Action::OpenHomeViews);

    if (view_.home_view == HomeView::QuickControls) {
        const std::vector<QuickControl> all = all_quick_controls();
        const std::vector<QuickControl> shown = shown_quick_controls(all, view_.quick_controls);
        group(format(t_(Text::QuickControlsChosen), {{"count", std::to_string(shown.size())},
                                                     {"most", std::to_string(kMaxQuickControls)}}),
              static_cast<int>(all.size()) * kSwitchRow);
        for (std::size_t i = 0; i < all.size(); ++i) {
            if (i > 0) divider();
            const bool on = std::any_of(shown.begin(), shown.end(), [&](const QuickControl& c) { return c.id == all[i].id; });
            const bool usable = on || shown.size() < kMaxQuickControls;
            p_.set_dimmed(!usable);
            const Rect r = row(kSwitchRow, usable ? std::optional(Command{Action::ToggleQuickControl, static_cast<int>(i)})
                                                  : std::nullopt);
            const int middle = r.y + r.h / 2;
            p_.icon(r.x + kInset, middle - kIcon / 2, *icon(all[i]), kWhite);
            p_.text(r.x + 51, middle, label(all[i]), kTitle, at_most(r.w - 51 - 71 - kGap));
            toggle(r.right() - 71, middle, on);
            p_.set_dimmed(false);
        }
    }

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

    // Part of the page, so it stays under its button and a long list scrolls with it.
    const auto list = [&](const Rect& opener, const std::vector<std::string>& names, std::size_t chosen, Action choose) {
        p_.box({area.x, area.y, area.w, top - area.y}, {}, Command{Action::Back});
        const Rect box{opener.x, opener.bottom() + 4, opener.w, static_cast<int>(names.size()) * kControlHeight + 2};
        p_.box(box, {kSurfaceSoft, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 4});
        for (std::size_t i = 0; i < names.size(); ++i) {
            const Rect r{box.x + 1, box.y + 1 + static_cast<int>(i) * kControlHeight, box.w - 2, kControlHeight};
            p_.box(r, {kSurfaceSoft, LV_OPA_COVER, std::nullopt, 0, 0, 3}, Command{choose, static_cast<int>(i)});
            p_.text(r.x + kInset, r.y + r.h / 2, names[i], kControl, at_most(r.w - 2 * kInset - kIcon));
            if (i == chosen) p_.icon(r.right() - kInset - kIcon, r.y + (r.h - kIcon) / 2, icon_check_24, kGreen);
        }
    };
    if (view_.overlay == Overlay::HomeViews) list(home_view, views, view, Action::ChooseHomeView);
    if (view_.overlay == Overlay::Languages) {
        std::vector<std::string> names;
        std::size_t chosen = 0;
        for (const Strings& strings : languages()) {
            if (std::string(strings.code()) == t_.code()) chosen = names.size();
            names.push_back(strings(Text::LanguageName));
        }
        list(language, names, chosen, Action::ChooseLanguage);
    }
    p_.end_scroll();
}

} // namespace alabaster_screen::ui
