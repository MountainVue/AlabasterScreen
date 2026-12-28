#include "touch/screen.hpp"

#include <cmath>
#include <cstdio>

namespace alabaster_screen::ui {

namespace {

/** "0.05", "1.4", "5" */
std::string short_number(double value) {
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%.2f", value);
    std::string text = buffer;
    text.erase(text.find_last_not_of('0') + 1);
    if (text.back() == '.') text.pop_back();
    return text;
}

} // namespace

void Screen::z_offset() {
    const Rect area = subpage(t_(Text::ZOffset));
    if (s_.z_calibration.active) return paper_test(area);

    constexpr int kButton = 60;
    const bool starting = view_.is_pending(Action::StartZCalibration);
    const Rect start{area.x, area.bottom() - kButton, area.w, kButton};
    const Rect guide = unsaved_results({area.x, area.y, area.w, start.y - kGap - area.y});
    card(guide);
    if (starting) {
        message(guide, t_(Text::FindingBed));
    } else {
        numbered_steps(guide, {t_(Text::PaperClean), t_(Text::PaperStart),
                               t_(view_.invert_z ? Text::PaperRaise : Text::PaperLower)});
    }
    calibration_button(start, {t_(Text::StartCalibration), {Action::StartZCalibration}, &icon_play_24,
                               s_.config_pending ? ButtonKind::Neutral : ButtonKind::Primary, may_calibrate()});
}

Rect Screen::unsaved_results(const Rect& area) {
    if (!s_.config_pending) return area;
    constexpr int kRow = 84;
    const Rect row{area.x, area.bottom() - kRow, area.w, kRow};
    card(row);
    const ButtonSpec save{t_(Text::SaveAndRestart), {Action::SaveConfig}, &icon_save_24, ButtonKind::Primary, is_idle()};
    const int width = natural_width(save);
    button({row.right() - kInset - width, row.y + 14, width, 56}, save);
    const int room = row.w - 2 * kInset - width - kGap;
    const std::string text = t_(Text::ConfigPending);
    const int lines = std::min(3, Painter::count_lines(text, kBody, room));
    p_.paragraph(row.x + kInset, row.y + row.h / 2 - (lines - 1) * kBodyLine / 2, room, kBodyLine, lines, text, kBody, colored(kWhite));
    return {area.x, area.y, area.w, area.h - kRow - kGap};
}

void Screen::numbered_steps(const Rect& r, const std::vector<std::string>& steps) {
    constexpr int kNumber = 34;
    const double height = r.h / static_cast<double>(steps.size());
    const int room = r.w - 2 * kInset - kNumber;
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const int middle = r.y + round(height * (static_cast<double>(i) + 0.5));
        const int lines = std::min(2, Painter::count_lines(steps[i], kTitle, room));
        p_.text(r.x + kInset, middle, std::to_string(i + 1), kValue, colored(kActionPrimary));
        p_.paragraph(r.x + kInset + kNumber, middle - (lines - 1) * kBodyLine / 2, room, kBodyLine, lines, steps[i], kTitle, colored(kWhite));
    }
}

void Screen::paper_test(const Rect& area) {
    constexpr int kSide = 250;
    constexpr int kButton = 60;
    const Rect finish{area.x, area.bottom() - kButton, area.w, kButton};
    const int steps_y = finish.y - kGap - 52;
    const Rect left{area.x, area.y, area.w - kSide - kGap, steps_y - kGap - area.y};
    const bool ending = view_.is_pending(Action::AcceptZ) || view_.is_pending(Action::AbortZ);
    const bool usable = live_ && !ending && !view_.is_pending(Action::MovePaperTest);

    card(left);
    const std::string hint = t_(Text::PaperHint);
    const int room = left.w - 2 * kInset;
    const int lines = std::min(3, Painter::count_lines(hint, kBody, room));
    const int block = 30 + 60 + 14 + lines * kBodyLine;
    const int top = left.y + (left.h - block) / 2;
    p_.text(left.x + kInset, top + 15, t_(Text::NozzleHeight), kControl, muted(room));
    char height[16] = "?";
    if (s_.z_calibration.height) {
        // Without the sum, a hair below 0 reads "-0.00".
        std::snprintf(height, sizeof height, "%.2f", std::round(*s_.z_calibration.height * 100) / 100 + 0.0);
    }
    p_.text(left.x + kInset, top + 60, std::string(height) + " mm", kHero, at_most(room));
    p_.paragraph(left.x + kInset, top + 104 + kBodyLine / 2, room, kBodyLine, lines, hint, kBody, colored(kWhite));

    const double step = kPaperSteps[view_.choices.paper_step];
    const int half = (left.h - kGap) / 2;
    const auto move = [&](int y, int h, bool closer) {
        const std::string length = short_number(std::abs(paper_distance(s_, step, closer)));
        // On a printer whose bed moves, "closer" is the bed coming up.
        const lv_image_dsc_t& icon = closer != view_.invert_z ? icon_down_24 : icon_up_24;
        button({left.right() + kGap, y, kSide, h}, {format(t_(closer ? Text::PaperCloser : Text::PaperAway), {{"length", length}}),
                                                  {Action::MovePaperTest, closer}, &icon, ButtonKind::Neutral, usable});
    };
    move(left.y, half, view_.invert_z);
    move(left.bottom() - half, half, !view_.invert_z);

    p_.text(area.x, steps_y + 26, t_(Text::StepMm), kBody, muted(88));
    std::vector<std::string> labels;
    for (double value : kPaperSteps) labels.push_back(short_number(value));
    segments({area.x + 98, steps_y, area.w - 98, 52}, labels, view_.choices.paper_step, Action::ChoosePaperStep);

    const std::vector<Rect> actions = buttons(finish.x, finish.y, finish.w, finish.h, {1, 2});
    button(actions[0], {t_(Text::Cancel), {Action::AbortZ}, nullptr, ButtonKind::Neutral, live_ && !ending});
    button(actions[1], {t_(Text::AcceptHeight), {Action::AcceptZ}, &icon_check_24, ButtonKind::Primary, usable});
}

} // namespace alabaster_screen::ui
