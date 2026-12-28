#include "touch/screen.hpp"

#include <algorithm>

namespace alabaster_screen::ui {

namespace {

constexpr int kButton = 60;

} // namespace

std::string Screen::screw_turns(int minutes) const {
    std::string text;
    if (const int turns = minutes / 60; turns > 0) {
        text = format(t_(turns == 1 ? Text::OneTurn : Text::ManyTurns), {{"count", std::to_string(turns)}});
    }
    if (minutes % 60 == 0) return text;
    return text + (text.empty() ? "" : " ") + std::to_string(minutes % 60) + " min";
}

void Screen::screw_plate(const Rect& r, const std::vector<BedScrew>& screws,
                         const std::function<ScrewCell(std::size_t)>& describe) {
    constexpr int kBetween = 8;
    card(r);
    const Rect plate{r.x + kBetween, r.y + kBetween, r.w - 2 * kBetween, r.h - 2 * kBetween};
    const std::vector<std::vector<std::size_t>> lines = screw_rows(screws);
    const double height = (plate.h + kBetween) / static_cast<double>(std::max<std::size_t>(1, lines.size()));
    for (std::size_t line = 0; line < lines.size(); ++line) {
        const int top = plate.y + round(height * static_cast<double>(line));
        const int bottom = plate.y + round(height * static_cast<double>(line + 1)) - kBetween;
        const double width = (plate.w + kBetween) / static_cast<double>(lines[line].size());
        for (std::size_t place = 0; place < lines[line].size(); ++place) {
            const int left = plate.x + round(width * static_cast<double>(place));
            const int right = plate.x + round(width * static_cast<double>(place + 1)) - kBetween;
            const std::size_t screw = lines[line][place];
            const ScrewCell cell = describe(screw);
            const Rect box{left, top, right - left, bottom - top};
            p_.box(box, {kSurfaceCanvas, LV_OPA_COVER, cell.here ? kActionPrimary : kWhite,
                         cell.here ? std::uint8_t{LV_OPA_COVER} : kSubtleBorder, 1, 6});
            const int count = 1 + !cell.value.empty() + !cell.detail.empty();
            constexpr int kLine = 30;
            int middle = box.y + box.h / 2 - (count - 1) * kLine / 2;
            const int center = box.x + box.w / 2;
            const int room = box.w - 12;
            const auto centered = [&](const std::string& text, std::initializer_list<const Face*> faces,
                                      const lv_image_dsc_t* icon, Color color, std::uint8_t strength) {
                const int beside = icon ? kIcon + 7 : 0;
                const Face* face = *std::find_if(faces.begin(), faces.end() - 1, [&](const Face* f) {
                    return f->width(text) + beside <= room;
                });
                const int width = std::min(room, face->width(text) + beside);
                if (icon) p_.icon(center - width / 2, middle - kIcon / 2, *icon, color);
                p_.text(center - width / 2 + beside, middle, text, *face, {color, strength, Align::Left, room - beside});
                middle += kLine;
            };
            centered(screws[screw].name, {&kTitle, &kBody, &kSmall}, nullptr, kWhite, LV_OPA_COVER);
            if (!cell.value.empty()) {
                centered(cell.value, {&kValue, &kTitle, &kBody, &kSmall}, cell.icon, cell.color, cell.strength);
            }
            if (!cell.detail.empty()) centered(cell.detail, {&kTitle, &kBody, &kSmall}, nullptr, kActionPrimary, LV_OPA_COVER);
        }
    }
}

void Screen::bed_screws() {
    if (!s_.screw_tilt || (s_.screw_round && s_.screw_round->active)) return bed_screws_paper();
    constexpr int kSide = 230;
    constexpr int kSideButton = 56;
    const Rect area = subpage(t_(Text::BedScrews));
    const ScrewTilt& tilt = *s_.screw_tilt;
    const bool measured = !tilt.turns.empty();
    const Rect plate{area.x, area.y, area.w - kSide - kGap, area.h};
    if (view_.is_pending(Action::MeasureScrews)) {
        card(plate);
        message(plate, t_(Text::ProbingScrews));
    } else {
        screw_plate(plate, tilt.screws, [&](std::size_t screw) -> ScrewCell {
            const auto turn = screw < tilt.turns.size() ? tilt.turns[screw] : std::nullopt;
            if (!turn) return {"-", "", nullptr, kWhite, kMutedText};
            if (turn->reference) return {t_(Text::ScrewReference)};
            if (turn->level()) return {t_(Text::ScrewLevel), "", &icon_check_24, kGreen};
            return {screw_turns(turn->minutes), t_(turn->clockwise ? Text::Clockwise : Text::Counterclockwise)};
        });
    }

    const Rect side{plate.right() + kGap, area.y, kSide, area.h};
    int bottom = side.bottom() - kSideButton;
    button({side.x, bottom, side.w, kSideButton}, {t_(measured ? Text::MeasureAgain : Text::Measure), {Action::MeasureScrews},
                                                 nullptr, ButtonKind::Primary, may_calibrate()});
    if (!all_homed(s_)) {
        bottom -= kGap + kSideButton;
        button({side.x, bottom, side.w, kSideButton}, home_all());
    }
    if (s_.screw_round) {
        bottom -= kGap + kSideButton;
        button({side.x, bottom, side.w, kSideButton},
               {t_(Text::UsePaper), {Action::ShowPage, static_cast<int>(Page::BedScrewsPaper)}, nullptr,
                ButtonKind::Neutral, is_idle()});
    }
    const Rect facts{side.x, side.y, side.w, bottom - kGap - side.y};
    card(facts);
    if (measured) {
        paragraphs(facts, {t_(Text::QuarterTurn), t_(Text::MeasureAfterTurning)});
    } else {
        paragraphs(facts, {t_(Text::ProbeScrewsDetail)});
    }
}

void Screen::bed_screws_paper() {
    const Rect area = subpage(t_(Text::BedScrews));
    if (!s_.screw_round) return;
    if (s_.screw_round->active) return screw_round(area);

    constexpr int kDone = 56;
    int top = area.y;
    const bool starting = view_.is_pending(Action::StartScrews);
    if (s_.screw_round->finished && !starting) {
        const Rect done{area.x, top, area.w, kDone};
        card(done);
        p_.icon(done.x + kInset, done.y + 16, icon_check_24, kGreen);
        p_.text(done.x + kInset + 34, done.y + 28, t_(Text::EveryScrewAccepted), kTitle, at_most(done.w - 2 * kInset - 34));
        top = done.bottom() + kGap;
    }
    const Rect start{area.x, area.bottom() - kButton, area.w, kButton};
    const Rect guide{area.x, top, area.w, start.y - kGap - top};
    card(guide);
    if (starting) {
        message(guide, t_(Text::StartingScrews));
    } else {
        numbered_steps(guide, {t_(Text::PaperClean), t_(Text::ScrewsStart), t_(Text::ScrewsTurn)});
    }
    calibration_button(start, {t_(Text::StartCalibration), {Action::StartScrews}, &icon_play_24, ButtonKind::Primary, may_calibrate()});
}

void Screen::screw_round(const Rect& area) {
    constexpr int kSide = 270;
    const ScrewRound& round = *s_.screw_round;
    const std::vector<BedScrew>& screws = round.visited();
    const Rect finish{area.x, area.bottom() - kButton, area.w, kButton};
    const Rect plate{area.x, area.y, area.w - kSide - kGap, finish.y - kGap - area.y};
    const bool aborting = view_.is_pending(Action::AbortScrews);
    const bool going = view_.is_pending(Action::AcceptScrew) || view_.is_pending(Action::AdjustedScrew);
    screw_plate(plate, screws, [&](std::size_t screw) -> ScrewCell {
        // Between two screws the nozzle is nowhere to put paper under.
        if (static_cast<int>(screw) == round.current && !going) {
            return {t_(Text::NozzleHere), "", &icon_probe_24, kActionPrimary, LV_OPA_COVER, true};
        }
        if (round.is_accepted(screw)) return {t_(Text::Accepted), "", &icon_check_24, kGreen};
        return {};
    });

    const Rect side{plate.right() + kGap, area.y, kSide, plate.h};
    card(side);
    p_.text(side.x + kInset, side.y + 28, t_(Text::Accepted), kBody, muted());
    p_.text(side.right() - kInset, side.y + 28,
            format(t_(Text::CountOf), {{"count", std::to_string(round.accepted)}, {"total", std::to_string(screws.size())}}),
            kValue, {kWhite, LV_OPA_COVER, Align::Right});
    paragraphs({side.x, side.y + 40, side.w, side.h - 40},
               {t_(Text::ScrewTurnHint), t_(Text::ScrewAcceptHint), t_(Text::ScrewRepeatHint)});

    const std::vector<Rect> actions = buttons(finish.x, finish.y, finish.w, finish.h, {1, 1.3, 1.3});
    const bool usable = live_ && !aborting && !going;
    button(actions[0], {t_(Text::Cancel), {Action::AbortScrews}, nullptr, ButtonKind::Neutral, live_ && !aborting});
    button(actions[1], {t_(Text::Adjusted), {Action::AdjustedScrew}, &icon_adjust_24, ButtonKind::Neutral, usable});
    button(actions[2], {t_(Text::AcceptHeight), {Action::AcceptScrew}, &icon_check_24, ButtonKind::Primary, usable});
}

} // namespace alabaster_screen::ui
