#pragma once

#include "alabaster_screen/config.hpp"

#include <optional>
#include <string>

namespace alabaster_screen::app {

/** The URL path of a file in Moonraker's `gcodes` folder. */
std::string gcode_url(const std::string& relative_path);

struct HttpTarget {
    std::string host;
    int port = 80;
    std::string path;
    /** Only ever Moonraker's, so left empty for any other server. */
    std::string api_key;
};

HttpTarget moonraker_target(const PrinterEntry& printer, const std::string& url_path);

/**
 * Where a camera's URL points. A path alone belongs to the web server on the
 * printer, not to Moonraker. None for what cannot be fetched, such as https.
 */
std::optional<HttpTarget> camera_target(const PrinterEntry& printer, const std::string& url);

/** Fetches a small file. Blocks, so call it from another thread. */
std::optional<std::string> http_get(const HttpTarget& target);

} // namespace alabaster_screen::app
