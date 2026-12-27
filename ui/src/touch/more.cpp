#include "touch/screen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace alabaster_screen::ui {

namespace {

// Alabaster's mesh colours: blue below the middle, red above it.
constexpr Color kMeshLow = kBlue;
constexpr Color kMeshMiddle = mix(kWhite, 92, kBlack);
constexpr Color kMeshHigh = kVermillion;
/** Millimetres from flat that take the full colour, unless the mesh spans more. */
constexpr double kFullColor = 0.11;

std::string offset(double value, bool short_form = false) {
    char text[16];
    std::snprintf(text, sizeof text, "%+.2f", value);
    std::string result = text;
    if (result.substr(1) == "0.00") result.erase(0, 1);
    if (short_form) result.erase(result.find('0'), 1);
    return result;
}

} // namespace

void Screen::stacked_button(const Rect& r, const ButtonSpec& spec, bool tile) {
    Painter::BoxStyle style{tile ? kSurfaceRaised : kSurfaceSoft, LV_OPA_COVER, kWhite, kSubtleBorder, 1, tile ? 8 : 4};
    const int middle = r.y + r.h / 2;
    p_.set_dimmed(!spec.enabled);
    p_.box(r, style, spec.command);
    p_.icon(r.x + (r.w - kIcon) / 2, middle - (tile ? 26 : 24), *spec.icon, tile ? kActionPrimary : kWhite);
    p_.text(r.x + r.w / 2, middle + (tile ? 15 : 13), spec.label, *spec.face, {kWhite, LV_OPA_COVER, Align::Center, r.w - 12});
    p_.set_dimmed(false);
}

void Screen::more() {
    struct Entry {
        Text label;
        const lv_image_dsc_t& icon;
        std::optional<Page> page; // none: not built yet
    };
    const Entry entries[] = {
        {Text::Outputs, icon_fan_24, Page::Outputs},
        {Text::Macros, icon_function_24, Page::Macros},
        {Text::BedMesh, icon_mesh_24, s_.mesh ? std::optional(Page::BedMesh) : std::nullopt},
        {Text::ZOffset, icon_probe_24, std::nullopt},
        {Text::BedScrews, icon_adjust_24, std::nullopt},
        {Text::InputShaper, icon_chart_bars_24, std::nullopt},
        {Text::Camera, icon_camera_24, std::nullopt},
        {Text::Console, icon_console_24, std::nullopt},
        {Text::Power, icon_power_24, std::nullopt},
        {Text::Network, icon_lan_24, std::nullopt},
        {Text::Updates, icon_system_update_24, std::nullopt},
        {Text::System, icon_machine_24, std::nullopt},
        {Text::Limits, icon_speed_24, std::nullopt},
        {Text::Notices, icon_bell_24, std::nullopt},
        {Text::History, icon_history_24, std::nullopt},
        {Text::Settings, icon_settings_24, Page::Settings},
    };
    const double step = (body_.h + kGap) / 4.0;
    int place = 0;
    for (const Entry& entry : entries) {
        const int row = place / 4;
        const int top = body_.y + round(step * row);
        const Rect r = cells(body_.x, top, body_.w, body_.y + round(step * (row + 1)) - kGap - top,
                             {1, 1, 1, 1})[static_cast<std::size_t>(place % 4)];
        stacked_button(r, {t_(entry.label), {Action::ShowPage, static_cast<int>(entry.page.value_or(Page::More))},
                           &entry.icon, ButtonKind::Neutral, entry.page.has_value()}, true);
        ++place;
    }
}

void Screen::mesh() {
    const Rect area = subpage(t_(Text::BedMesh));
    if (!s_.mesh) {
        card(area);
        return message(area, t_(Text::NoMesh));
    }
    const Rect plot{area.x, area.y, area.w - 230 - kGap, area.h};
    card(plot);
    const Rect side{plot.right() + kGap, area.y, 230, area.h};
    const Rect facts{side.x, side.y, side.w, side.h - 2 * (56 + kGap)};
    card(facts);

    double lowest = 0, highest = 0;
    bool first = true;
    for (const auto& row : s_.mesh->points) {
        for (double value : row) {
            lowest = first ? value : std::min(lowest, value);
            highest = first ? value : std::max(highest, value);
            first = false;
        }
    }
    const bool loaded = !first && !s_.mesh->profile.empty();
    if (loaded) {
        mesh_points({plot.x + kInset, plot.y + kInset, plot.w - 2 * kInset, plot.h - 2 * kInset});
        const double step = (facts.h - 50) / 4.0;
        const auto fact = [&](int row, Text label, const std::string& value) {
            const int middle = facts.y + round(step * (row + 1) + 4);
            p_.text(facts.x + kInset, middle, t_(label), kBody, muted());
            p_.text(facts.right() - kInset, middle, value, kTitle, {kWhite, LV_OPA_COVER, Align::Right});
        };
        p_.text(facts.x + kInset, facts.y + round(step + 4), s_.mesh->profile, kTitle, at_most(facts.w - 2 * kInset));
        char range[16];
        std::snprintf(range, sizeof range, "%.2f", highest - lowest);
        fact(1, Text::Range, range);
        fact(2, Text::Highest, offset(highest));
        fact(3, Text::Lowest, offset(lowest));
    } else {
        message(plot, t_(Text::NoMesh));
    }
    button({side.x, side.bottom() - 56 - kGap - 56, side.w, 56},
           {t_(Text::Profiles), {Action::ShowPage, static_cast<int>(Page::MeshProfiles)}, nullptr, ButtonKind::Neutral,
            !s_.mesh->profiles.empty()});
    button({side.x, side.bottom() - 56, side.w, 56},
           {t_(Text::Calibrate), {Action::CalibrateMesh}, nullptr, ButtonKind::Primary,
            live_ && !has_active_job(s_) && !moving()});
}

void Screen::mesh_points(const Rect& r) {
    constexpr int kBetween = 3;
    const auto& points = s_.mesh->points;
    double full = kFullColor;
    for (const auto& row : points) {
        for (double value : row) full = std::max(full, std::abs(value));
    }
    const double height = (r.h + kBetween) / static_cast<double>(points.size());
    for (std::size_t line = 0; line < points.size(); ++line) {
        // The back of the bed is at the top, as seen from in front of the printer.
        const auto& row = points[points.size() - 1 - line];
        const int top = r.y + round(height * static_cast<double>(line));
        const int bottom = r.y + round(height * static_cast<double>(line + 1)) - kBetween;
        const double width = (r.w + kBetween) / static_cast<double>(row.size());
        for (std::size_t column = 0; column < row.size(); ++column) {
            const double value = row[column];
            const int left = r.x + round(width * static_cast<double>(column));
            const Rect cell{left, top, r.x + round(width * static_cast<double>(column + 1)) - kBetween - left, bottom - top};
            const int strength = round(std::min(1.0, std::abs(value) / full) * 100);
            p_.box(cell, {mix(value < 0 ? kMeshLow : kMeshHigh, strength, kMeshMiddle), LV_OPA_COVER, std::nullopt, 0, 0, 2});
            std::string label = offset(value);
            if (kChip.width(label) > cell.w) label = offset(value, true);
            if (kChip.width(label) > cell.w || cell.h < 18) continue;
            p_.text(cell.x + cell.w / 2, cell.y + cell.h / 2, label, kChip, {kBlack, LV_OPA_COVER, Align::Center});
        }
    }
}

void Screen::mesh_profiles() {
    const Rect area = subpage(t_(Text::Profiles));
    if (!s_.mesh) return;
    const std::vector<std::string>& profiles = s_.mesh->profiles;
    // A new mesh changes the height under a print at once.
    const bool usable = live_ && !has_active_job(s_) && !moving();
    rows(area, "profiles", profiles.size() + 1, 60,
         [&](std::size_t i) {
             return usable ? std::optional(Command{Action::LoadMesh, i < profiles.size() ? static_cast<int>(i) : -1})
                           : std::nullopt;
         },
         [&](const Rect& r, std::size_t i) {
             const int middle = r.y + r.h / 2;
             const bool none = i == profiles.size();
             const Painter::TextStyle style = usable ? at_most(r.w - 80) : muted(r.w - 80);
             p_.text(r.x + kInset, middle, none ? t_(Text::WithoutMesh) : profiles[i], kTitle, style);
             if ((none ? std::string() : profiles[i]) == s_.mesh->profile) {
                 p_.icon(r.right() - 39, middle - 12, icon_check_24, kGreen);
             }
         });
}

} // namespace alabaster_screen::ui
