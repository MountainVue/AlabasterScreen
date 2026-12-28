#include "touch/build.hpp"

#include "touch/screen.hpp"

#include <algorithm>

namespace alabaster_screen::ui {

void draw_build(Painter& p, const Strings& t, const BuildLog& log) {
    const int width = p.scale().width(), height = p.scale().height();
    constexpr int kMargin = 24;
    constexpr int kLine = 20;
    const int room = width - 2 * kMargin;
    const std::string percent = std::to_string(log.percent()) + "%";
    const int text_room = room - kHero.width("100%") - kGap;

    p.text(kMargin, 42, t(Text::BuildingTitle), kHeading, at_most(text_room));
    p.text(kMargin, 70, t(Text::BuildingDetail), kBody, muted(text_room));
    p.text(width - kMargin, 54, percent, kHero, {kWhite, LV_OPA_COVER, Align::Right});

    const Rect track{kMargin, 98, room, 12};
    p.box(track, {kSurfaceSoft, LV_OPA_COVER, std::nullopt, 0, 0, 3});
    if (log.percent() > 0) {
        p.box({track.x, track.y, track.w * log.percent() / 100, track.h},
              {kActionPrimary, LV_OPA_COVER, std::nullopt, 0, 0, 3});
    }

    const Rect output{kMargin, 128, room, height - 128 - kMargin};
    p.box(output, {kSurfaceRaised, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 8});
    const std::size_t fitting = static_cast<std::size_t>((output.h - 2 * kInset) / kLine);
    const auto& lines = log.lines();
    const std::size_t shown = std::min(fitting, lines.size());
    for (std::size_t i = 0; i < shown; ++i) {
        const std::string& line = lines[lines.size() - shown + i];
        const int middle = output.y + kInset + kLine / 2 + static_cast<int>(i) * kLine;
        const int line_room = room - 2 * kInset;
        p.text(output.x + kInset, middle, line, kSmall, i + 1 == shown ? at_most(line_room) : muted(line_room));
    }
}

} // namespace alabaster_screen::ui
