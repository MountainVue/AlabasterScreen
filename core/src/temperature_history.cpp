#include "alabaster_screen/temperature_history.hpp"

namespace alabaster_screen {

void TemperatureHistory::load(JsonObjectConst store) {
    series_.clear();
    for (JsonPairConst entry : store) {
        for (JsonVariantConst value : entry.value()["temperatures"].as<JsonArrayConst>()) {
            if (value.is<double>()) append(entry.key().c_str(), value.as<double>());
        }
    }
}

void TemperatureHistory::sample(const PrinterState& state) {
    if (state.extruder.present) append("extruder", state.extruder.temperature);
    if (state.bed.present) append("heater_bed", state.bed.temperature);
    for (const Sensor& sensor : state.sensors) append(sensor.object, sensor.temperature);
}

const std::deque<float>& TemperatureHistory::series(const std::string& object) const {
    static const std::deque<float> empty;
    const auto found = series_.find(object);
    return found == series_.end() ? empty : found->second;
}

void TemperatureHistory::append(const std::string& object, double temperature) {
    std::deque<float>& values = series_[object];
    values.push_back(static_cast<float>(temperature));
    if (values.size() > kSeconds) values.pop_front();
}

} // namespace alabaster_screen
