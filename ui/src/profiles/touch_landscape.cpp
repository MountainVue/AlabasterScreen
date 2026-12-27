#include "profiles/touch_landscape.hpp"

#include "touch/icons.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <utility>

extern "C" {
LV_FONT_DECLARE(scp_500_14)
LV_FONT_DECLARE(scp_500_15)
LV_FONT_DECLARE(scp_500_32)
LV_FONT_DECLARE(scp_600_13)
LV_FONT_DECLARE(scp_600_14)
LV_FONT_DECLARE(scp_600_16)
LV_FONT_DECLARE(scp_600_17)
LV_FONT_DECLARE(scp_600_18)
LV_FONT_DECLARE(scp_600_20)
LV_FONT_DECLARE(scp_600_22)
LV_FONT_DECLARE(scp_600_26)
LV_FONT_DECLARE(scp_600_46)
LV_FONT_DECLARE(scp_600_64)
LV_FONT_DECLARE(scp_700_15)
}

namespace alabaster_screen::ui {

namespace {

using namespace theme;

constexpr Face kSmall{&scp_500_14, 14};
constexpr Face kBody{&scp_500_15, 15};
constexpr Face kUnit{&scp_500_32, 32};
constexpr Face kRailLabel{&scp_600_13, 13};
constexpr Face kChip{&scp_600_14, 14};
constexpr Face kControl{&scp_600_16, 16};
constexpr Face kTitle{&scp_600_17, 17};
constexpr Face kName{&scp_600_18, 18};
constexpr Face kHeading{&scp_600_20, 20};
constexpr Face kValue{&scp_600_22, 22};
constexpr Face kDigitKey{&scp_600_26, 26};
constexpr Face kHero{&scp_600_46, 46};
constexpr Face kEntry{&scp_600_64, 64};
constexpr Face kStop{&scp_700_15, 15};

constexpr int kRail = 84;
constexpr int kHead = 52;
constexpr int kPad = 12;
constexpr int kGap = 10;
constexpr int kInset = 15; // a card's border and padding
constexpr int kIcon = 24;
constexpr int kBodyLine = 23;

Painter::TextStyle muted(int max_width = 0) { return {kWhite, kMutedText, Align::Left, max_width}; }
Painter::TextStyle colored(Color color, int max_width = 0) { return {color, LV_OPA_COVER, Align::Left, max_width}; }
Painter::TextStyle at_most(int max_width) { return colored(kWhite, max_width); }

int round(double value) { return static_cast<int>(std::lround(value)); }

/** A row of cells from `x`, `width` wide. Cells share what is left after `fixed` each in proportion to `shares`. */
std::vector<Rect> cells(int x, int y, int width, int height, const std::vector<double>& shares, int fixed = 0) {
    double total = 0;
    for (double share : shares) total += share;
    const double free = width - kGap * (static_cast<double>(shares.size()) - 1) - fixed * static_cast<double>(shares.size());
    std::vector<Rect> result;
    double left = x;
    for (double share : shares) {
        const double w = free * share / total + fixed;
        result.push_back({round(left), y, round(left + w) - round(left), height});
        left += w + kGap;
    }
    return result;
}

/** Buttons keep their own padding and border and share the rest, as CSS `flex` does. */
std::vector<Rect> buttons(int x, int y, int width, int height, const std::vector<double>& shares) {
    return cells(x, y, width, height, shares, 30);
}

std::string degrees(double value) { return std::to_string(std::lround(value)) + "°"; }

std::string display_name(const std::string& filename) {
    const auto slash = filename.find_last_of('/');
    std::string name = slash == std::string::npos ? filename : filename.substr(slash + 1);
    const auto dot = name.rfind(".gcode");
    if (dot != std::string::npos && dot + 6 == name.size()) name.erase(dot);
    return name;
}

struct Reading {
    std::string object;
    std::string name;
    const lv_image_dsc_t* small_icon;
    const lv_image_dsc_t* icon;
    Color color;
    double temperature;
    std::optional<double> target;
    std::optional<HeaterId> heater;
};

enum class ButtonKind { Neutral, Primary, Danger, Critical };

struct ButtonSpec {
    std::string label;
    Command command{Action::Back};
    const lv_image_dsc_t* icon = nullptr;
    ButtonKind kind = ButtonKind::Neutral;
    bool enabled = true;
    const Face* face = &kControl;
};

using PictureSource = std::function<const TouchLandscapeProfile::Picture*(int width, int height)>;

class Screen {
public:
    Screen(Painter& painter, const Strings& strings, const ScreenView& view, PictureSource picture, int width, int height)
        : p_(painter), t_(strings), view_(view), s_(*view.state), picture_(std::move(picture)), width_(width),
          height_(height), body_{kRail + kPad, kHead + kPad, width - kRail - 2 * kPad, height - kHead - 2 * kPad},
          live_(view.availability == Availability::Ready) {}

    void draw() {
        const bool halted =
            view_.availability == Availability::KlipperShutdown || view_.availability == Availability::KlipperError;
        const bool known = s_.job != JobState::Unknown;
        rail();
        header(known);
        if (halted) {
            fault();
        } else if (!known) {
            connecting();
        } else {
            page();
            if (live_) dialog();
        }
        notice();
    }

private:
    void page() {
        if (view_.page == Page::Heat) {
            if (view_.keypad) {
                keypad(*view_.keypad);
            } else {
                heat();
            }
        } else if (has_active_job(s_)) {
            job();
        } else {
            idle();
        }
    }

    // ---- shared parts ----

    void card(const Rect& r, std::optional<Command> command = std::nullopt) {
        p_.box(r, {kSurfaceRaised, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 8}, command);
    }

    void button(const Rect& r, const ButtonSpec& spec) {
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
        const bool enabled = spec.enabled && !(view_.pending == spec.command.action);
        p_.set_dimmed(!enabled);
        p_.box(r, style, spec.command);
        const int middle = r.y + r.h / 2;
        const int icon_width = spec.icon ? kIcon + 9 : 0;
        const int room = r.w - 12 - icon_width;
        const int label = std::min(room, spec.face->width(spec.label));
        int x = r.x + (r.w - icon_width - label) / 2;
        if (spec.icon) {
            p_.icon(x, middle - kIcon / 2, *spec.icon, ink);
            x += icon_width;
        }
        p_.text(x, middle, spec.label, *spec.face, colored(ink, room));
        p_.set_dimmed(false);
    }

    std::vector<Reading> readings() const {
        std::vector<Reading> result;
        if (s_.extruder.present) {
            result.push_back({"extruder", t_(Text::Hotend), &icon_nozzle_heat_20, &icon_nozzle_heat_24, kOrange,
                              s_.extruder.temperature, s_.extruder.target, HeaterId::Extruder});
        }
        if (s_.bed.present) {
            result.push_back({"heater_bed", t_(Text::Bed), &icon_heating_square_20, &icon_heating_square_24, kSkyBlue,
                              s_.bed.temperature, s_.bed.target, HeaterId::Bed});
        }
        const Sensor* primary = primary_sensor(s_);
        auto add = [&](const Sensor& sensor) {
            const bool board = &sensor != primary;
            result.push_back({sensor.object, sensor.name, board ? &icon_processor_20 : &icon_thermometer_half_20,
                              board ? &icon_processor_24 : &icon_thermometer_half_24, board ? kWhite : kPurple,
                              sensor.temperature, std::nullopt, std::nullopt});
        };
        if (primary != nullptr) add(*primary);
        for (const Sensor& sensor : s_.sensors) {
            if (&sensor != primary) add(sensor);
        }
        return result;
    }

    std::string target_suffix(const Reading& r) const {
        if (!r.target) return {};
        if (*r.target > 0) return " / " + degrees(*r.target);
        std::string off = t_(Text::Off);
        if (!off.empty() && off[0] >= 'A' && off[0] <= 'Z') off[0] = static_cast<char>(off[0] - 'A' + 'a');
        return " / " + off;
    }

    void tile(const Rect& r, const lv_image_dsc_t& icon, Color color, std::uint8_t opacity, const std::string& label,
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

    void tile(const Rect& r, const Reading& reading) {
        const Command command = reading.heater ? Command{Action::EditTarget, static_cast<int>(*reading.heater)}
                                               : Command{Action::ShowPage, static_cast<int>(Page::Heat)};
        tile(r, *reading.small_icon, reading.color, LV_OPA_COVER, reading.name, degrees(reading.temperature),
             target_suffix(reading), command);
    }

    void preset_buttons(const std::vector<Rect>& rects) {
        const auto& presets = *view_.presets;
        for (std::size_t i = 0; i < rects.size(); ++i) {
            const bool active = view_.active_preset == static_cast<int>(i);
            button(rects[i], {presets[i].name, {Action::Preset, static_cast<int>(i)}, nullptr,
                              active ? ButtonKind::Primary : ButtonKind::Neutral,
                              live_ && s_.job != JobState::Printing});
        }
    }

    std::size_t preset_count() const { return std::min<std::size_t>(3, view_.presets ? view_.presets->size() : 0); }

    // ---- the frame ----

    void rail() {
        struct Entry {
            Page page;
            Text label;
            const lv_image_dsc_t& icon;
        };
        const Entry entries[] = {
            {Page::Home, Text::Home, icon_overview_24},     {Page::Heat, Text::Heat, icon_temperature_24},
            {Page::Move, Text::Move, icon_move_24},         {Page::Filament, Text::Filament, icon_spool_24},
            {Page::Files, Text::Files, icon_folder_24},     {Page::More, Text::More, icon_more_24},
        };
        p_.box({0, 0, kRail, height_}, {kSurfaceRaised});
        p_.box({kRail - 1, 0, 1, height_}, {kWhite, kSubtleBorder});
        const double step = (height_ - 12 + 2) / static_cast<double>(std::size(entries));
        for (std::size_t i = 0; i < std::size(entries); ++i) {
            const Entry& entry = entries[i];
            const int top = round(6 + step * static_cast<double>(i));
            const Rect r{6, top, kRail - 13, round(6 + step * static_cast<double>(i + 1)) - 2 - top};
            const bool current = view_.page == entry.page;
            const bool built = entry.page == Page::Home || entry.page == Page::Heat;
            Painter::BoxStyle style;
            style.radius = 6;
            if (current) {
                style.fill = kSurfaceSoft;
                style.border = kActionPrimary;
            }
            p_.set_dimmed(!built);
            p_.box(r, style, Command{Action::ShowPage, static_cast<int>(entry.page)});
            const int icon_top = r.y + r.h / 2 - 21;
            p_.icon(r.x + (r.w - kIcon) / 2, icon_top, entry.icon, current ? kActionPrimary : kWhite,
                    current ? LV_OPA_COVER : kMutedText);
            const std::string label = t_(entry.label);
            const int width = std::min(r.w - 2, kRailLabel.width(label));
            p_.text(r.x + (r.w - width) / 2, icon_top + 34, label, kRailLabel,
                    {kWhite, current ? LV_OPA_COVER : kMutedText, Align::Left, r.w - 2});
            p_.set_dimmed(false);
        }
    }

    struct Status {
        Color color;
        std::string label;
    };

    Status status(bool known) const {
        switch (view_.availability) {
        case Availability::MoonrakerConnecting: return {kOrange, t_(Text::MoonrakerConnecting)};
        case Availability::MoonrakerReconnecting: return {kOrange, t_(Text::MoonrakerReconnecting)};
        case Availability::KlipperStarting: return {kOrange, t_(Text::KlipperStarting)};
        case Availability::KlipperShutdown: return {kVermillion, t_(Text::KlipperShutdown)};
        case Availability::KlipperError: return {kVermillion, t_(Text::KlipperError)};
        case Availability::Ready: break;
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

    void header(bool known) {
        p_.box({kRail, 0, width_ - kRail, kHead - 1}, {kBlack});
        p_.box({kRail, kHead - 1, width_ - kRail, 1}, {kWhite, kSubtleBorder});

        std::string stop = t_(Text::Stop);
        for (char& c : stop) {
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        }
        const int stop_width = 1 + 16 + kIcon + 8 + kStop.width(stop) + 16;
        const int stop_x = width_ - stop_width;
        const int clock_width = view_.clock.empty() ? 0 : kControl.width(view_.clock);
        const int right = stop_x - kPad - (clock_width ? clock_width + kPad : 0);

        const Status state = status(known);
        constexpr int kChipFrame = 13 + 11 + 8 + 13;
        const int chip_width = kChipFrame + kChip.width(state.label);
        const int name_x = kRail + 16;
        // The status outranks the name when both do not fit.
        const int name_room = right - name_x - kPad - chip_width;
        int x = name_x;
        if (name_room >= 40) x += p_.text(name_x, 26, view_.printer_name, kName, at_most(name_room)) + kPad;
        const int chip_room = std::min(chip_width, right - x);
        p_.box({x, 10, chip_room, 32}, {kSurfaceRaised, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 16});
        p_.box({x + 13, 20, 11, 11}, {std::nullopt, 0, state.color, LV_OPA_COVER, 2, 6});
        p_.text(x + 32, 26, state.label, kChip, at_most(chip_room - kChipFrame));

        if (clock_width) p_.text(stop_x - kPad - clock_width, 26, view_.clock, kControl, muted());
        p_.box({stop_x, 0, 1, kHead - 1}, {kWhite, kSubtleBorder});
        p_.set_dimmed(!live_);
        p_.box({stop_x + 1, 0, stop_width - 1, kHead - 1}, {kBlack}, Command{Action::EmergencyStop});
        p_.icon(stop_x + 17, 14, icon_emergency_24, kCautionText);
        p_.text(stop_x + 17 + kIcon + 8, 25, stop, kStop, colored(kCautionText));
        p_.set_dimmed(false);
    }

    // ---- Home ----

    std::string percent() const { return std::to_string(static_cast<int>(std::floor(progress(s_) * 100))); }

    /** Half of what a card gained in height over the mockup goes to its picture. */
    static int extra_picture_width(int height, int mockup_height) { return std::max(0, height - mockup_height) / 2; }

    void picture(const Rect& area, std::optional<double> printed) {
        const TouchLandscapeProfile::Picture* picture = picture_(area.w, area.h);
        if (picture == nullptr) {
            const int size = static_cast<int>(icon_print_96.header.w);
            p_.icon(area.x + (area.w - size) / 2, area.y + (area.h - size) / 2, icon_print_96, kWhite, kSubtleBorder);
            return;
        }
        const int x = area.x + (area.w - picture->color.width()) / 2;
        const int y = area.y + (area.h - picture->color.height()) / 2;
        if (!printed) {
            p_.picture(x, y, picture->color_image);
            return;
        }
        // The model fills from the bed up, as it does on the printer.
        const int top = picture->color.content_top();
        const int bottom = picture->color.content_bottom();
        p_.picture(x, y, picture->grey_image, opacity(20));
        p_.picture(x, y, picture->color_image, LV_OPA_COVER, round(bottom - (bottom - top) * *printed));
    }

    void job() {
        const bool paused = s_.job == JobState::Paused;
        const int actions_y = body_.bottom() - 60;
        const int tiles_y = actions_y - kGap - 76;
        const int top_height = tiles_y - kGap - body_.y;
        const Rect left{body_.x, body_.y, 228 + extra_picture_width(top_height, 248), top_height};
        card(left);
        picture({left.x + kInset, left.y + kInset, left.w - 2 * kInset, left.h - 2 * kInset}, progress(s_));

        const Rect right{left.right() + kGap, body_.y, body_.w - left.w - kGap, top_height};
        card(right);
        const int x = right.x + kInset;
        const int room = right.w - 2 * kInset;
        p_.text(x, right.y + 26, display_name(s_.filename), kTitle, at_most(room));

        const auto seconds = remaining_seconds(s_);
        const std::string left_time = seconds ? format_duration(t_, *seconds) : std::string();
        std::string hero = left_time;
        std::string detail;
        if (paused) {
            hero = t_(Text::Paused);
            if (seconds) detail = format(t_(Text::TimeLeftToPrint), {{"time", left_time}});
        } else if (!seconds) {
            hero = percent() + "%";
            detail = t_(Text::Estimating);
        } else if (view_.finish_clock.empty() || !live_) {
            detail = t_(Text::Left);
        } else {
            detail = format(t_(Text::LeftDoneAt), {{"time", view_.finish_clock}});
        }
        p_.text(x, right.y + 77, hero, kHero, colored(paused ? kOrange : kWhite, room));
        p_.text(x, right.y + 120, detail, kBody, muted(room));

        const int figure = p_.text(x, right.bottom() - 55, percent() + "%", kValue);
        const Rect track{x + figure + kGap, right.bottom() - 60, room - figure - kGap, 10};
        p_.box(track, {kSurfaceSoft, LV_OPA_COVER, std::nullopt, 0, 0, 2});
        p_.box({track.x, track.y, round(track.w * progress(s_)), track.h},
               {paused ? kOrange : kActionPrimary, LV_OPA_COVER, std::nullopt, 0, 0, 2});

        const std::string elapsed = format(t_(Text::TimeElapsed), {{"time", format_duration(t_, s_.print_duration)}});
        const int elapsed_width = kSmall.width(elapsed);
        p_.text(x + room - elapsed_width, right.bottom() - 25, elapsed, kSmall, muted());
        const Layer info = layer(s_);
        if (info.current && info.total) {
            const std::string layers = std::string(t_(Text::Layer)) + " " +
                                       format(t_(Text::LayerOf), {{"current", std::to_string(*info.current)},
                                                                  {"total", std::to_string(*info.total)}});
            p_.text(x, right.bottom() - 25, layers, kSmall, muted(room - elapsed_width - kGap));
        }

        std::vector<Reading> shown = readings();
        if (shown.size() > 3) shown.resize(3);
        std::vector<double> shares;
        for (const Reading& r : shown) shares.push_back(r.heater ? 1.2 : 0.9);
        if (s_.fan_speed) shares.push_back(0.9);
        const std::vector<Rect> tiles = cells(body_.x, tiles_y, body_.w, 76, shares);
        for (std::size_t i = 0; i < shown.size(); ++i) tile(tiles[i], shown[i]);
        if (s_.fan_speed) {
            tile(tiles.back(), icon_fan_20, kWhite, kMutedText, t_(Text::Fan),
                 std::to_string(std::lround(*s_.fan_speed * 100)) + "%", {}, std::nullopt);
        }

        const std::vector<Rect> actions = buttons(body_.x, actions_y, body_.w, 60, {1.3, 1.3, 1});
        if (paused) {
            button(actions[0], {t_(Text::Resume), {Action::Resume}, &icon_play_24, ButtonKind::Primary, live_});
        } else {
            button(actions[0], {t_(Text::Pause), {Action::Pause}, &icon_pause_24, ButtonKind::Neutral, live_});
        }
        button(actions[1], {t_(Text::Tune), {Action::ShowPage}, &icon_adjust_24, ButtonKind::Neutral, false});
        button(actions[2], {t_(Text::Cancel), {Action::Cancel}, &icon_close_24, ButtonKind::Danger, live_});
    }

    std::string outcome_line(const LastJob& last) const {
        std::string line = t_(last.outcome == JobState::Complete    ? Text::LastPrintFinished
                              : last.outcome == JobState::Cancelled ? Text::LastPrintCancelled
                                                                    : Text::LastPrintFailed);
        // Without an end time this is the job that finished a moment ago.
        if (last.end_time && !view_.last_job_time.empty()) {
            line += " " + (view_.last_job_today ? format(t_(Text::TodayAt), {{"time", view_.last_job_time}})
                                                : view_.last_job_time);
        }
        return line;
    }

    std::string usage_line(const LastJob& last) const {
        const std::string time = format_duration(t_, last.print_duration);
        std::string amount;
        if (const auto grams = filament_grams(last.metadata, last.filament_used)) {
            amount = std::to_string(std::lround(*grams)) + " g";
        } else if (last.filament_used > 0) {
            amount = std::to_string(std::lround(last.filament_used / 1000)) + " m";
        }
        if (amount.empty()) return format(t_(Text::Took), {{"time", time}});
        if (!last.metadata.filament_type.empty()) amount += " " + last.metadata.filament_type;
        return format(t_(Text::TookAndUsed), {{"time", time}, {"amount", amount}});
    }

    void idle() {
        std::vector<Reading> shown = readings();
        if (shown.size() > 3) shown.resize(3);
        const std::vector<Rect> tiles =
            cells(body_.x, body_.y, body_.w, 92, std::vector<double>(std::max<std::size_t>(1, shown.size()), 1.0));
        for (std::size_t i = 0; i < shown.size(); ++i) tile(tiles[i], shown[i]);

        const int presets_y = body_.bottom() - 56;
        const Rect main{body_.x, body_.y + 92 + kGap, body_.w, presets_y - kGap - (body_.y + 92 + kGap)};
        card(main);
        const std::optional<LastJob> last = finished_job(s_);
        const int picture_width = 172 + extra_picture_width(main.h, 236);
        picture({main.x + kInset, main.y + kInset, picture_width, main.h - 2 * kInset}, std::nullopt);
        const int x = main.x + kInset + picture_width + 20;
        const int room = main.right() - kInset - x;
        const int actions_y = main.bottom() - kInset - 56;
        if (last) {
            const bool completed = last->outcome == JobState::Complete;
            const bool failed = last->outcome == JobState::Error;
            p_.icon(x, main.y + 15, completed ? icon_check_24 : failed ? icon_warning_24 : icon_stop_24,
                    completed ? kGreen : failed ? kDangerText : kOrange);
            p_.text(x + 31, main.y + 27, outcome_line(*last), kSmall, muted(room - 31));
            p_.text(x, main.y + 63, display_name(last->filename), kValue, at_most(room));
            p_.text(x, main.y + 99, usage_line(*last), kBody, muted(room));
            const std::vector<Rect> actions = buttons(x, actions_y, room, 56, {1, 1.2});
            button(actions[0], {t_(Text::PrintAgain), {Action::PrintAgain}, &icon_refresh_24, ButtonKind::Neutral, live_});
            button(actions[1], {t_(Text::ChooseFile), {Action::ShowPage, static_cast<int>(Page::Files)},
                                &icon_folder_24, ButtonKind::Primary, false});
        } else {
            p_.text(x, main.y + 63, t_(Text::StartNextPrint), kValue, at_most(room));
            button({x, actions_y, room, 56}, {t_(Text::ChooseFile), {Action::ShowPage, static_cast<int>(Page::Files)},
                                              &icon_folder_24, ButtonKind::Primary, false});
        }

        p_.text(body_.x, presets_y + 28, t_(Text::Preheat), kBody, muted(76));
        std::vector<double> shares(preset_count(), 1.0);
        shares.push_back(1.3);
        std::vector<Rect> row = buttons(body_.x + 86, presets_y, body_.w - 86, 56, shares);
        const Rect lights = row.back();
        row.pop_back();
        preset_buttons(row);
        button(lights, {t_(Text::Lights), {Action::ShowPage, static_cast<int>(Page::More)}, &icon_bulb_on_24,
                        ButtonKind::Neutral, false});
    }

    // ---- Heat ----

    void heat() {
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

    void graph(const Rect& r, const std::vector<Reading>& all, std::size_t count) {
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

    void keypad(const Keypad& pad) {
        const bool bed = pad.heater == HeaterId::Bed;
        const Heater& heater = bed ? s_.bed : s_.extruder;
        const Rect info{body_.x, body_.y, body_.w - 372 - kGap, body_.h};
        const int x = info.x + kInset;
        const int room = info.w - 2 * kInset;
        card(info);
        p_.icon(x, info.y + 15, bed ? icon_heating_square_24 : icon_nozzle_heat_24, bed ? kSkyBlue : kOrange);
        p_.text(x + 34, info.y + 27, format(t_(Text::HeaterTarget), {{"heater", t_(bed ? Text::Bed : Text::Hotend)}}),
                kTitle, at_most(room - 34));
        const int digits = p_.text(x, info.y + 83, pad.digits.empty() ? "0" : pad.digits, kEntry);
        p_.text(x + digits, info.y + 95, "°C", kUnit, muted());

        const int value = pad.digits.empty() ? 0 : std::stoi(pad.digits);
        const std::string now = std::to_string(std::lround(heater.temperature));
        const std::string limit = heater.max_temperature ? std::to_string(std::lround(*heater.max_temperature)) : "";
        const bool too_high = heater.max_temperature && value > *heater.max_temperature;
        if (too_high) {
            p_.text(x, info.y + 136, format(t_(Text::AboveLimit), {{"limit", limit}}), kSmall, colored(kCautionText, room));
        } else if (heater.max_temperature) {
            p_.text(x, info.y + 136, format(t_(Text::NowAndLimit), {{"now", now}, {"limit", limit}}), kSmall, muted(room));
        } else {
            p_.text(x, info.y + 136, format(t_(Text::NowReading), {{"now", now}}), kSmall, muted(room));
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

    void digit(const Rect& r, int value) {
        button(r, {std::to_string(value), {Action::Digit, value}, nullptr, ButtonKind::Neutral, true, &kDigitKey});
    }

    // ---- interruptions ----

    void dialog() {
        std::string title;
        std::string detail;
        ButtonSpec keep;
        ButtonSpec confirm;
        std::vector<double> shares{1, 1};
        int button_height = 56;
        switch (view_.overlay) {
        case Overlay::None: return;
        case Overlay::ConfirmCancel:
            if (!has_active_job(s_)) return;
            title = t_(Text::ConfirmCancelTitle);
            detail = format(t_(Text::CancelDetail), {{"file", display_name(s_.filename)}, {"percent", percent()}});
            keep = {t_(Text::KeepPrinting), {Action::Back}};
            confirm = {t_(Text::CancelPrint), {Action::ConfirmCancel}, nullptr, ButtonKind::Critical};
            break;
        case Overlay::ConfirmStart: {
            const std::optional<LastJob> last = finished_job(s_);
            if (has_active_job(s_) || !last) return;
            title = t_(Text::ConfirmStartTitle);
            detail = display_name(last->filename);
            keep = {t_(Text::Back), {Action::Back}};
            confirm = {t_(Text::PrintAgain), {Action::ConfirmStart}, &icon_play_24, ButtonKind::Primary};
            break;
        }
        case Overlay::ConfirmEmergencyStop:
            title = t_(Text::EmergencyStopTitle);
            detail = t_(has_active_job(s_) ? Text::EmergencyStopPrinting : Text::EmergencyStopDetail);
            keep = {t_(Text::Back), {Action::Back}};
            confirm = {t_(Text::StopNow), {Action::ConfirmEmergencyStop}, &icon_emergency_24, ButtonKind::Critical,
                       true, &kHeading};
            shares = {1, 1.6};
            button_height = 84;
            break;
        }
        constexpr int kWidth = 520;
        constexpr int kFrame = 23;
        constexpr int kRoom = kWidth - 2 * kFrame;
        const int lines = std::min(4, Painter::count_lines(detail, kBody, kRoom));
        const int height = 2 * kFrame + 28 + 14 + lines * kBodyLine + 14 + button_height;
        const Rect box{(width_ - kWidth) / 2, (height_ - height) / 2, kWidth, height};

        Painter::BoxStyle scrim{kBlack, opacity(72)};
        scrim.modal = true;
        p_.box({0, 0, width_, height_}, scrim);
        card(box);
        p_.text(box.x + kFrame, box.y + 36, title, kValue, at_most(kRoom));
        p_.paragraph(box.x + kFrame, box.y + 76, kRoom, kBodyLine, lines, detail, kBody, muted());
        // CSS grid tracks, not flex: here the shares cover the whole button.
        const std::vector<Rect> actions =
            cells(box.x + kFrame, box.bottom() - kFrame - button_height, kRoom, button_height, shares);
        button(actions[0], keep);
        button(actions[1], confirm);
    }

    void notice() {
        if (view_.notice.empty()) return;
        const Rect box{body_.x, body_.y, body_.w, 56};
        p_.box(box, {kSurfaceSoft, LV_OPA_COVER, kCautionText, LV_OPA_COVER, 1, 8});
        p_.icon(box.x + kInset, box.y + 16, icon_warning_24, kCautionText);
        p_.text(box.x + kInset + 34, box.y + 28, view_.notice, kBody, at_most(box.w - 2 * kInset - 34));
    }

    void fault() {
        const int actions_y = body_.bottom() - 60;
        const Rect box{body_.x, body_.y, body_.w, actions_y - kGap - body_.y};
        p_.box(box, {kSurfaceRaised, LV_OPA_COVER, kDangerBorder, LV_OPA_COVER, 1, 8});
        const int x = box.x + 23;
        const int room = box.w - 46;
        const bool error = view_.availability == Availability::KlipperError;
        p_.icon(x, box.y + 27, icon_warning_24, kDangerText);
        p_.text(x + 34, box.y + 39, t_(error ? Text::KlipperError : Text::KlipperShutdown), kValue,
                colored(kDangerText, room - 34));

        // Klipper's message: its first line is the cause, the rest is advice.
        const std::string& message = s_.klippy_message;
        const auto split = message.find('\n');
        const std::string cause = message.substr(0, split);
        const std::string advice = split == std::string::npos ? std::string() : message.substr(split + 1);
        const int cause_lines = std::min(3, Painter::count_lines(cause, kTitle, room));
        p_.paragraph(x, box.y + 80, room, 26, cause_lines, cause, kTitle, {});

        const bool interrupted = !s_.filename.empty() && (has_active_job(s_) || s_.job == JobState::Error);
        const int advice_middle = box.y + 80 + cause_lines * 26 + 10;
        const int advice_end = box.bottom() - 23 - (interrupted ? 30 : 0);
        const int advice_lines = (advice_end - advice_middle + kBodyLine / 2) / kBodyLine;
        if (!advice.empty()) p_.paragraph(x, advice_middle, room, kBodyLine, advice_lines, advice, kBody, muted());
        if (interrupted) {
            p_.text(x, box.bottom() - 33,
                    format(t_(Text::StoppedDuring), {{"file", display_name(s_.filename)}, {"percent", percent()}}),
                    kSmall, muted(room));
        }

        const std::vector<Rect> actions = buttons(body_.x, actions_y, body_.w, 60, {1, 1, 1.3});
        button(actions[0], {t_(Text::OpenLog), {Action::ShowPage, static_cast<int>(Page::More)}, &icon_console_24,
                            ButtonKind::Neutral, false});
        button(actions[1], {t_(Text::RestartKlipper), {Action::RestartKlipper}});
        button(actions[2], {t_(Text::FirmwareRestart), {Action::FirmwareRestart}, &icon_refresh_24, ButtonKind::Primary});
    }

    void connecting() {
        card(body_);
        const int center = body_.x + body_.w / 2;
        const int middle = body_.y + body_.h / 2;
        p_.icon(center - kIcon / 2, middle - 60, icon_refresh_24, kWhite, kMutedText);
        const Painter::TextStyle title{kWhite, LV_OPA_COVER, Align::Center, body_.w - 40};
        const Painter::TextStyle line{kWhite, kMutedText, Align::Center, body_.w - 40};
        p_.text(center, middle - 5, status(false).label, kHeading, title);
        p_.text(center, middle + 31, view_.moonraker_address, kBody, line);
        if (!view_.device_address.empty()) {
            p_.text(center, middle + 57, format(t_(Text::DeviceAddress), {{"address", view_.device_address}}), kSmall,
                    line);
        }
    }

    Painter& p_;
    const Strings& t_;
    const ScreenView& view_;
    const PrinterState& s_;
    PictureSource picture_;
    int width_;
    int height_;
    Rect body_;
    /** Readings are current and commands reach the printer. */
    bool live_;
};

lv_image_dsc_t describe(const Thumbnail& thumbnail) {
    lv_image_dsc_t image{};
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_ARGB8888;
    image.header.w = static_cast<std::uint32_t>(thumbnail.width());
    image.header.h = static_cast<std::uint32_t>(thumbnail.height());
    image.header.stride = static_cast<std::uint32_t>(thumbnail.width() * 4);
    image.data_size = static_cast<std::uint32_t>(thumbnail.pixels().size());
    image.data = thumbnail.pixels().data();
    return image;
}

} // namespace

int TouchLandscapeProfile::fit(const DisplayInfo& display) {
    if (display.width < kMinWidth || display.height < kMinHeight || display.width <= display.height) return 0;
    return 100;
}

std::unique_ptr<Profile> TouchLandscapeProfile::create() { return std::make_unique<TouchLandscapeProfile>(); }

void TouchLandscapeProfile::attach(lv_obj_t* screen, const Strings& strings, ActionHandler on_action) {
    screen_ = screen;
    strings_ = &strings;
    painter_ = std::make_unique<Painter>(std::move(on_action));
    lv_obj_set_style_bg_color(screen_, lv_color_hex(kSurfaceCanvas), 0);
    lv_obj_set_style_bg_opa(screen_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen_, LV_OBJ_FLAG_SCROLLABLE);
}

const TouchLandscapeProfile::Picture* TouchLandscapeProfile::picture(const Thumbnail* source, int width, int height) {
    if (source == nullptr || source->empty()) return nullptr;
    if (!picture_ || picture_width_ != width || picture_height_ != height || picture_source_ != source->pixels()) {
        auto next = std::make_unique<Picture>();
        next->color = source->scaled(width, height);
        next->grey = next->color.greyscale();
        next->color_image = describe(next->color);
        next->grey_image = describe(next->grey);
        picture_source_ = source->pixels();
        picture_width_ = width;
        picture_height_ = height;
        // The widgets still point at the old picture until this frame is drawn.
        retired_ = std::move(picture_);
        picture_ = std::move(next);
    }
    return picture_.get();
}

void TouchLandscapeProfile::show(const ScreenView& view) {
    lv_display_t* display = lv_obj_get_display(screen_);
    painter_->begin(screen_);
    Screen(*painter_, *strings_, view, [&](int width, int height) { return picture(view.thumbnail, width, height); },
           lv_display_get_horizontal_resolution(display), lv_display_get_vertical_resolution(display))
        .draw();
    painter_->end();
    retired_.reset();
}

} // namespace alabaster_screen::ui
