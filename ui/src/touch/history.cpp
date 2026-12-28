#include "touch/screen.hpp"

#include <algorithm>
#include <cstdio>

namespace alabaster_screen::ui {

Screen::Outcome Screen::outcome(const PastPrint& print) const {
    switch (print.outcome) {
    case JobState::Complete: return {t_(Text::PrintFinished), &icon_check_24, kGreen};
    case JobState::Cancelled: return {t_(Text::PrintCancelled), &icon_close_24, kWhite};
    default: return {t_(Text::PrintFailed), &icon_warning_24, kCautionText};
    }
}

/** "42 g ABS", or "34 of 96 g ABS" for a print that stopped early. */
std::string Screen::filament_used(const PastPrint& print) const {
    const auto grams = filament_grams(print.metadata, print.filament_used);
    if (!grams) {
        if (print.filament_used <= 0) return {};
        std::string text = std::to_string(std::lround(print.filament_used / 1000)) + " m";
        return print.metadata.filament_type.empty() ? text : text + " " + print.metadata.filament_type;
    }
    std::string text = std::to_string(std::lround(*grams)) + " g";
    const auto& total = print.metadata.filament_weight_total;
    if (print.outcome != JobState::Complete && total) {
        text = format(t_(Text::UsedOf), {{"used", std::to_string(std::lround(*grams))},
                                         {"amount", std::to_string(std::lround(*total)) + " g"}});
    }
    return print.metadata.filament_type.empty() ? text : text + " " + print.metadata.filament_type;
}

std::string Screen::started_at(const PastPrint& print) const {
    if (!view_.describe_time || !view_.clock_time) return {};
    const std::string day = view_.describe_time(print.started);
    const std::string time = view_.clock_time(print.started);
    const bool has_time = day.size() >= time.size() && day.compare(day.size() - time.size(), time.size(), time) == 0;
    return has_time ? day : day + " " + time;
}

void Screen::history() {
    constexpr int kRow = 84;
    const Rect area = subpage(t_(Text::History));
    const PrintHistory none;
    const PrintHistory& history = view_.history ? *view_.history : none;
    if (history.prints.empty()) {
        card(area);
        return message(area, t_(history.loaded ? Text::NoHistory : Text::LoadingHistory));
    }
    if (history.total_prints > 0) {
        char length[24];
        const double metres = history.total_filament / 1000;
        std::snprintf(length, sizeof length, metres >= 1000 ? "%.1f km" : "%.0f m", metres >= 1000 ? metres / 1000 : metres);
        p_.text(body_.right(), body_.y + 22,
                format(t_(Text::HistoryTotals), {{"count", std::to_string(history.total_prints)},
                                                {"hours", std::to_string(std::lround(history.total_time / 3600))},
                                                {"length", length}}),
                kBody, {kWhite, LV_OPA_COVER, Align::Right});
    }
    const std::size_t shown = history.prints.size();
    rows(area, "history", shown + history.more, kRow,
         [&](std::size_t i) {
             return i < shown ? Command{Action::OpenPastPrint, static_cast<int>(i)} : Command{Action::ShowMoreHistory};
         },
         [&](const Rect& r, std::size_t i) {
             if (i < shown) {
                 past_print_row(r, history.prints[i]);
             } else {
                 p_.text(r.x + r.w / 2, r.y + r.h / 2, t_(Text::ShowMore), kControl, {kWhite, LV_OPA_COVER, Align::Center});
             }
         });
}

void Screen::past_print_row(const Rect& r, const PastPrint& print) {
    row_picture({r.x + kInset, r.y + 10, kRowPictureSize, kRowPictureSize}, print.file());
    const Outcome result = outcome(print);
    const std::string when = started_at(print);
    const int side = std::max(kIcon + 6 + kTitle.width(result.label), kBody.width(when));
    const int right = r.right() - 51;
    const int x = r.x + 91;
    const int room = right - side - 2 * kGap - x;
    p_.text(x, r.y + 30, display_name(print.filename), kTitle, at_most(room));
    std::string facts = format_duration(t_, print.print_duration);
    if (const std::string used = filament_used(print); !used.empty()) facts += ", " + used;
    p_.text(x, r.y + 55, facts, kBody, at_most(room));
    p_.icon(right - kTitle.width(result.label) - 6 - kIcon, r.y + 18, *result.icon, result.color);
    p_.text(right, r.y + 30, result.label, kTitle, {result.color, LV_OPA_COVER, Align::Right});
    p_.text(right, r.y + 55, when, kBody, {kWhite, kMutedText, Align::Right});
    p_.icon(r.right() - 39, r.y + 30, icon_forward_24, kWhite, kMutedText);
}

void Screen::past_print() {
    const PastPrint* print = view_.history ? view_.history->find(view_.choices.past_print) : nullptr;
    if (print == nullptr) return;
    const int actions_y = body_.bottom() - 60;
    const int height = actions_y - kGap - body_.y;
    const Rect left{body_.x, body_.y, 280 + extra_picture_width(height, 334), height};
    card(left);
    if (print->file_exists) {
        picture({left.x + kInset, left.y + kInset, left.w - 2 * kInset, left.h - 2 * kInset}, std::nullopt);
    } else {
        message(left, t_(Text::NoPicture));
    }

    const Rect right{left.right() + kGap, body_.y, body_.w - left.w - kGap, height};
    card(right);
    const int x = right.x + kInset;
    const int room = right.w - 2 * kInset;
    const std::string name = display_name(print->filename);
    const int lines = std::min(3, Painter::count_lines(name, kHeading, room));
    p_.paragraph(x, right.y + 28, room, 30, lines, name, kHeading, {});

    int middle = right.y + 66 + (lines - 1) * 30;
    const auto fact = [&](Text label, const std::string& value, Color color, const lv_image_dsc_t* icon) {
        if (value.empty()) return;
        const int width = p_.text(x + room, middle, value, kTitle, {color, LV_OPA_COVER, Align::Right, room - 110});
        if (icon) p_.icon(x + room - width - 6 - kIcon, middle - 12, *icon, color);
        p_.text(x, middle, t_(label), kBody, muted(room - width - kGap));
        middle += 34;
    };
    const Outcome result = outcome(*print);
    fact(Text::Result, result.label, result.color, result.icon);
    fact(Text::Started, started_at(*print), kWhite, nullptr);
    fact(Text::PrintTime, format_duration(t_, print->print_duration), kWhite, nullptr);
    fact(Text::Filament, filament_used(*print), kWhite, nullptr);
    if (!print->file_exists) {
        const std::string text = t_(Text::FileGone);
        const int gone_lines = std::min(2, Painter::count_lines(text, kBody, room - 34));
        const int gone = right.bottom() - 28 - (gone_lines - 1) * kBodyLine;
        p_.icon(x, gone - 12, icon_warning_24, kCautionText);
        p_.paragraph(x + 34, gone, room - 34, kBodyLine, gone_lines, text, kBody, {});
    }

    const std::vector<Rect> actions = buttons(body_.x, actions_y, body_.w, 60, {1, 1, 1.6});
    button(actions[0], {t_(Text::Back), {Action::Back}, &icon_back_24});
    button(actions[1], {t_(Text::Remove), {Action::RemovePastPrint}, &icon_trash_24, ButtonKind::Neutral, live_});
    button(actions[2], {t_(Text::PrintAgain), {Action::RepeatPastPrint}, &icon_refresh_24, ButtonKind::Primary,
                        print->file_exists && is_idle()});
}

} // namespace alabaster_screen::ui
