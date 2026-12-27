#include "alabaster_screen/temperature_history.hpp"

namespace alabaster_screen {

void TemperatureHistory::load(JsonObjectConst store) {
    temperatures_.clear();
    powers_.clear();
    const auto read = [](Series& series, const char* object, JsonVariantConst values) {
        for (JsonVariantConst value : values.as<JsonArrayConst>()) {
            if (value.is<double>()) append(series, object, value.as<double>());
        }
    };
    for (JsonPairConst entry : store) {
        read(temperatures_, entry.key().c_str(), entry.value()["temperatures"]);
        read(powers_, entry.key().c_str(), entry.value()["powers"]);
    }
}

void TemperatureHistory::sample(const PrinterState& state) {
    const auto heater = [&](const char* object, const Heater& heater) {
        if (!heater.present) return;
        append(temperatures_, object, heater.temperature);
        append(powers_, object, heater.power);
    };
    heater("extruder", state.extruder);
    heater("heater_bed", state.bed);
    for (const Sensor& sensor : state.sensors) {
        append(temperatures_, sensor.object, sensor.temperature);
        if (sensor.power) append(powers_, sensor.object, *sensor.power);
    }
}

const std::deque<float>& TemperatureHistory::series(const std::string& object) const {
    return find(temperatures_, object);
}

const std::deque<float>& TemperatureHistory::power(const std::string& object) const { return find(powers_, object); }

const std::deque<float>& TemperatureHistory::find(const Series& series, const std::string& object) {
    static const std::deque<float> empty;
    const auto found = series.find(object);
    return found == series.end() ? empty : found->second;
}

void TemperatureHistory::append(Series& series, const std::string& object, double value) {
    std::deque<float>& values = series[object];
    values.push_back(static_cast<float>(value));
    if (values.size() > kSeconds) values.pop_front();
}

} // namespace alabaster_screen
