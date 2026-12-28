#include "touch/screen.hpp"

#include <algorithm>

namespace alabaster_screen::ui {

bool Screen::can_send() const {
    return live_ && can_send_gcode(s_) && !(view_.updates && view_.updates->installing) &&
           !view_.is_pending(Action::ConfirmStart) && !view_.is_pending(Action::ConfirmRepeatPastPrint) &&
           !view_.is_pending(Action::PrintFile) &&
           !view_.is_pending(Action::StartZCalibration);
}

void Screen::console() {
    constexpr int kInput = 56;
    constexpr int kLine = 22;
    constexpr int kBetween = 8;
    constexpr int kCommandRow = 44;
    constexpr int kMostLines = 20;
    constexpr int kMarker = 54;
    constexpr int kText = kMarker + 28;

    const Rect area = subpage(t_(Text::Console));
    const Rect log{area.x, area.y, area.w, area.h - kInput - kGap};
    const bool usable = can_send();
    card(log);
    if (view_.console == nullptr || view_.console->lines().empty()) {
        message(log, t_(Text::ConsoleEmpty));
    } else {
        const Rect inside{log.x + 1, log.y + 1, log.w - 2, log.h - 2};
        const int left = log.x + kInset;
        const int room = log.w - 2 * kInset - kText;
        p_.begin_log(inside, "console " + std::to_string(view_.choices.newest));
        int top = inside.y + kBetween / 2;
        for (const ConsoleLine& line : view_.console->lines()) {
            const bool command = line.kind == ConsoleLine::Kind::Command;
            const bool error = line.kind == ConsoleLine::Kind::Error;
            const Face& face = command ? kControl : kBody;
            const int lines = std::min(kMostLines, Painter::count_lines(line.text, face, room));
            const bool reusable = command && usable;
            const int height = std::max(lines * kLine + kBetween, reusable ? kCommandRow : 0);
            const int first = top + (height - lines * kLine) / 2 + kLine / 2;
            if (reusable) {
                p_.box({inside.x, top, inside.w, height}, {kSurfaceRaised, LV_OPA_COVER, std::nullopt, 0, 0, 7},
                       Command{Action::ReuseGcode, line.id});
            }
            const Color color = error ? kCautionText : reusable ? kActionPrimary : kWhite;
            if (view_.clock_time) p_.text(left, first, view_.clock_time(line.time), kBody, muted());
            if (error) p_.icon(left + kMarker - 2, first - kIcon / 2, icon_warning_24, color);
            if (command) p_.text(left + kMarker, first, ">", face, colored(color));
            p_.paragraph(left + kText, first, room, kLine, lines, line.text, face, colored(color));
            top += height;
        }
        p_.end_scroll();
        if (p_.away_from_end()) {
            const ButtonSpec newest{t_(Text::Newest), {Action::ShowNewest}, &icon_down_24};
            const int width = natural_width(newest);
            button({log.right() - 12 - width, log.bottom() - 12 - 48, width, 48}, newest);
        }
    }

    const Rect input{area.x, area.bottom() - kInput, area.w, kInput};
    const int middle = input.y + input.h / 2;
    if (live_ && (is_calibrating(s_) || has_active_job(s_))) {
        card(input);
        p_.icon(input.x + kInset, middle - kIcon / 2, icon_lock_24, kWhite, kMutedText);
        p_.text(input.x + kInset + kIcon + kGap, middle,
                t_(is_calibrating(s_) ? Text::SendingWaitsCalibration : Text::SendingWaits), kBody,
                at_most(input.w - 2 * kInset - kIcon - kGap));
        return;
    }
    p_.set_dimmed(!usable);
    p_.box(input, {kSurfaceCanvas, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 4}, Command{Action::TypeGcode});
    p_.text(input.x + kInset, middle, t_(Text::SendGcode), kControl, muted());
    p_.icon(input.right() - kInset - kIcon, middle - kIcon / 2, icon_edit_24, kWhite, kMutedText);
    p_.set_dimmed(false);
}

} // namespace alabaster_screen::ui
