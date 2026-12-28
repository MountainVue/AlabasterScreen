#include "touch/screen.hpp"

#include <algorithm>
#include <cstdio>
#include <iterator>

namespace alabaster_screen::ui {

namespace {

std::string number(const char* pattern, double value) {
    char text[32];
    std::snprintf(text, sizeof text, pattern, value);
    return text;
}

std::string axis_letter(std::size_t axis) { return axis == 0 ? "X" : "Y"; }

} // namespace

double Screen::shaper_frequency(std::size_t axis) const {
    const auto wanted = view_.wanted_values.find(shaper_key(axis));
    return wanted != view_.wanted_values.end() ? wanted->second : s_.shaper.axes[axis].frequency;
}

void Screen::input_shaper() {
    constexpr int kFoot = 60;
    const std::string title = t_(Text::InputShaper);
    const Rect area = subpage(title);
    const bool measuring = s_.shaper.measuring();
    if (has_active_job(s_)) {
        p_.text(body_.right(), body_.y + 22, t_(Text::UpdatesWait), kBody, {kWhite, LV_OPA_COVER, Align::Right});
    }
    const Rect foot{area.x, area.bottom() - kFoot, area.w, kFoot};
    Rect above{area.x, area.y, area.w, foot.y - kGap - area.y};
    if (!measuring) above = unsaved_results(above);

    const std::vector<Rect> cards = cells(above.x, above.y, above.w, above.h, {1, 1});
    for (std::size_t axis = 0; axis < cards.size(); ++axis) shaper_card(cards[axis], axis);

    if (measuring) {
        card(foot);
        p_.icon(foot.x + kInset, foot.y + 18, icon_warning_24, kCautionText);
        p_.text(foot.x + kInset + 34, foot.y + 30, t_(Text::MeasuringCannotStop), kBody, at_most(foot.w - 2 * kInset - 34));
    } else if (s_.shaper.can_measure) {
        const bool homed = all_homed(s_);
        std::vector<Rect> actions = buttons(foot.x, foot.y, foot.w, foot.h,
                                            homed ? std::vector<double>{1, 1, 1} : std::vector<double>{1.6, 1, 1, 1.2});
        if (!homed) {
            button(actions.front(), home_all());
            actions.erase(actions.begin());
        }
        const auto measure = [&](std::size_t place, const std::string& label, ShaperAxes axes, ButtonKind kind) {
            button(actions[place], {label, {Action::AskMeasureShaper, static_cast<int>(axes)}, nullptr, kind, may_calibrate()});
        };
        measure(0, format(t_(Text::MeasureAxis), {{"axis", "X"}}), ShaperAxes::X, ButtonKind::Neutral);
        measure(1, format(t_(Text::MeasureAxis), {{"axis", "Y"}}), ShaperAxes::Y, ButtonKind::Neutral);
        measure(2, t_(Text::MeasureBoth), ShaperAxes::Both, s_.config_pending ? ButtonKind::Neutral : ButtonKind::Primary);
    } else {
        card(foot);
        p_.text(foot.x + kInset, foot.y + 30, t_(Text::NeedsAccelerometer), kBody, at_most(foot.w - 2 * kInset));
    }
}

void Screen::shaper_card(const Rect& r, std::size_t place) {
    using Phase = alabaster_screen::ShaperAxis::Phase;
    const alabaster_screen::ShaperAxis& axis = s_.shaper.axes[place];
    const bool measuring = s_.shaper.measuring();
    const bool settable = is_idle() && s_.shaper.present;
    card(r, settable ? std::optional(Command{Action::OpenShaperAxis, static_cast<int>(place)}) : std::nullopt);
    const int x = r.x + kInset;
    const int room = r.w - 2 * kInset;
    p_.icon(x, r.y + 13, icon_chart_bars_24, kActionPrimary);
    p_.text(x + 34, r.y + 25, format(t_(Text::AxisName), {{"axis", axis_letter(place)}}), kTitle, at_most(room - 68));
    if (settable) p_.icon(r.right() - kInset - kIcon, r.y + 13, icon_edit_24, kWhite, kMutedText);

    constexpr int kBigMiddle = 68;
    const int middle = r.y + kBigMiddle;
    if (axis.phase == Phase::Waiting) {
        p_.text(x, middle, t_(Text::Waiting), kTitle, muted(room));
        return;
    }
    if (measuring && axis.phase != Phase::Idle) {
        const int hertz = s_.shaper.testing_frequency;
        const bool shaking = axis.phase == Phase::Testing;
        p_.text(x, middle, !shaking ? std::string(t_(Text::Calculating)) : hertz > 0 ? std::to_string(hertz) + " Hz" : t_(Text::StartingUp),
                kBig, at_most(room));
        // Klipper sweeps from 5 to about 135 Hz.
        const double part = shaking ? std::clamp((hertz - 5) / 130.0, 0.0, 1.0) : 1.0;
        p_.box({x, middle + 32, room, 8}, {kSurfaceCanvas, LV_OPA_COVER, std::nullopt, 0, 0, 4});
        if (part > 0) p_.box({x, middle + 32, std::max(8, round(room * part)), 8}, {kActionPrimary, LV_OPA_COVER, std::nullopt, 0, 0, 4});
        return;
    }
    const double frequency = shaper_frequency(place);
    if (frequency <= 0) {
        p_.text(x, middle, t_(Text::Off), kBig, at_most(room));
        return;
    }
    const int width = p_.text(x, middle, axis.type, kBig, at_most(room));
    p_.text(x + width + 14, middle + 3, number("%.1f Hz", frequency), kValue, at_most(room - width - 14));
    int line = middle + 41;
    const auto fact = [&](Text label, const std::optional<double>& value, const char* pattern) {
        if (!value) return;
        p_.text(x, line, t_(label), kBody, muted());
        p_.text(r.right() - kInset, line, number(pattern, *value), kTitle, {kWhite, LV_OPA_COVER, Align::Right});
        line += 26;
    };
    fact(Text::VibrationLeft, axis.fit.vibration, "%.1f%%");
    fact(Text::MaxAcceleration, axis.fit.max_acceleration, "%.0f mm/s\u00b2");
}

void Screen::shaper_axis() {
    constexpr int kTypes = 52;
    constexpr int kNote = 56;
    const std::size_t place = view_.choices.shaper_axis;
    const Rect area = subpage(format(t_(Text::AxisName), {{"axis", axis_letter(place)}}));
    const bool usable = is_idle() && s_.shaper.present;

    const std::vector<std::string> types(kShaperTypes.begin(), kShaperTypes.end());
    const auto chosen = std::find(types.begin(), types.end(), s_.shaper.axes[place].type);
    p_.set_dimmed(!usable || view_.is_pending(Action::ChooseShaper));
    segments({area.x, area.y, area.w, kTypes}, types, static_cast<std::size_t>(chosen - types.begin()), Action::ChooseShaper);
    p_.set_dimmed(false);

    const Rect note{area.x, area.bottom() - kNote, area.w, kNote};
    const Rect steps{area.x, note.y - kGap - kTypes, area.w, kTypes};
    const Rect dial{area.x, area.y + kTypes + kGap, area.w, steps.y - 2 * kGap - area.y - kTypes};
    card(dial);
    const int middle = dial.y + dial.h / 2;
    constexpr int kTurn = 84;
    constexpr int kReading = 270;
    const double value = shaper_frequency(place);
    const double step = kShaperSteps[view_.choices.shaper_step];
    const auto turn = [&](int x, bool up) {
        button({x, dial.y + kInset, kTurn, dial.h - 2 * kInset},
               {"", {Action::TurnShaperFrequency, up}, up ? &icon_add_24 : &icon_minus_24, ButtonKind::Neutral,
                usable && turn_shaper_frequency(value, step, up) != value});
    };
    const int up_x = dial.right() - kInset - kTurn;
    const int down_x = up_x - kReading - 2 * kGap - kTurn;
    p_.text(dial.x + kInset, middle, t_(Text::Frequency), kTitle, at_most(down_x - dial.x - kInset - kGap));
    turn(down_x, false);
    p_.text(up_x - kGap - kReading / 2, middle, number("%.1f Hz", value), kHero, {kWhite, LV_OPA_COVER, Align::Center, kReading});
    turn(up_x, true);

    p_.text(steps.x, steps.y + kTypes / 2, t_(Text::StepHz), kBody, muted(88));
    std::vector<std::string> labels;
    for (double hertz : kShaperSteps) labels.push_back(number("%g", hertz));
    segments({steps.x + 98, steps.y, steps.w - 98, kTypes}, labels, view_.choices.shaper_step, Action::ChooseShaperStep);

    card(note);
    const int room = note.w - 2 * kInset;
    const std::string text = t_(Text::ShaperTemporary);
    const int lines = std::min(2, Painter::count_lines(text, kBody, room));
    p_.paragraph(note.x + kInset, note.y + kNote / 2 - (lines - 1) * 10, room, 20, lines, text, kBody, {});
}

} // namespace alabaster_screen::ui
