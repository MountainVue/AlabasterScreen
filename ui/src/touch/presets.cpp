#include "touch/screen.hpp"

#include <algorithm>

namespace alabaster_screen::ui {

namespace {

constexpr std::size_t kPresetButtons = 3;

bool is_empty(const Preset& preset) { return !preset.extruder && !preset.bed; }

} // namespace

std::size_t Screen::preset_count() const {
    return std::min(kPresetButtons, view_.presets ? view_.presets->size() : 0);
}

/** How many have a button of their own; when they do not all fit, the last button opens the rest. */
std::size_t Screen::direct_presets() const {
    return view_.presets->size() > kPresetButtons ? kPresetButtons - 1 : view_.presets->size();
}

bool Screen::can_preheat() const { return live_ && s_.job != JobState::Printing; }

void Screen::preset_buttons(const std::vector<Rect>& rects) {
    const auto& presets = *view_.presets;
    const std::size_t direct = direct_presets();
    for (std::size_t i = 0; i < std::min(direct, rects.size()); ++i) {
        const bool active = view_.active_preset == static_cast<int>(i);
        button(rects[i], {presets[i].name, {Action::Preset, static_cast<int>(i)}, nullptr,
                          active ? ButtonKind::Primary : ButtonKind::Neutral, can_preheat() && !is_empty(presets[i])});
    }
    if (direct == presets.size()) return;
    const bool active = view_.active_preset && static_cast<std::size_t>(*view_.active_preset) >= direct;
    button(rects[direct], {active ? presets[static_cast<std::size_t>(*view_.active_preset)].name : t_(Text::More),
                           {Action::OpenPresets}, &icon_up_24, active ? ButtonKind::Primary : ButtonKind::Neutral,
                           can_preheat()});
}

void Screen::cooldown_button(const Rect& r) {
    const bool heating = s_.extruder.target > 0 || s_.bed.target > 0;
    button(r, {t_(Text::Cooldown), {Action::Cooldown}, &icon_snowflake_24, ButtonKind::Neutral,
               can_preheat() && heating});
}

void Screen::preset_menu(const std::vector<Rect>& rects) {
    constexpr int kRow = 56;
    constexpr int kWidth = 340;
    const auto& presets = *view_.presets;
    const std::size_t direct = direct_presets();
    if (view_.overlay != Overlay::Presets || !can_preheat() || direct == presets.size()) return;

    p_.box(body_, {}, Command{Action::Back});
    const Rect& opener = rects[direct];
    const int rows_height = static_cast<int>(presets.size() - direct) * kRow;
    const int height = std::min(rows_height + 2, opener.y - 4 - body_.y);
    const Rect list{std::max(body_.x, opener.right() - kWidth), opener.y - 4 - height, kWidth, height};
    p_.box(list, {kSurfaceSoft, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 4});
    const Rect inside{list.x + 1, list.y + 1, list.w - 2, list.h - 2};
    p_.begin_scroll(inside, "presets");
    for (std::size_t i = direct; i < presets.size(); ++i) {
        const Rect r{inside.x, inside.y + static_cast<int>(i - direct) * kRow, inside.w, kRow};
        const bool active = view_.active_preset == static_cast<int>(i);
        const std::string temperatures = preset_temperatures(presets[i]);
        const int room = r.w - 2 * kInset - kControl.width(temperatures) - kGap;
        p_.set_dimmed(is_empty(presets[i]));
        p_.box(r, {kSurfaceSoft, LV_OPA_COVER, std::nullopt, 0, 0, 3}, Command{Action::Preset, static_cast<int>(i)});
        p_.text(r.x + kInset, r.y + kRow / 2, presets[i].name, kControl, colored(active ? kActionPrimary : kWhite, room));
        p_.text(r.right() - kInset, r.y + kRow / 2, temperatures, kControl, {kWhite, LV_OPA_COVER, Align::Right});
        p_.set_dimmed(false);
    }
    p_.end_scroll();
}

std::string Screen::preset_temperatures(const Preset& preset) const {
    const auto written = [](const std::optional<int>& value) { return value ? degrees(*value) : std::string("-"); };
    return written(preset.extruder) + " / " + written(preset.bed);
}

void Screen::preset_keyboard(const std::string& name) {
    constexpr int kFieldHeight = 52;
    constexpr std::size_t kFullRow = 11;
    constexpr std::size_t kLastRow = 3 * kFullRow;
    constexpr std::size_t kSpace = kNameKeys.size() - 1;

    const Rect area = subpage(t_(Text::AddPreset));
    const Rect field{area.x, area.y, area.w, kFieldHeight};
    card(field);
    const int middle = field.y + field.h / 2;
    const bool usable = can_name_preset(*view_.presets, name);
    if (name.empty()) {
        p_.text(field.x + kInset, middle, t_(Text::PresetName), kTitle, muted());
    } else {
        p_.text(field.x + kInset, middle, name, kValue);
        if (!usable) {
            p_.text(field.right() - kInset, middle, t_(Text::PresetExists), kTitle,
                    {kCautionText, LV_OPA_COVER, Align::Right});
        }
    }

    const int keys_y = field.bottom() + kGap;
    const double step = (area.bottom() + kGap - keys_y) / 5.0;
    const auto row = [&](int place, const std::vector<double>& shares) {
        const int top = keys_y + round(step * place);
        return cells(area.x, top, area.w, keys_y + round(step * (place + 1)) - kGap - top, shares);
    };
    const auto key = [&](const Rect& r, std::size_t place, const std::string& label) {
        button(r, {label, {Action::TypeKey, static_cast<int>(place)}, nullptr, ButtonKind::Neutral, true, &kHeading});
    };
    for (std::size_t i = 0; i < kLastRow; i += kFullRow) {
        const std::vector<Rect> keys = row(static_cast<int>(i / kFullRow), std::vector<double>(kFullRow, 1.0));
        for (std::size_t j = 0; j < kFullRow; ++j) key(keys[j], i + j, kNameKeys[i + j]);
    }
    std::vector<double> shares(kSpace - kLastRow, 1.0);
    shares.push_back(2.5);
    const std::vector<Rect> letters = row(3, shares);
    for (std::size_t i = kLastRow; i < kSpace; ++i) key(letters[i - kLastRow], i, kNameKeys[i]);
    button(letters.back(), {t_(Text::DeleteDigit), {Action::DeleteKey}, nullptr, ButtonKind::Neutral, !name.empty()});
    const std::vector<Rect> last = row(4, {2, 1});
    button(last[0], {t_(Text::SpaceKey), {Action::TypeKey, static_cast<int>(kSpace)}});
    button(last[1], {t_(Text::SavePreset), {Action::SavePreset}, nullptr, ButtonKind::Primary, usable});
}

} // namespace alabaster_screen::ui
