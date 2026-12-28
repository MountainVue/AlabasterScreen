#include "touch/screen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace alabaster_screen::ui {

namespace {

std::string offset(double value, bool short_form = false) {
    char text[16];
    std::snprintf(text, sizeof text, "%+.2f", value);
    std::string result = text;
    if (result.substr(1) == "0.00") result.erase(0, 1);
    if (short_form) result.erase(result.find('0'), 1);
    return result;
}

std::string millimetres(double value) {
    char text[16];
    std::snprintf(text, sizeof text, "%.2f", value);
    return text;
}

std::pair<double, double> extremes(const std::vector<std::vector<double>>& points) {
    double lowest = points.front().front(), highest = lowest;
    for (const auto& row : points) {
        const auto [low, high] = std::minmax_element(row.begin(), row.end());
        lowest = std::min(lowest, *low);
        highest = std::max(highest, *high);
    }
    return {lowest, highest};
}

} // namespace

void Screen::stacked_button(const Rect& r, const ButtonSpec& spec, bool tile) {
    const bool primary = spec.kind == ButtonKind::Primary;
    const Color ink = primary ? kBlack : kWhite;
    Painter::BoxStyle style{tile ? kSurfaceRaised : kSurfaceSoft, LV_OPA_COVER, kWhite, kSubtleBorder, 1, tile ? 8 : 4};
    if (primary) style = {kActionPrimary, LV_OPA_COVER, std::nullopt, 0, 0, 4};
    const int middle = r.y + r.h / 2;
    p_.set_dimmed(!spec.enabled);
    p_.box(r, style, spec.command);
    p_.icon(r.x + (r.w - kIcon) / 2, middle - (tile ? 26 : 24), *spec.icon, tile ? kActionPrimary : ink);
    p_.text(r.x + r.w / 2, middle + (tile ? 15 : 13), spec.label, *spec.face, {ink, LV_OPA_COVER, Align::Center, r.w - 12});
    p_.set_dimmed(false);
}

void Screen::more() {
    struct Entry {
        Text label;
        const lv_image_dsc_t& icon;
        std::optional<Page> page; // none: this printer does not have it
    };
    const Entry entries[] = {
        {Text::Files, icon_folder_24, Page::Files},
        {Text::Outputs, icon_fan_24, Page::Outputs},
        {Text::Macros, icon_function_24, Page::Macros},
        {Text::Camera, icon_camera_24, view_.camera ? std::optional(Page::Camera) : std::nullopt},
        {Text::ZOffset, icon_probe_24,
         s_.z_calibration.command.empty() ? std::nullopt : std::optional(Page::ZOffset)},
        {Text::BedScrews, icon_adjust_24,
         s_.screw_tilt || s_.screw_round ? std::optional(Page::BedScrews) : std::nullopt},
        {Text::InputShaper, icon_chart_bars_24,
         s_.shaper.present || s_.shaper.can_measure ? std::optional(Page::InputShaper) : std::nullopt},
        {Text::Console, icon_console_24, Page::Console},
        {Text::Power, icon_power_24,
         view_.power_devices && !view_.power_devices->empty() ? std::optional(Page::Power) : std::nullopt},
        {Text::Network, icon_lan_24, Page::Network},
        {Text::Updates, icon_system_update_24, Page::Updates},
        {Text::System, icon_machine_24, Page::System},
        {Text::Limits, icon_speed_24, Page::Limits},
        {Text::Notices, icon_bell_24, Page::Notices},
        {Text::History, icon_history_24, Page::History},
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
        if (entry.label == Text::Notices) notice_count(r);
        ++place;
    }
}

void Screen::notice_count(const Rect& tile) {
    if (!view_.notices || view_.notices->empty()) return;
    const bool warning = std::any_of(view_.notices->begin(), view_.notices->end(), [](const Notice& n) { return n.is_warning(); });
    const std::string count = std::to_string(view_.notices->size());
    constexpr int kHeight = 26;
    const int width = std::max(kHeight, kControl.width(count) + 14);
    const Rect badge{tile.right() - 8 - width, tile.y + 8, width, kHeight};
    p_.box(badge, {warning ? kOrange : kActionPrimary, LV_OPA_COVER, std::nullopt, 0, 0, kHeight / 2});
    p_.text(badge.x + width / 2, badge.y + kHeight / 2, count, kControl, {kBlack, LV_OPA_COVER, Align::Center});
}

void Screen::mesh() {
    p_.text(body_.x + 4, body_.y + 22, t_(Text::BedMesh), kTitle);
    const Rect area = below_title();
    if (!s_.mesh) {
        card(area);
        return message(area, t_(Text::NoMesh));
    }
    const Rect plot{area.x, area.y, area.w - 230 - kGap, area.h};
    const bool loaded = mesh_loaded();
    card(plot, loaded && live_ ? std::optional(Command{Action::ShowPage, static_cast<int>(Page::MeshFullscreen)})
                               : std::nullopt);
    const Rect side{plot.right() + kGap, area.y, 230, area.h};
    const bool homed = all_homed(s_);
    const int calibrate_y = side.bottom() - 56;
    const int profiles_y = calibrate_y - (homed ? 1 : 2) * (56 + kGap);
    const Rect facts{side.x, side.y, side.w, profiles_y - kGap - side.y};
    card(facts);

    if (loaded) {
        mesh_views({side.x, body_.y, side.w, 44});
        mesh_plot(plot);
        const auto [lowest, highest] = extremes(s_.mesh->points);
        const double step = (facts.h - 50) / 4.0;
        const auto fact = [&](int row, Text label, const std::string& value) {
            const int middle = facts.y + round(step * (row + 1) + 4);
            p_.text(facts.x + kInset, middle, t_(label), kBody, muted());
            p_.text(facts.right() - kInset, middle, value, kTitle, {kWhite, LV_OPA_COVER, Align::Right});
        };
        p_.text(facts.x + kInset, facts.y + round(step + 4), s_.mesh->profile, kTitle, at_most(facts.w - 2 * kInset));
        fact(1, Text::Range, millimetres(highest - lowest));
        fact(2, Text::Highest, offset(highest));
        fact(3, Text::Lowest, offset(lowest));
    } else {
        message(plot, t_(Text::NoMesh));
    }
    button({side.x, profiles_y, side.w, 56},
           {t_(Text::Profiles), {Action::ShowPage, static_cast<int>(Page::MeshProfiles)}, nullptr, ButtonKind::Neutral,
            !s_.mesh->profiles.empty()});
    if (!homed) button({side.x, calibrate_y - kGap - 56, side.w, 56}, home_all());
    button({side.x, calibrate_y, side.w, 56},
           {t_(Text::Calibrate), {Action::CalibrateMesh}, nullptr, ButtonKind::Primary, may_calibrate()});
}

bool Screen::mesh_loaded() const { return s_.mesh && !s_.mesh->profile.empty() && !s_.mesh->points.empty(); }

void Screen::mesh_fullscreen() {
    const Rect bar = fullscreen_bar();
    constexpr int kViews = 140;
    const Rect views{bar.right() - kViews, bar.y, kViews, bar.h};
    mesh_views(views);

    const auto [lowest, highest] = extremes(s_.mesh->points);
    const std::string range = std::string(t_(Text::Range)) + " " + millimetres(highest - lowest);
    const int range_x = views.x - 16 - kBody.width(range);
    p_.text(range_x, 26, range, kBody, muted());
    p_.text(bar.x, 26, s_.mesh->profile, kTitle, at_most(range_x - 16 - bar.x));

    const Rect plot = fullscreen_body();
    card(plot);
    mesh_plot(plot);
}

void Screen::mesh_views(const Rect& r) { segments(r, {"2D", "3D"}, view_.mesh_3d ? 1 : 0, Action::ChooseMeshView); }

void Screen::mesh_plot(const Rect& plot) {
    const Rect inside{plot.x + 4, plot.y + 4, plot.w - 8, plot.h - 8};
    const MeshPicture* picture = view_.mesh_3d ? pictures_.mesh(inside.w, inside.h) : nullptr;
    if (picture == nullptr) {
        return mesh_points({plot.x + kInset, plot.y + kInset, plot.w - 2 * kInset, plot.h - 2 * kInset});
    }
    p_.picture(inside.x, inside.y, picture->image);
    for (const MeshLabel& label : picture->labels) {
        p_.text(inside.x + label.x, inside.y + label.middle, label.text, kSmall, {kWhite, kMutedText, label.align});
    }
}

void Screen::mesh_points(const Rect& r) {
    constexpr int kBetween = 3;
    const auto& points = s_.mesh->points;
    const double full = full_color_height(points);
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
            p_.box(cell, {mesh_color(value, full), LV_OPA_COVER, std::nullopt, 0, 0, 2});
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
