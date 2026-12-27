#pragma once

#include "alabaster_screen/printer_state.hpp"

#include <ArduinoJson.h>

#include <cstddef>
#include <deque>
#include <map>
#include <string>

namespace alabaster_screen {

/** The last twenty minutes of every temperature and heater power, one reading a second, for the graph. */
class TemperatureHistory {
public:
    static constexpr std::size_t kSeconds = 1200;

    /** Replaces everything with a `server.temperature_store` result. */
    void load(JsonObjectConst store);

    /** Appends the current readings. Call once a second while the printer is connected. */
    void sample(const PrinterState& state);

    /** Oldest first; empty when `object` has never reported. */
    const std::deque<float>& series(const std::string& object) const;
    /** The same for its power, from 0 to 1; empty for what does not heat. */
    const std::deque<float>& power(const std::string& object) const;

private:
    using Series = std::map<std::string, std::deque<float>>;

    static void append(Series& series, const std::string& object, double value);
    static const std::deque<float>& find(const Series& series, const std::string& object);

    Series temperatures_;
    Series powers_;
};

} // namespace alabaster_screen
