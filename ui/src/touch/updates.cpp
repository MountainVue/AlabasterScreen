#include "touch/screen.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace alabaster_screen::ui {

std::string Screen::update_name(const std::string& id) const {
    if (id == "system") return t_(Text::SystemPackages);
    std::string name = id;
    if (!name.empty() && name[0] >= 'a' && name[0] <= 'z') name[0] = static_cast<char>(name[0] - 'a' + 'A');
    return name;
}

std::string Screen::update_versions(const UpdateSource& source) const {
    if (source.packages > 0) return format(t_(Text::PackageUpdates), {{"count", std::to_string(source.packages)}});
    if (source.state != UpdateState::Available) return source.version;
    if (source.remote_version != source.version) {
        return format(t_(Text::VersionChange), {{"from", source.version}, {"to", source.remote_version}});
    }
    return source.version + ", " + format(t_(Text::NewChanges), {{"count", std::to_string(source.commits_behind)}});
}

bool Screen::can_install() const {
    return live_ && view_.updates && !view_.updates->installing && can_install_updates(s_) && !moving();
}

void Screen::updates() {
    constexpr int kHeadingRow = 56;
    constexpr int kButton = 44;
    const Rect area = subpage(t_(Text::Updates));
    const Updates none;
    const Updates& updates = view_.updates ? *view_.updates : none;

    std::string status;
    if (updates.installing) {
        status = t_(Text::Updating);
        if (!updates.output.empty()) status += ": " + updates.output;
    } else if (has_active_job(s_)) {
        status = t_(Text::UpdatesWait);
    }
    const int back = natural_width({t_(Text::Back), {Action::Back}, &icon_back_24});
    const int room = body_.w - back - 16 - kTitle.width(t_(Text::Updates)) - 2 * kGap;
    p_.text(body_.right(), body_.y + kButton / 2, status, kBody, {kWhite, LV_OPA_COVER, Align::Right, room});

    if (updates.sources.empty()) {
        card(area);
        return message(area, t_(updates.loaded ? Text::NoUpdateSources : Text::LoadingUpdates));
    }

    p_.begin_scroll(area, "updates");
    int top = area.y;
    for (const bool mountainvue : {true, false}) {
        std::vector<std::size_t> places;
        for (std::size_t i = 0; i < updates.sources.size(); ++i) {
            if (updates.sources[i].mountainvue == mountainvue) places.push_back(i);
        }
        if (places.empty()) continue;

        const bool checking = updates.is_checking(mountainvue);
        const ButtonSpec check{t_(checking ? Text::Checking : Text::CheckUpdates), {Action::CheckUpdates, mountainvue},
                               &icon_refresh_24, ButtonKind::Neutral,
                               live_ && !checking && !updates.installing && can_check_updates(s_)};
        const int width = natural_width(check);
        button({area.right() - width, top + (kHeadingRow - kButton) / 2, width, kButton}, check);
        p_.text(area.x + 2, top + kHeadingRow / 2, mountainvue ? "MountainVue" : t_(Text::OtherSoftware), kControl,
                muted(area.w - width - kGap));
        top += kHeadingRow;

        card({area.x, top, area.w, static_cast<int>(places.size()) * kUpdateRow});
        for (const std::size_t place : places) {
            if (place != places.front()) p_.box({area.x + 1, top, area.w - 2, 1}, {kWhite, kSubtleBorder});
            update_row({area.x, top, area.w, kUpdateRow}, updates, place);
            top += kUpdateRow;
        }
        top += kGap;
    }
    p_.end_scroll();
}

void Screen::update_row(const Rect& r, const Updates& updates, std::size_t place) {
    const UpdateSource& source = updates.sources[place];
    const int middle = r.y + r.h / 2;
    const int right = r.right() - kInset;
    const auto checked = updates.checked.find(source.id);

    std::string activity;
    if (updates.installing && updates.installing_id == source.id) {
        activity = t_(Text::Updating);
    } else if (updates.checking == source.id) {
        activity = t_(Text::Checking);
    } else if (updates.is_waiting(source.id)) {
        activity = t_(Text::Waiting);
    }

    std::string problem;
    switch (source.state) {
    case UpdateState::LocalChanges: problem = t_(Text::UpdateLocalChanges); break;
    case UpdateState::Damaged: problem = t_(Text::UpdateDamaged); break;
    case UpdateState::Invalid: problem = t_(Text::UpdateInvalid); break;
    case UpdateState::Current:
    case UpdateState::Available:
        if (checked != updates.checked.end() && !checked->second) problem = t_(Text::CheckFailed);
        break;
    }

    int left_edge = right;
    if (!activity.empty()) {
        left_edge -= p_.text(right, middle, activity, kControl, {kActionPrimary, LV_OPA_COVER, Align::Right});
    } else if (source.state == UpdateState::Available) {
        const ButtonSpec update{t_(Text::Update), {Action::AskUpdate, static_cast<int>(place)}, nullptr,
                                ButtonKind::Primary, can_install()};
        const int width = natural_width(update);
        left_edge -= width;
        button({left_edge, middle - 26, width, 52}, update);
    } else if (!problem.empty()) {
        left_edge -= kIcon;
        p_.icon(left_edge, middle - kIcon / 2, icon_warning_24, kCautionText);
    } else if (checked != updates.checked.end()) {
        left_edge -= kIcon;
        p_.icon(left_edge, middle - kIcon / 2, icon_check_24, kGreen);
    }

    const int x = r.x + kInset;
    const int room = left_edge - kGap - x;
    const std::string line = problem.empty() ? update_versions(source) : problem;
    p_.text(x, line.empty() ? middle : middle - 13, update_name(source.id), kTitle, at_most(room));
    if (!line.empty()) p_.text(x, middle + 13, line, kBody, colored(problem.empty() ? kWhite : kCautionText, room));
}

} // namespace alabaster_screen::ui
