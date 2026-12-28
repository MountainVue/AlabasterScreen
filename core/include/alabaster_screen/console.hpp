#pragma once

#include "alabaster_screen/printer_state.hpp"

#include <ArduinoJson.h>

#include <deque>
#include <string>
#include <string_view>

namespace alabaster_screen {

struct ConsoleLine {
    enum class Kind { Reply, Command, Error };

    /** Never used again, so a line can be named while others come and go. */
    int id = 0;
    Kind kind = Kind::Reply;
    std::string text;
    /** Seconds since the epoch. */
    double time = 0;
};

/** The latest lines between Klipper and its users, without temperature reports. */
class ConsoleLog {
public:
    /** Moonraker's `gcode_store`, which replaces what was here. */
    void load(JsonArrayConst store);
    /** What Klipper sent, which may be several lines. */
    void add_reply(std::string_view text, double time);
    void add_command(const std::string& text, double time);

    const std::deque<ConsoleLine>& lines() const { return lines_; }
    const ConsoleLine* find(int id) const;

    static constexpr std::size_t kLines = 150;

private:
    void add(ConsoleLine::Kind kind, std::string text, double time);

    std::deque<ConsoleLine> lines_;
    int next_id_ = 0;
};

/** Nothing can tell what a typed command moves, so it waits whenever moving does. */
bool can_send_gcode(const PrinterState& state);

} // namespace alabaster_screen
