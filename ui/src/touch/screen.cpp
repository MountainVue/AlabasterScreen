#include "touch/screen.hpp"

#include "alabaster_screen/script.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace alabaster_screen::ui {

void Screen::draw() {
    const bool halted =
        view_.availability == Availability::KlipperShutdown || view_.availability == Availability::KlipperError;
    const bool known = s_.job != JobState::Unknown;
    if (view_.page == Page::Clock && live_ && known) {
        clock();
        return notice();
    }
    // Without the header nothing would say that the readings are old, so the full screen is for current ones.
    const bool full_mesh = view_.page == Page::MeshFullscreen && mesh_loaded();
    const bool full_graph = view_.page == Page::GraphFullscreen;
    if ((full_mesh || full_graph) && live_ && known) {
        full_mesh ? mesh_fullscreen() : graph_fullscreen();
        dialog();
        return notice();
    }
    rail();
    header(known);
    const bool alone = works_without_klipper(view_.page);
    if (halted && !alone) {
        fault();
    } else if (!known && !alone) {
        connecting();
    } else {
        page();
        if (live_ || alone) dialog();
    }
    notice();
}

bool Screen::reached() const {
    return view_.availability != Availability::MoonrakerConnecting &&
           view_.availability != Availability::MoonrakerReconnecting;
}

void Screen::page() {
    if (view_.keypad) return keypad(*view_.keypad);
    if (view_.preset_name) return preset_keyboard(*view_.preset_name);
    if (view_.typing) return keyboard(*view_.typing);
    switch (view_.page) {
    case Page::Home:
    case Page::Clock: return has_active_job(s_) ? job() : idle();
    case Page::Heat:
    case Page::GraphFullscreen: return heat();
    case Page::Move: return move();
    case Page::Filament: return filament();
    case Page::Files: return files();
    case Page::Camera: return camera();
    case Page::More: return more();
    case Page::Tune: return tune();
    case Page::Spools: return spools();
    case Page::FileDetails: return file_details();
    case Page::Folders: return folders();
    case Page::Outputs: return outputs();
    case Page::Macros: return macros();
    case Page::BedMesh:
    case Page::MeshFullscreen: return mesh();
    case Page::MeshProfiles: return mesh_profiles();
    case Page::Settings: return settings();
    case Page::ZOffset: return z_offset();
    case Page::Updates: return updates();
    case Page::System: return system();
    case Page::Power: return power();
    case Page::Console: return console();
    case Page::Network: return network();
    case Page::BedScrews: return bed_screws();
    case Page::BedScrewsPaper: return bed_screws_paper();
    case Page::InputShaper: return input_shaper();
    case Page::ShaperAxis: return shaper_axis();
    case Page::Limits: return limits();
    case Page::Notices: return notices();
    case Page::NoticeDetails: return notice_details();
    case Page::History: return history();
    case Page::PastPrint: return past_print();
    }
}

void Screen::card(const Rect& r, std::optional<Command> command) {
    p_.box(r, {kSurfaceRaised, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 8}, command);
}

void Screen::button(const Rect& r, const ButtonSpec& spec) {
    Painter::BoxStyle style;
    style.radius = 4;
    Color ink = kWhite;
    switch (spec.kind) {
    case ButtonKind::Neutral:
        style.fill = kSurfaceSoft;
        style.border = kWhite;
        style.border_opacity = kSubtleBorder;
        break;
    case ButtonKind::Primary:
        style.fill = kActionPrimary;
        ink = kActionOnPrimary;
        break;
    case ButtonKind::Danger:
        style.border = kDangerBorder;
        ink = kDangerText;
        break;
    case ButtonKind::Critical: style.fill = kDangerStrong; break;
    }
    const bool pending = std::find(view_.pending.begin(), view_.pending.end(), spec.command) != view_.pending.end();
    const bool enabled = spec.enabled && !pending;
    p_.set_dimmed(!enabled);
    p_.box(r, style, spec.command);
    const int middle = r.y + r.h / 2;
    const int icon_width = spec.icon ? kIcon + 9 : 0;
    const int room = r.w - 12 - icon_width;
    const int label = std::min(room, spec.face->width(spec.label));
    int x = r.x + (r.w - (spec.label.empty() ? kIcon : icon_width) - label) / 2;
    if (spec.icon) {
        p_.icon(x, middle - kIcon / 2, *spec.icon, ink);
        x += icon_width;
    }
    p_.text(x, middle, spec.label, *spec.face, colored(ink, room));
    p_.set_dimmed(false);
}

void Screen::toggle(int x, int middle, bool on) {
    const Rect track{x, middle - 16, 56, 32};
    p_.box(track, {on ? kActionPrimary : kSurfaceCanvas, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 16});
    p_.box({track.x + (on ? 29 : 5), track.y + 5, 22, 22},
           {on ? kBlack : kWhite, on ? std::uint8_t{LV_OPA_COVER} : kMutedText, std::nullopt, 0, 0, 11});
}

int Screen::natural_width(const ButtonSpec& spec) {
    return 30 + (spec.icon ? kIcon + 9 : 0) + spec.face->width(spec.label);
}

Rect Screen::subpage(const std::string& title) {
    const ButtonSpec back{t_(Text::Back), {Action::Back}, &icon_back_24};
    const Rect r{body_.x, body_.y, natural_width(back), 44};
    button(r, back);
    p_.text(r.right() + 16, body_.y + 22, title, kTitle);
    return below_title();
}

ButtonSpec Screen::home_all() const {
    return {t_(Text::HomeAll), {Action::HomeAxes, static_cast<int>(HomeAxes::All)}, &icon_home_24, ButtonKind::Primary, is_idle()};
}

void Screen::calibration_button(const Rect& r, const ButtonSpec& spec) {
    if (all_homed(s_)) return button(r, spec);
    const std::vector<Rect> places = buttons(r.x, r.y, r.w, r.h, {1, 1});
    button(places[0], home_all());
    button(places[1], spec);
}

void Screen::rows(const Rect& area, const std::string& key, std::size_t count, int row_height,
                  const std::function<std::optional<Command>(std::size_t)>& command,
                  const std::function<void(const Rect&, std::size_t)>& row) {
    card(area);
    const Rect inside{area.x + 1, area.y + 1, area.w - 2, area.h - 2};
    p_.begin_scroll(inside, key);
    for (std::size_t i = 0; i < count; ++i) {
        const Rect r{area.x, inside.y + static_cast<int>(i) * row_height, area.w, row_height};
        p_.box({inside.x, r.y, inside.w, row_height - 1}, {kSurfaceRaised, LV_OPA_COVER, std::nullopt, 0, 0, 7}, command(i));
        p_.box({inside.x, r.bottom() - 1, inside.w, 1}, {kWhite, kSubtleBorder});
        row(r, i);
    }
    p_.end_scroll();
}

void Screen::message(const Rect& r, const std::string& text) {
    p_.text(r.x + r.w / 2, r.y + r.h / 2, text, kBody, {kWhite, kMutedText, Align::Center, r.w - 40});
}

void Screen::paragraphs(const Rect& r, const std::vector<std::string>& texts) {
    constexpr int kLine = 21;
    constexpr int kBetween = 11;
    constexpr int kMostLines = 6;
    const int room = r.w - 2 * kInset;
    int height = -kBetween;
    for (const std::string& text : texts) height += std::min(kMostLines, Painter::count_lines(text, kBody, room)) * kLine + kBetween;
    int top = r.y + (r.h - height) / 2;
    for (const std::string& text : texts) {
        const int lines = std::min(kMostLines, Painter::count_lines(text, kBody, room));
        p_.paragraph(r.x + kInset, top + kLine / 2, room, kLine, lines, text, kBody, {});
        top += lines * kLine + kBetween;
    }
}

std::vector<Reading> Screen::readings() const {
    std::vector<Reading> result;
    if (s_.extruder.present) {
        result.push_back({"extruder", t_(Text::Hotend), &icon_nozzle_heat_20, &icon_nozzle_heat_24, kOrange,
                          static_cast<double>(reached_degrees(s_.extruder)), s_.extruder.target, HeaterId::Extruder});
    }
    if (s_.bed.present) {
        result.push_back({"heater_bed", t_(Text::Bed), &icon_heating_square_20, &icon_heating_square_24, kSkyBlue,
                          s_.bed.temperature, s_.bed.target, HeaterId::Bed});
    }
    const Sensor* primary = primary_sensor(s_);
    // Lines beside the usual three need colours of their own to be told apart.
    constexpr Color kExtra[] = {kGreen, kYellow, kVermillion, kBlue};
    std::size_t extra = 0;
    auto add = [&](const Sensor& sensor) {
        const bool board = &sensor != primary;
        const Color own = board ? kExtra[extra++ % std::size(kExtra)] : kPurple;
        const Color color = board && !is_drawn(s_, view_.graph.show, sensor.object) ? kWhite : own;
        result.push_back({sensor.object, sensor.name, board ? &icon_processor_20 : &icon_thermometer_half_20,
                          board ? &icon_processor_24 : &icon_thermometer_half_24, color, sensor.temperature,
                          std::nullopt, std::nullopt});
    };
    if (primary != nullptr) add(*primary);
    for (const Sensor& sensor : s_.sensors) {
        if (&sensor != primary) add(sensor);
    }
    for (Reading& reading : result) reading.drawn = is_drawn(s_, view_.graph.show, reading.object);
    return result;
}

std::string Screen::target_suffix(const Reading& r) const {
    if (!r.target) return {};
    if (*r.target > 0) return " / " + degrees(*r.target);
    std::string off = t_(Text::Off);
    if (!off.empty() && off[0] >= 'A' && off[0] <= 'Z') off[0] = static_cast<char>(off[0] - 'A' + 'a');
    // It follows the reading on its right in every language, so the slash is on the left also where that is the end.
    return is_right_to_left(t_.code()) ? off + " / " : " / " + off;
}

void Screen::tile(const Rect& r, const icon_t& icon, Color color, std::uint8_t opacity, const std::string& label,
          const std::string& value, const std::string& suffix, std::optional<Command> command) {
    card(r, live_ ? command : std::nullopt);
    const int middle = r.y + r.h / 2;
    const int room = r.w - 26;
    p_.icon(r.x + 13, middle - 25, icon, color, opacity);
    p_.text(r.x + 40, middle - 15, label, kSmall, muted(room - 27));
    const int width = p_.text(r.x + 13, middle + 13, value, kValue);
    if (!suffix.empty() && width + kBody.width(suffix) <= room) {
        p_.text(r.x + 13 + width, middle + 15, suffix, kBody, muted());
    }
}

void Screen::tile(const Rect& r, const Reading& reading) {
    const Command command = reading.heater ? Command{Action::EditTarget, static_cast<int>(*reading.heater)}
                                           : Command{Action::ShowPage, static_cast<int>(Page::Heat)};
    tile(r, *reading.small_icon, reading.color, LV_OPA_COVER, reading.name, degrees(reading.temperature),
         target_suffix(reading), command);
}

void Screen::rail() {
    struct Entry {
        Page page;
        Text label;
        const icon_t& icon;
    };
    std::vector<Entry> entries{
        {Page::Home, Text::Home, icon_overview_24},     {Page::Heat, Text::Heat, icon_temperature_24},
        {Page::Move, Text::Move, icon_move_24},         {Page::Filament, Text::Filament, icon_spool_24},
    };
    if (s_.mesh) entries.push_back({Page::BedMesh, Text::Mesh, icon_mesh_24});
    entries.push_back({Page::More, Text::More, icon_more_24});
    p_.box({0, 0, kRail, height_}, {kSurfaceRaised});
    p_.box({kRail - 1, 0, 1, height_}, {kWhite, kSubtleBorder});
    const double step = (height_ - 12 + 2) / static_cast<double>(entries.size());
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const Entry& entry = entries[i];
        const int top = round(6 + step * static_cast<double>(i));
        const Rect r{6, top, kRail - 13, round(6 + step * static_cast<double>(i + 1)) - 2 - top};
        const bool from_home = view_.page == Page::FileDetails && view_.choices.file_from_home;
        const bool current = (from_home ? Page::Home : parent(parent(view_.page))) == entry.page;
        Painter::BoxStyle style;
        style.radius = 6;
        if (current) {
            style.fill = kSurfaceSoft;
            style.border = kActionPrimary;
        }
        p_.box(r, style, Command{Action::ShowPage, static_cast<int>(entry.page)});
        const int icon_top = r.y + r.h / 2 - 21;
        p_.icon(r.x + (r.w - kIcon) / 2, icon_top, entry.icon, current ? kActionPrimary : kWhite,
                current ? LV_OPA_COVER : kMutedText);
        const std::string label = t_(entry.label);
        const Face& face = kRailLabel.width(label) <= r.w - 2 ? kRailLabel : kLongRailLabel;
        const int width = std::min(r.w - 2, face.width(label));
        p_.text(r.x + (r.w - width) / 2, icon_top + 34, label, face,
                {kWhite, current ? std::uint8_t{LV_OPA_COVER} : kMutedText, Align::Left, r.w - 2});
    }
}

Screen::Status Screen::status(bool known) const {
    switch (view_.availability) {
    case Availability::MoonrakerConnecting: return {kOrange, t_(Text::MoonrakerConnecting)};
    case Availability::MoonrakerReconnecting: return {kOrange, t_(Text::MoonrakerReconnecting)};
    case Availability::KlipperStarting: return {kOrange, t_(Text::KlipperStarting)};
    case Availability::KlipperShutdown: return {kVermillion, t_(Text::KlipperShutdown)};
    case Availability::KlipperError: return {kVermillion, t_(Text::KlipperError)};
    case Availability::Ready: break;
    }
    if (known && s_.z_calibration.active) return {kOrange, t_(Text::ZCalibrating)};
    if (known && s_.shaper.measuring()) return {kOrange, t_(Text::MeasuringVibrations)};
    if (known && ((s_.screw_round && s_.screw_round->active) || view_.is_pending(Action::StartScrews) ||
                  view_.is_pending(Action::MeasureScrews))) {
        return {kOrange, t_(Text::AdjustingScrews)};
    }
    if (!known || !has_active_job(s_)) return {kGreen, t_(Text::Ready)};
    const bool paused = s_.job == JobState::Paused;
    const std::string label = t_(paused ? Text::Paused : Text::Printing);
    const Color color = paused ? kOrange : kSkyBlue;
    if (view_.page == Page::Home) return {color, label};
    const auto left = remaining_seconds(s_);
    if (!left) return {color, format(t_(Text::StatusWithProgress), {{"status", label}, {"percent", percent()}})};
    return {color, format(t_(Text::StatusWithTime),
                          {{"status", label}, {"percent", percent()}, {"time", format_duration(t_, *left)}})};
}

void Screen::header(bool known, int left, bool with_clock) {
    p_.box({left, 0, width_ - left, kHead - 1}, {kBlack});
    p_.box({left, kHead - 1, width_ - left, 1}, {kWhite, kSubtleBorder});

    const int stop_x = stop_button();
    const int clock_width = !with_clock || view_.clock.empty() ? 0 : kControl.width(view_.clock);
    int right = stop_x - kPad - (clock_width ? clock_width + kPad : 0);
    if (view_.updates && screen_update(*view_.updates) != nullptr) {
        constexpr int kTouch = 44;
        const Rect update{right + 8 - kTouch, 0, kTouch, kHead - 1};
        // On the clock a touch only closes it.
        if (with_clock) p_.box(update, {kBlack}, Command{Action::ShowPage, static_cast<int>(Page::Updates)});
        p_.icon(update.x + (kTouch - kIcon) / 2, 14, icon_system_update_24, kActionPrimary);
        right = update.x;
    }

    const Status state = status(known);
    constexpr int kChipFrame = 13 + 11 + 8 + 13;
    const int chip_width = kChipFrame + kChip.width(state.label);
    const int name_x = left + 16;
    // The status outranks the name when both do not fit.
    const int name_room = right - name_x - kPad - chip_width;
    int x = name_x;
    if (name_room >= 40) x += p_.text(name_x, 26, view_.printer_name, kName, at_most(name_room)) + kPad;
    const int chip_room = std::min(chip_width, right - x);
    p_.box({x, 10, chip_room, 32}, {kSurfaceRaised, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 16});
    p_.box({x + 13, 20, 11, 11}, {std::nullopt, 0, state.color, LV_OPA_COVER, 2, 6});
    p_.text(x + 32, 26, state.label, kChip, at_most(chip_room - kChipFrame));

    if (clock_width) p_.text(stop_x - kPad - clock_width, 26, view_.clock, kControl, muted());
}

Rect Screen::fullscreen_bar() {
    p_.box({0, 0, width_, kHead - 1}, {kBlack});
    p_.box({0, kHead - 1, width_, 1}, {kWhite, kSubtleBorder});
    const ButtonSpec back{t_(Text::Back), {Action::Back}, &icon_back_24};
    const Rect back_rect{kPad, 4, natural_width(back), 44};
    button(back_rect, back);
    const int x = back_rect.right() + 16;
    return {x, 4, stop_button() - kPad - x, 44};
}

int Screen::stop_button() {
    const std::string stop = to_capitals(t_(Text::Stop), t_.code());
    const int stop_width = 1 + 16 + kIcon + 8 + kStop.width(stop) + 16;
    const int stop_x = width_ - stop_width;
    p_.box({stop_x, 0, 1, kHead - 1}, {kWhite, kSubtleBorder});
    p_.set_dimmed(!live_);
    p_.box({stop_x + 1, 0, stop_width - 1, kHead - 1}, {kBlack}, Command{Action::EmergencyStop});
    p_.icon(stop_x + 17, 14, icon_emergency_24, kCautionText);
    p_.text(stop_x + 17 + kIcon + 8, 25, stop, kStop, colored(kCautionText));
    p_.set_dimmed(false);
    return stop_x;
}

} // namespace alabaster_screen::ui
