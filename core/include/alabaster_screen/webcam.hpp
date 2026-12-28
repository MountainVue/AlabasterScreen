#pragma once

#include <ArduinoJson.h>

#include <optional>
#include <string>

namespace alabaster_screen {

/** How a camera's picture is turned upright: flipped first, then rotated clockwise. */
struct Orientation {
    bool flip_horizontal = false;
    bool flip_vertical = false;
    int degrees = 0; // 0, 90, 180 or 270
};

struct Webcam {
    /** Absolute, or a path on the printer's web server. Empty when the camera offers no still picture. */
    std::string snapshot_url;
    Orientation orientation;
};

/** The first enabled camera in Moonraker's `server.webcams.list`. */
std::optional<Webcam> parse_webcam(JsonArrayConst webcams);

} // namespace alabaster_screen
