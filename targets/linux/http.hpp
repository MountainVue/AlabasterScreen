#pragma once

#include "alabaster_screen/config.hpp"

#include <optional>
#include <string>

namespace alabaster_screen::app {

/** The URL path of a file in Moonraker's `gcodes` folder. */
std::string gcode_url(const std::string& relative_path);

/** Fetches a small file from Moonraker. Blocks, so call it from another thread. */
std::optional<std::string> http_get(const PrinterEntry& printer, const std::string& url_path);

} // namespace alabaster_screen::app
