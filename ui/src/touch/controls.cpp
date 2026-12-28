#include "touch/screen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace alabaster_screen::ui {

namespace {

constexpr int kSegments = 52;

std::string decimals(double value, int places, bool sign = false) {
    char text[32];
    std::snprintf(text, sizeof text, sign && value > 0 ? "+%.*f" : "%.*f", places, value);
    return text;
}

std::string percentage(double value) { return std::to_string(std::lround(value * 100)) + "%"; }

/** "0.1", "10": a number of millimetres as a person writes it. */
std::string millimetres(double value) { return decimals(value, value < 1 ? 1 : 0); }

} // namespace

void Screen::locked(Text title, Text detail) {
    card(body_);
    const int center = body_.x + body_.w / 2;
    const int middle = body_.y + body_.h / 2;
    p_.icon(center - kIcon / 2, middle - 88, icon_lock_24, kWhite, kMutedText);
    p_.text(center, middle - 33, t_(title), kHeading, {kWhite, LV_OPA_COVER, Align::Center, body_.w - 40});
    p_.text(center, middle + 3, t_(detail), kBody, {kWhite, kMutedText, Align::Center, body_.w - 40});
    const ButtonSpec pause{t_(Text::PausePrint), {Action::Pause}, &icon_pause_24, ButtonKind::Neutral, live_};
    const int width = natural_width(pause) + 28;
    button({center - width / 2, middle + 33, width, 56}, pause);
}

void Screen::segments(const Rect& r, const std::vector<std::string>& labels, std::size_t chosen, Action action,
                      const std::vector<bool>& usable) {
    p_.box(r, {kSurfaceCanvas, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 4});
    const double step = (r.w - 2) / static_cast<double>(labels.size());
    for (std::size_t i = 0; i < labels.size(); ++i) {
        const int left = r.x + 1 + round(step * static_cast<double>(i));
        const Rect cell{left, r.y + 1, r.x + 1 + round(step * static_cast<double>(i + 1)) - left, r.h - 2};
        const bool current = i == chosen;
        if (!usable.empty()) p_.set_dimmed(!usable[i]);
        p_.box(cell, {current ? kActionPrimary : kSurfaceCanvas, LV_OPA_COVER, std::nullopt, 0, 0, 3},
               Command{action, static_cast<int>(i)});
        if (i > 0) p_.box({cell.x, cell.y, 1, cell.h}, {kWhite, kSubtleBorder});
        p_.text(cell.x + cell.w / 2, cell.y + cell.h / 2, labels[i], kControl,
                {current ? kActionOnPrimary : kWhite, current ? std::uint8_t{LV_OPA_COVER} : kMutedText, Align::Center});
    }
    if (!usable.empty()) p_.set_dimmed(false);
}

bool Screen::moving() const {
    if (is_calibrating(s_) || (view_.updates && view_.updates->installing)) return true;
    for (Action action : {Action::HomeAxes, Action::MotorsOff, Action::LoadFilament, Action::UnloadFilament,
                          Action::CalibrateMesh, Action::RunMacro, Action::SendGcode, Action::StartZCalibration, Action::AcceptZ,
                          Action::AbortZ, Action::SaveConfig, Action::MeasureScrews, Action::StartScrews, Action::AcceptScrew,
                          Action::AdjustedScrew, Action::AbortScrews, Action::ConfirmMeasureShaper}) {
        if (view_.is_pending(action)) return true;
    }
    return false;
}

// ---- Move ----

void Screen::move() {
    if (s_.job == JobState::Printing) return locked(Text::MoveLocked, Text::MoveLockedDetail);

    constexpr int kSmallGap = 8;
    constexpr int kSide = 212;
    constexpr int kHeight = 108;
    const int steps_y = body_.bottom() - kSegments;
    const Rect pad{body_.x, body_.y, body_.w - kSide - kHeight - 2 * kGap, steps_y - kGap - body_.y};
    const Rect height{pad.right() + kGap, body_.y, kHeight, pad.h};
    const Rect side{height.right() + kGap, body_.y, kSide, pad.h};
    const auto cell = [&](const Rect& area, int columns, int column, int row) {
        const double w = (area.w + kSmallGap) / static_cast<double>(columns), h = (area.h + kSmallGap) / 3.0;
        const int left = area.x + round(w * column), top = area.y + round(h * row);
        return Rect{left, top, area.x + round(w * (column + 1)) - kSmallGap - left,
                    area.y + round(h * (row + 1)) - kSmallGap - top};
    };

    const double step = kJogSteps[view_.choices.jog_step];
    const auto jog = [&](const Rect& r, Axis axis, bool forward, const lv_image_dsc_t& icon) {
        const std::string label = std::string(1, "XYZ"[static_cast<int>(axis)]) + (forward ? "+" : "-");
        const bool enabled = live_ && !moving() && can_jog(s_, axis) && jog_distance(s_, axis, step, forward) != 0;
        stacked_button(r, {label, {Action::Jog, 2 * static_cast<int>(axis) + forward}, &icon, ButtonKind::Neutral, enabled,
                           &kName});
    };
    // Homing a paused print would drive the nozzle into it, and motors that let go lose its place.
    const bool free = live_ && !has_active_job(s_) && !moving();
    const auto home = [&](const Rect& r, const char* label, HomeAxes axes) {
        stacked_button(r, {label, {Action::HomeAxes, static_cast<int>(axes)}, &icon_home_24, ButtonKind::Neutral, free});
    };
    jog(cell(pad, 3, 1, 0), Axis::Y, true, icon_up_24);
    jog(cell(pad, 3, 0, 1), Axis::X, false, icon_back_24);
    home(cell(pad, 3, 1, 1), "XY", HomeAxes::XY);
    jog(cell(pad, 3, 2, 1), Axis::X, true, icon_forward_24);
    jog(cell(pad, 3, 1, 2), Axis::Y, false, icon_down_24);
    jog(cell(height, 1, 0, 0), Axis::Z, !view_.invert_z, icon_up_24);
    home(cell(height, 1, 0, 1), "Z", HomeAxes::Z);
    jog(cell(height, 1, 0, 2), Axis::Z, view_.invert_z, icon_down_24);

    position({side.x, side.y, side.w, side.h - 2 * (56 + kGap)});
    button({side.x, side.bottom() - 56 - kGap - 56, side.w, 56},
           {t_(Text::HomeAll), {Action::HomeAxes, static_cast<int>(HomeAxes::All)}, &icon_home_24, ButtonKind::Primary, free});
    button({side.x, side.bottom() - 56, side.w, 56},
           {t_(Text::MotorsOff), {Action::MotorsOff}, &icon_bolt_24, ButtonKind::Neutral, free});

    p_.text(body_.x, steps_y + kSegments / 2, t_(Text::StepMm), kBody, muted(88));
    std::vector<std::string> labels;
    for (double value : kJogSteps) labels.push_back(millimetres(value));
    segments({body_.x + 98, steps_y, body_.w - 98, kSegments}, labels, view_.choices.jog_step, Action::ChooseJogStep);
}

void Screen::position(const Rect& r) {
    card(r);
    const double step = (r.h - 46) / 4.0;
    const int x = r.x + kInset;
    for (std::size_t i = 0; i < 3; ++i) {
        const int middle = r.y + round(step * static_cast<double>(i + 1) + 3);
        const bool homed = s_.motion.homed[i];
        p_.text(x, middle, std::string(1, "XYZ"[i]), kTitle, muted());
        p_.text(r.right() - kInset, middle, homed ? decimals(s_.motion.position[i], 2) : "?", kValue,
                {kWhite, homed ? std::uint8_t{LV_OPA_COVER} : kMutedText, Align::Right});
    }
    const int middle = r.y + round(step * 4 + 3);
    const bool paused = has_active_job(s_);
    const bool homed = all_homed(s_);
    p_.icon(x, middle - kIcon / 2, paused ? icon_lock_24 : homed ? icon_check_24 : icon_warning_24,
            paused ? kWhite : homed ? kGreen : kCautionText, paused ? kMutedText : std::uint8_t{LV_OPA_COVER});
    const std::string status = t_(paused ? Text::HomingLocked : homed ? Text::AllHomed : Text::NotHomed);
    const int room = r.w - 2 * kInset - 34;
    const int lines = std::min(2, Painter::count_lines(status, kSmall, room));
    p_.paragraph(x + 34, middle - (lines - 1) * 9, room, 19, lines, status, kSmall, muted());
}

// ---- Filament ----

void Screen::filament() {
    if (s_.job == JobState::Printing) return locked(Text::FilamentLocked, Text::FilamentLockedDetail);

    int top = body_.y;
    if (s_.spoolman) {
        spool_card({body_.x, top, body_.w, 76});
        top += 76 + kGap;
    }
    const int status_y = body_.bottom() - 52;
    const int lengths_y = status_y - kGap - kSegments;
    const bool hot = hot_enough(s_);
    const bool ready = live_ && can_extrude(s_) && !moving();
    const std::string length = std::to_string(kExtrudeLengths[view_.choices.extrude_length]);
    std::vector<ButtonSpec> macros;
    if (!s_.load_macro.empty()) {
        macros.push_back({t_(Text::LoadFilament), {Action::LoadFilament}, &icon_down_24, ButtonKind::Neutral, ready});
    }
    if (!s_.unload_macro.empty()) {
        macros.push_back({t_(Text::UnloadFilament), {Action::UnloadFilament}, &icon_up_24, ButtonKind::Neutral, ready});
    }
    const int room = lengths_y - kGap - top;
    const int row = macros.empty() ? room : (room - kGap) / 2;
    const std::vector<Rect> upper = cells(body_.x, top, body_.w, row, std::vector<double>(macros.size(), 1));
    for (std::size_t i = 0; i < macros.size(); ++i) button(upper[i], macros[i]);
    const std::vector<Rect> lower = cells(body_.x, lengths_y - kGap - row, body_.w, row, {1, 1});
    button(lower[0], {format(t_(Text::ExtrudeLength), {{"length", length}}), {Action::Extrude}, &icon_add_24,
                      ButtonKind::Neutral, ready});
    button(lower[1], {format(t_(Text::RetractLength), {{"length", length}}), {Action::Retract}, &icon_minus_24,
                      ButtonKind::Neutral, ready});

    p_.text(body_.x, lengths_y + kSegments / 2, t_(Text::Length), kBody, muted(88));
    std::vector<std::string> labels;
    for (int value : kExtrudeLengths) labels.push_back(std::to_string(value));
    segments({body_.x + 98, lengths_y, body_.w - 98, kSegments}, labels, view_.choices.extrude_length,
             Action::ChooseExtrudeLength);

    const int middle = status_y + 26;
    const std::string temperature = std::to_string(reached_degrees(s_.extruder));
    if (hot) {
        p_.icon(body_.x, middle - 12, icon_nozzle_heat_24, kOrange);
        p_.text(body_.x + 34, middle, format(t_(Text::ReadyToExtrude), {{"temperature", temperature}}), kBody,
                muted(body_.w - 34));
    } else {
        const ButtonSpec heat{t_(Text::HeatHotend), {Action::EditTarget, static_cast<int>(HeaterId::Extruder)},
                              &icon_nozzle_heat_24, ButtonKind::Neutral, live_};
        const int width = natural_width(heat);
        p_.icon(body_.x, middle - 12, icon_warning_24, kCautionText);
        p_.text(body_.x + 34, middle, format(t_(Text::TooCold), {{"temperature", temperature}}), kBody,
                at_most(body_.w - 34 - kGap - width));
        button({body_.right() - width, status_y, width, 52}, heat);
    }
}

namespace {

std::string spool_details(const Strings& t, const Spool& spool) {
    std::string text = spool.vendor;
    if (!spool.material.empty()) text += (text.empty() ? "" : ", ") + spool.material;
    if (spool.remaining_grams) {
        const std::string grams = std::to_string(std::lround(*spool.remaining_grams));
        text += (text.empty() ? "" : ", ") + format(t(Text::GramsLeft), {{"grams", grams}});
    }
    return text;
}

} // namespace

void Screen::spool_card(const Rect& r) {
    card(r, live_ ? std::optional(Command{Action::ShowPage, static_cast<int>(Page::Spools)}) : std::nullopt);
    const int middle = r.y + r.h / 2;
    const std::string change = t_(Text::ChangeSpool);
    const int change_x = r.right() - 49 - kBody.width(change);
    const int room = change_x - kGap - (r.x + 41);
    const Color color = s_.spool && s_.spool->color ? *s_.spool->color : kSurfaceSoft;
    p_.box({r.x + kInset, middle - 23, 14, 46}, {color, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 3});
    if (s_.spool) {
        p_.text(r.x + 41, middle - 11, s_.spool->name, kTitle, at_most(room));
        p_.text(r.x + 41, middle + 11, spool_details(t_, *s_.spool), kSmall, muted(room));
    } else {
        p_.text(r.x + 41, middle, t_(Text::NoSpoolSelected), kTitle, muted(room));
    }
    p_.text(change_x, middle, change, kBody, muted());
    p_.icon(r.right() - 39, middle - 12, icon_forward_24, kWhite, kMutedText);
}

void Screen::spools() {
    const Rect area = subpage(t_(Text::ChangeSpool));
    const std::vector<Spool> none;
    const std::vector<Spool>& all = view_.spools ? *view_.spools : none;
    rows(area, "spools", all.size() + 1, 64,
         [&](std::size_t i) {
             return live_ ? std::optional(Command{Action::ChooseSpool, i < all.size() ? static_cast<int>(i) : -1})
                          : std::nullopt;
         },
         [&](const Rect& r, std::size_t i) {
             const int middle = r.y + r.h / 2;
             const int room = r.w - 41 - 60;
             const bool current = i < all.size() ? s_.spool && s_.spool->id == all[i].id : !s_.spool;
             if (i < all.size()) {
                 p_.box({r.x + kInset, middle - 20, 14, 40},
                        {all[i].color.value_or(kSurfaceSoft), LV_OPA_COVER, kWhite, kSubtleBorder, 1, 3});
                 p_.text(r.x + 41, middle - 11, all[i].name, kTitle, at_most(room));
                 p_.text(r.x + 41, middle + 11, spool_details(t_, all[i]), kSmall, muted(room));
             } else {
                 p_.text(r.x + 41, middle, t_(Text::NoSpool), kTitle, at_most(room));
             }
             if (current) p_.icon(r.right() - 39, middle - 12, icon_check_24, kGreen);
         });
}

// ---- Tune ----

void Screen::tune() {
    const Rect area = subpage(t_(Text::TunePrint));
    if (s_.z_offset_home != ZOffsetHome::None) {
        const ButtonSpec keep{t_(Text::SaveZOffset), {Action::KeepZOffset}, &icon_save_24, ButtonKind::Neutral,
                              live_ && std::abs(s_.z_offset) >= 0.0005};
        const int width = natural_width(keep);
        button({body_.right() - width, body_.y, width, 44}, keep);
    }
    struct Row {
        Dial dial;
        Text label;
        const lv_image_dsc_t& icon;
    };
    std::vector<Row> shown{{Dial::Speed, Text::Speed, icon_speed_24}, {Dial::Flow, Text::Flow, icon_spool_24}};
    if (s_.fan_speed) shown.push_back({Dial::PartFan, Text::PartFan, icon_fan_24});
    shown.push_back({Dial::ZOffset, Text::ZOffset, view_.invert_z ? icon_z_moves_bed_24 : icon_z_moves_nozzle_24});

    const double step = (area.h + kGap) / static_cast<double>(shown.size());
    for (std::size_t i = 0; i < shown.size(); ++i) {
        const auto& [dial, label, icon] = shown[i];
        const int top = area.y + round(step * static_cast<double>(i));
        const Rect r{area.x, top, area.w, area.y + round(step * static_cast<double>(i + 1)) - kGap - top};
        const int middle = r.y + r.h / 2;
        card(r);
        p_.icon(r.x + 13, middle - 12, icon, kWhite);
        p_.text(r.x + 47, middle, t_(label), kTitle, at_most(r.w - 297 - 47 - kGap));

        const auto wanted = view_.wanted_dials.find(dial);
        const double value = wanted != view_.wanted_dials.end() ? wanted->second : dial_value(s_, dial);
        const bool usable = live_ && (dial != Dial::ZOffset || (s_.motion.homed[2] && !is_calibrating(s_)));
        const auto turn = [&](int x, bool up) {
            const Rect at{x, middle - 28, 72, 56};
            const Command command{Action::TurnDial, 2 * static_cast<int>(dial) + up};
            const bool enabled = usable && turn_dial(dial, value, up) != value;
            if (dial == Dial::ZOffset) {
                button(at, {up ? "+" : "-", command, up != view_.invert_z ? &icon_up_24 : &icon_down_24,
                            ButtonKind::Neutral, enabled, &kHeading});
            } else {
                button(at, {"", command, up ? &icon_add_24 : &icon_minus_24, ButtonKind::Neutral, enabled});
            }
        };
        // The right-hand button moves the nozzle, or the bed, up.
        const bool mirrored = dial == Dial::ZOffset && view_.invert_z;
        turn(r.right() - 297, mirrored);
        p_.text(r.right() - 155, middle, dial == Dial::ZOffset ? decimals(value, 3, true) : percentage(value), kValue,
                {kWhite, LV_OPA_COVER, Align::Center});
        turn(r.right() - 85, !mirrored);
    }
}

// ---- Outputs ----

int Screen::output_height(const Output& output) const {
    const bool adjustable =
        output.kind == OutputKind::PartFan || output.kind == OutputKind::Fan || output.kind == OutputKind::Dimmer;
    return adjustable ? 84 : 60;
}

void Screen::outputs() {
    const Rect area = subpage(t_(Text::Outputs));
    card(area);
    p_.begin_scroll({area.x + 1, area.y + 1, area.w - 2, area.h - 2}, "outputs");
    int top = area.y + 1;
    for (std::size_t i = 0; i < s_.outputs.size(); ++i) {
        const Rect row{area.x, top, area.w, output_height(s_.outputs[i])};
        output(row, i);
        p_.box({row.x + 1, row.bottom() - 1, row.w - 2, 1}, {kWhite, kSubtleBorder});
        top = row.bottom();
    }
    p_.end_scroll();
}

bool Screen::lights_up(const Output& output) {
    if (output.kind == OutputKind::Light) return true;
    for (const char* word : {"light", "led", "lamp", "lys"}) {
        if (output.object.find(word) != std::string::npos) return true;
    }
    return false;
}

const lv_image_dsc_t* Screen::output_icon(const Output& output, bool on) {
    if (lights_up(output)) return on ? &icon_bulb_on_24 : &icon_bulb_24;
    const bool pin = output.kind == OutputKind::Switch || output.kind == OutputKind::Dimmer;
    return pin ? &icon_bolt_24 : &icon_fan_24;
}

double Screen::output_value(const Output& output) const {
    const auto wanted = view_.wanted_values.find(output.object);
    return wanted != view_.wanted_values.end() ? wanted->second : output.value;
}

void Screen::output(const Rect& r, std::size_t place) {
    const Output& output = s_.outputs[place];
    const double value = output_value(output);
    const bool usable = live_ && output.known;
    const int middle = r.y + r.h / 2;
    const bool on = value > 0;
    const bool toggles = output.kind == OutputKind::Switch || output.kind == OutputKind::Light;
    const lv_image_dsc_t& icon = *output_icon(output, on);
    const std::string name = output.kind == OutputKind::PartFan ? t_(Text::PartFan) : output.name;

    if (toggles) {
        p_.set_dimmed(!usable);
        p_.box({r.x + 1, r.y, r.w - 2, r.h - 1}, {kSurfaceRaised, LV_OPA_COVER, std::nullopt, 0, 0, 7},
               Command{Action::ToggleOutput, static_cast<int>(place)});
        p_.icon(r.x + kInset, middle - 12, icon, kWhite);
        p_.text(r.x + 51, middle, name, kTitle, at_most(r.w - 51 - 71 - kGap));
        toggle(r.right() - 71, middle, on);
        p_.set_dimmed(false);
        return;
    }
    p_.icon(r.x + kInset, middle - 12, icon, kWhite);
    if (output.kind == OutputKind::Automatic) {
        const std::string automatic = t_(Text::Automatic);
        const int width = kBody.width(automatic);
        p_.text(r.x + 51, middle, name, kTitle, at_most(r.w - 51 - width - kInset - kGap));
        p_.text(r.right() - kInset - width, middle, automatic, kBody, muted());
        return;
    }
    p_.text(r.x + 51, middle, name, kTitle, at_most(132));
    const auto turn = [&](int x, bool up) {
        button({x, middle - 28, 60, 56}, {"", {Action::TurnOutput, 2 * static_cast<int>(place) + up},
                                          up ? &icon_add_24 : &icon_minus_24, ButtonKind::Neutral,
                                          usable && (up ? value < 1 : value > 0)});
    };
    turn(r.x + 193, false);
    const Rect track{r.x + 265, middle - 5, r.w - 265 - 163, 10};
    p_.box(track, {kSurfaceSoft, LV_OPA_COVER, std::nullopt, 0, 0, 2});
    p_.box({track.x, track.y, round(track.w * std::clamp(value, 0.0, 1.0)), track.h},
           {kActionPrimary, LV_OPA_COVER, std::nullopt, 0, 0, 2});
    turn(r.right() - 151, true);
    p_.text(r.right() - kInset, middle, percentage(value), kValue, {kWhite, LV_OPA_COVER, Align::Right});
}

// ---- Macros ----

void Screen::macros() {
    const Rect area = subpage(t_(Text::Macros));
    if (s_.macros.empty()) {
        card(area);
        return message(area, t_(Text::NoMacros));
    }
    p_.begin_scroll(area, "macros");
    for (std::size_t i = 0; i < s_.macros.size(); ++i) {
        const std::vector<Rect> row = cells(area.x, area.y + static_cast<int>(i / 3) * (80 + kGap), area.w, 80, {1, 1, 1});
        button(row[i % 3], {s_.macros[i].label, {Action::RunMacro, static_cast<int>(i)}, nullptr, ButtonKind::Neutral,
                           live_ && !is_calibrating(s_) && !view_.is_pending(Action::StartZCalibration) &&
                               !view_.is_pending(Action::StartScrews) && !view_.is_pending(Action::MeasureScrews)});
    }
    p_.end_scroll();
}

} // namespace alabaster_screen::ui
