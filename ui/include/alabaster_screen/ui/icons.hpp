#pragma once

#include <lvgl.h>

namespace alabaster_screen::ui {

/**
 * A hand-drawn 1-bit icon: Alabaster's AppIcon shapes, redrawn per pixel
 * because a thresholded vector icon at 13-18 px loses strokes.
 */
struct Glyph {
    int width;
    int height;
    const char* const* rows; // '#' is ink
};

enum class Icon { Pause, Play, Stop, Check, Close, Warning, Refresh };

const Glyph& glyph(Icon icon, int size);

/** An object that draws `icon` in its text color. Sized to the glyph. */
lv_obj_t* create_icon(lv_obj_t* parent, Icon icon, int size);

void set_icon(lv_obj_t* object, Icon icon, int size);

} // namespace alabaster_screen::ui
