#pragma once

#include "touch/painter.hpp"

#include "alabaster_screen/build_log.hpp"
#include "alabaster_screen/text.hpp"

namespace alabaster_screen::ui {

/** The whole screen while the next version compiles. */
void draw_build(Painter& painter, const Strings& strings, const BuildLog& log);

} // namespace alabaster_screen::ui
