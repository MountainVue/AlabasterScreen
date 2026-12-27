#pragma once

#include "alabaster_screen/printer_state.hpp"

#include <ArduinoJson.h>

#include <cstddef>
#include <deque>
#include <map>
#include <string>

namespace alabaster_screen {

/** The last ten minutes of every temperature, one reading a second, for the graph. */
class TemperatureHistory {
public:
    static constexpr std::size_t kSeconds = 600;

    /** Replaces everything with a `server.temperature_store` result. */
    void load(JsonObjectConst store);

    /** Appends the current readings. Call once a second while the printer is connected. */
    void sample(const PrinterState& state);

    /** Oldest first; empty when `object` has never reported. */
    const std::deque<float>& series(const std::string& object) const;

private:
    void append(const std::string& object, double temperature);

    std::map<std::string, std::deque<float>> series_;
};

} // namespace alabaster_screen
