#include "touch/screen.hpp"

#include <algorithm>

namespace alabaster_screen::ui {

std::string Screen::notice_title(const Notice& notice) const {
    if (notice.kind == Notice::Kind::Update) return format(t_(Text::NewVersion), {{"name", notice.source}});
    return notice.title.empty() ? notice.source : notice.title;
}

std::string Screen::notice_text(const Notice& notice) const {
    if (notice.kind == Notice::Kind::Update) {
        const UpdateSource* source = view_.updates ? screen_update(*view_.updates) : nullptr;
        return source ? update_versions(*source) : "";
    }
    if (notice.kind != Notice::Kind::FailedComponent) return notice.text;
    return format(t_(Text::ComponentFailed), {{"name", notice.text}});
}

std::string Screen::notice_origin(const Notice& notice) const {
    const std::string when = view_.describe_time && notice.date > 0 ? view_.describe_time(notice.date) : "";
    return when.empty() ? notice.source : notice.source + ", " + when;
}

void Screen::notices() {
    constexpr int kHeadingRow = 40;
    constexpr int kRow = 76;
    const Rect area = subpage(t_(Text::Notices));
    if (!view_.notices || view_.notices->empty()) {
        card(area);
        const int center = area.x + area.w / 2;
        const int middle = area.y + area.h / 2;
        p_.icon(center - kIcon / 2, middle - 32, icon_check_24, kGreen);
        p_.text(center, middle + 14, t_(Text::NoNotices), kTitle, {kWhite, LV_OPA_COVER, Align::Center});
        return;
    }
    const std::vector<Notice>& all = *view_.notices;
    p_.begin_scroll(area, "notices");
    int top = area.y;
    for (const bool warnings : {true, false}) {
        std::vector<std::size_t> places;
        for (std::size_t i = 0; i < all.size(); ++i) {
            if (all[i].is_warning() == warnings) places.push_back(i);
        }
        if (places.empty()) continue;
        p_.text(area.x + 2, top + kHeadingRow / 2, t_(warnings ? Text::Warnings : Text::News), kControl, muted());
        top += kHeadingRow;
        for (const std::size_t place : places) {
            const Notice& notice = all[place];
            const Rect r{area.x, top, area.w, kRow - 6};
            card(r, Command{Action::OpenNotice, static_cast<int>(place)});
            const int middle = r.y + r.h / 2;
            const int x = r.x + kInset + kIcon + 12;
            const int room = r.right() - kInset - kIcon - 12 - x;
            const bool update = notice.kind == Notice::Kind::Update;
            p_.icon(r.x + kInset, middle - 12, warnings ? icon_warning_24 : update ? icon_system_update_24 : icon_bell_24,
                    warnings ? kCautionText : kActionPrimary);
            const std::string text = notice_text(notice);
            p_.text(x, middle - 12, notice_title(notice), kTitle, at_most(room));
            p_.text(x, middle + 13, warnings || update ? text.substr(0, text.find('\n')) : notice_origin(notice), kBody, at_most(room));
            p_.icon(r.right() - kInset - kIcon, middle - 12, icon_forward_24, kWhite, kMutedText);
            top += kRow;
        }
    }
    p_.end_scroll();
}

void Screen::notice_details() {
    constexpr int kFoot = 60;
    constexpr int kLine = 24;
    constexpr int kManyLines = 200;
    if (!view_.notices) return;
    const auto found = std::find_if(view_.notices->begin(), view_.notices->end(),
                                    [&](const Notice& n) { return n.id == view_.choices.notice; });
    if (found == view_.notices->end()) return;
    const Notice& notice = *found;
    const bool warning = notice.is_warning();
    const Rect area = subpage(t_(warning ? Text::Warning : Text::News));
    const Rect foot{area.x, area.bottom() - kFoot, area.w, kFoot};
    const Rect sheet{area.x, area.y, area.w, foot.y - kGap - area.y};
    card(sheet);

    const Rect inside{sheet.x + 1, sheet.y + 1, sheet.w - 2, sheet.h - 2};
    const int x = sheet.x + kInset;
    const int room = sheet.w - 2 * kInset;
    p_.begin_scroll(inside, "notice " + notice.id);
    const std::string title = notice_title(notice);
    const int title_lines = std::min(4, Painter::count_lines(title, kHeading, room - 34));
    p_.icon(x, inside.y + 14, warning ? icon_warning_24 : icon_bell_24, warning ? kCautionText : kActionPrimary);
    p_.paragraph(x + 34, inside.y + 26, room - 34, 28, title_lines, title, kHeading, {});
    int middle = inside.y + 26 + title_lines * 28 + 6;
    if (!notice.title.empty()) {
        p_.text(x, middle, notice_origin(notice), kBody, muted(room));
        middle += 34;
    }
    const std::string text = notice_text(notice);
    const int lines = std::min(kManyLines, Painter::count_lines(text, kControl, room));
    p_.paragraph(x, middle, room, kLine, lines, text, kControl, {});
    middle += lines * kLine + 10;
    if (!notice.url.empty()) {
        p_.text(x, middle, t_(Text::ReadMore), kBody, muted(room));
        const int url_lines = std::min(6, Painter::count_lines(notice.url, kTitle, room));
        p_.paragraph(x, middle + 26, room, 26, url_lines, notice.url, kTitle, {});
        middle += 26 + url_lines * 26;
    }
    p_.box({inside.x, middle - 12, inside.w, 12}, {});
    p_.end_scroll();

    if (warning) {
        card(foot);
        const std::string ends = format(t_(Text::WarningEnds), {{"name", notice.source}});
        const int ends_lines = std::min(2, Painter::count_lines(ends, kBody, foot.w - 2 * kInset));
        p_.paragraph(foot.x + kInset, foot.y + kFoot / 2 - (ends_lines - 1) * 10, foot.w - 2 * kInset, 20, ends_lines, ends, kBody, {});
    } else {
        button(foot, {t_(Text::Dismiss), {Action::DismissNotice}, &icon_check_24, ButtonKind::Neutral, reached()});
    }
}

} // namespace alabaster_screen::ui
