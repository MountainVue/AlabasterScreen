#pragma once

#include <ArduinoJson.h>

#include <string>
#include <vector>

namespace alabaster_screen {

struct Notice {
    enum class Kind {
        Warning,
        /** A part of Moonraker that did not start; `text` is its name. */
        FailedComponent,
        News,
        /** There is a new version of this screen, whose name in Moonraker is `source`. */
        Update,
    };

    Kind kind = Kind::Warning;
    /** Tells it from the others, also after the list has changed. */
    std::string id;
    /** "Klipper", "Moonraker" or another name of who says it. */
    std::string source;
    std::string title;
    std::string text;
    /** Seconds since the epoch; news only. */
    double date = 0;
    std::string url;

    bool is_warning() const { return kind == Kind::Warning || kind == Kind::FailedComponent; }
};

/** `configfile.warnings` in Klipper's status. */
std::vector<Notice> parse_klipper_warnings(JsonArrayConst warnings);

/** The warnings and failed components in `server.info`. */
std::vector<Notice> parse_moonraker_warnings(JsonVariantConst info);

/** Moonraker's announcements, without the dismissed ones. */
std::vector<Notice> parse_announcements(JsonArrayConst entries);

} // namespace alabaster_screen
