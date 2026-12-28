#include "touch/screen.hpp"

#include <algorithm>
#include <cmath>

namespace alabaster_screen::ui {

std::string Screen::percent() const { return std::to_string(static_cast<int>(std::floor(progress(s_) * 100))); }

int Screen::extra_picture_width(int height, int mockup_height) { return std::max(0, height - mockup_height) / 2; }

void Screen::picture(const Rect& area, std::optional<double> printed) {
    const Picture* picture = pictures_.card(area.w, area.h);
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

void Screen::job() {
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
             std::to_string(std::lround(*s_.fan_speed * 100)) + "%", {}, Command{Action::ShowPage, static_cast<int>(Page::Tune)});
    }

    const std::vector<Rect> actions = buttons(body_.x, actions_y, body_.w, 60, {1.3, 1.3, 1});
    if (paused) {
        button(actions[0], {t_(Text::Resume), {Action::Resume}, &icon_play_24, ButtonKind::Primary, live_ && !is_calibrating(s_)});
    } else {
        button(actions[0], {t_(Text::Pause), {Action::Pause}, &icon_pause_24, ButtonKind::Neutral, live_});
    }
    button(actions[1], {t_(Text::Tune), {Action::ShowPage, static_cast<int>(Page::Tune)}, &icon_adjust_24});
    button(actions[2], {t_(Text::Cancel), {Action::Cancel}, &icon_close_24, ButtonKind::Danger, live_});
}

std::string Screen::outcome_line(const LastJob& last) const {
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

std::string Screen::usage_line(const LastJob& last) const {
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

void Screen::result(const Rect& area, const LastJob& last) {
    card(area);
    const int picture_width = 172 + extra_picture_width(area.h, 236);
    picture({area.x + kInset, area.y + kInset, picture_width, area.h - 2 * kInset}, std::nullopt);
    const int x = area.x + kInset + picture_width + 20;
    const int room = area.right() - kInset - x;
    const bool completed = last.outcome == JobState::Complete;
    const bool failed = last.outcome == JobState::Error;
    p_.icon(x, area.y + 15, completed ? icon_check_24 : failed ? icon_warning_24 : icon_stop_24,
            completed ? kGreen : failed ? kDangerText : kOrange);
    p_.text(x + 31, area.y + 27, outcome_line(last), kBody, at_most(room - 31));
    p_.text(x, area.y + 63, display_name(last.filename), kValue, at_most(room));
    p_.text(x, area.y + 99, usage_line(last), kBody, at_most(room));
    const std::vector<Rect> actions = buttons(x, area.bottom() - kInset - 56, room, 56, {1.2, 1});
    button(actions[0], {t_(Text::PrintAgain), {Action::PrintAgain}, &icon_refresh_24, ButtonKind::Neutral,
                        is_idle()});
    button(actions[1], {t_(Text::Close), {Action::CloseResult}, &icon_close_24, ButtonKind::Neutral, live_});
}

void Screen::idle() {
    std::vector<Reading> shown = readings();
    if (shown.size() > 3) shown.resize(3);
    const std::vector<Rect> tiles =
        cells(body_.x, body_.y, body_.w, 92, std::vector<double>(std::max<std::size_t>(1, shown.size()), 1.0));
    for (std::size_t i = 0; i < shown.size(); ++i) tile(tiles[i], shown[i]);

    const int presets_y = body_.bottom() - 56;
    const Rect main{body_.x, body_.y + 92 + kGap, body_.w, presets_y - kGap - (body_.y + 92 + kGap)};
    if (const std::optional<LastJob> last = finished_job(s_); view_.open_result && last) {
        result(main, *last);
    } else if (view_.recent_files && !view_.recent_files->empty()) {
        recent_files(main, *view_.recent_files);
    } else {
        card(main);
        const int picture_width = 172 + extra_picture_width(main.h, 236);
        picture({main.x + kInset, main.y + kInset, picture_width, main.h - 2 * kInset}, std::nullopt);
        const int x = main.x + kInset + picture_width + 20;
        const int room = main.right() - kInset - x;
        p_.text(x, main.y + 63, t_(Text::StartNextPrint), kValue, at_most(room));
        button({x, main.bottom() - kInset - 56, room, 56},
               {t_(Text::ChooseFile), {Action::ShowPage, static_cast<int>(Page::Files)}, &icon_folder_24, ButtonKind::Primary});
    }

    p_.text(body_.x, presets_y + 28, t_(Text::Preheat), kBody, muted(76));
    std::vector<double> shares(preset_count(), 1.0);
    shares.push_back(1.3);
    std::vector<Rect> row = buttons(body_.x + 86, presets_y, body_.w - 86, 56, shares);
    const Rect cooldown = row.back();
    row.pop_back();
    preset_buttons(row);
    cooldown_button(cooldown);
    preset_menu(row);
}

void Screen::recent_files(const Rect& area, const std::vector<GcodeFile>& files) {
    constexpr int kAllFiles = 116;
    constexpr int kPadding = 13;
    constexpr int kNameLine = 21;
    const std::vector<Rect> cards =
        cells(area.x, area.y, area.w - kAllFiles - kGap, area.h, std::vector<double>(files.size(), 1.0));
    const int room = cards.front().w - 2 * kPadding;
    int lines = 1;
    bool split_facts = false;
    for (const GcodeFile& file : files) {
        split_facts |= kBody.width(file_facts(file.metadata)) > room;
        lines = std::max(lines, std::min(2, Painter::count_lines(display_name(file.path), kControl, room)));
    }
    const int facts_y = area.bottom() - 22 - (split_facts ? kNameLine : 0);
    const int name_y = facts_y - 23 - (lines - 1) * kNameLine;
    for (std::size_t i = 0; i < files.size(); ++i) {
        const Rect& r = cards[i];
        card(r, Command{Action::OpenRecentFile, static_cast<int>(i)});
        const Rect frame{r.x + kPadding, r.y + 10, room, name_y - 16 - (r.y + 10)};
        const auto centred = [&](const lv_image_dsc_t& image) {
            return std::pair{frame.x + (frame.w - static_cast<int>(image.header.w)) / 2,
                             frame.y + (frame.h - static_cast<int>(image.header.h)) / 2};
        };
        if (const lv_image_dsc_t* image = pictures_.file(files[i], frame.w, frame.h)) {
            const auto [x, y] = centred(*image);
            p_.picture(x, y, *image);
        } else {
            const auto [x, y] = centred(icon_print_96);
            p_.icon(x, y, icon_print_96, kWhite, kSubtleBorder);
        }
        p_.paragraph(frame.x, name_y, room, kNameLine, lines, display_name(files[i].path), kControl, {});
        const FileMetadata& data = files[i].metadata;
        if (split_facts) {
            p_.text(frame.x, facts_y, data.estimated_time ? format_duration(t_, *data.estimated_time) : "", kBody, at_most(room));
            p_.text(frame.x, facts_y + kNameLine, filament_amount(data), kBody, at_most(room));
        } else {
            p_.text(frame.x, facts_y, file_facts(data), kBody, at_most(room));
        }
    }
    stacked_button({area.right() - kAllFiles, area.y, kAllFiles, area.h},
                   {t_(Text::AllFiles), {Action::ShowPage, static_cast<int>(Page::Files)}, &icon_folder_24});
}

} // namespace alabaster_screen::ui
