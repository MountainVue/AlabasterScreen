#pragma once

#include "touch/icons.h"

#include <lvgl.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace alabaster_screen::ui {

/**
 * The language of all text from now on: which shapes shared Chinese characters
 * have, and the direction of lines in Hebrew and Arabic. Returns whether it changed.
 */
bool set_text_language(std::string_view language);

/** Source Code Pro in one weight, at a CSS size in layout units, and Noto Sans for scripts it lacks. */
struct Face {
    int weight;
    int px;

    /** Of every character in Source Code Pro, as it is monospaced. */
    constexpr int advance() const { return static_cast<int>(px * 0.6 + 0.5); }
    int width(const std::string& text) const;
    /** `text` in lines of at most `width` units. The last of `max_lines` ends in dots when there is more. */
    std::vector<std::string> wrap(const std::string& text, int width, int max_lines) const;
    /** `text`, or as much of it as fits in `width` units with dots after it. */
    std::string shorten(const std::string& text, int width) const;
};

/** An alpha mask in screen pixels, drawn in any colour. */
struct Mask {
    Mask() = default;
    Mask(int width, int height);
    Mask(Mask&&) = default;
    Mask& operator=(Mask&&) = default;

    std::vector<std::uint8_t> alpha;
    lv_image_dsc_t image{};
};

/** One line of text, in pixels. The fraction of `x` counts, so letters keep their distance at every scale. */
struct TextLine {
    std::string text;
    double x = 0;
    int baseline = 0;

    bool operator==(const TextLine& o) const { return text == o.text && x == o.x && baseline == o.baseline; }
};

/** The pixels that `lines` may touch at `factor` pixels per unit. */
lv_area_t text_area(const std::vector<TextLine>& lines, const Face& face, double factor);
Mask draw_text(const std::vector<TextLine>& lines, const Face& face, double factor);

Mask draw_icon(const icon_t& icon, int size);

} // namespace alabaster_screen::ui
