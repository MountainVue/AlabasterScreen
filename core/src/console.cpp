#include "alabaster_screen/console.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace alabaster_screen {

namespace {

bool take_prefix(std::string_view& text, std::string_view prefix) {
    if (text.substr(0, prefix.size()) != prefix) return false;
    text.remove_prefix(prefix.size());
    return true;
}

/** `ok T:24.1 /0.0 B:23.8 /0.0` and the like, which waiting for a heater sends every second. */
bool is_temperature_report(std::string_view line) {
    take_prefix(line, "ok ");
    if (take_prefix(line, "B:") || take_prefix(line, "C:")) return true;
    if (!take_prefix(line, "T")) return false;
    while (!line.empty() && std::isdigit(static_cast<unsigned char>(line.front()))) line.remove_prefix(1);
    return take_prefix(line, ":");
}

} // namespace

void ConsoleLog::add(ConsoleLine::Kind kind, std::string text, double time) {
    lines_.push_back({next_id_++, kind, std::move(text), time});
    if (lines_.size() > kLines) lines_.pop_front();
}

void ConsoleLog::add_command(const std::string& text, double time) { add(ConsoleLine::Kind::Command, text, time); }

void ConsoleLog::add_reply(std::string_view text, double time) {
    while (!text.empty()) {
        const std::size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        if (is_temperature_report(line)) continue;
        const bool error = take_prefix(line, "!!");
        if (!error) take_prefix(line, "//");
        take_prefix(line, " ");
        take_prefix(line, "echo: ");
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) line.remove_suffix(1);
        if (!line.empty()) add(error ? ConsoleLine::Kind::Error : ConsoleLine::Kind::Reply, std::string(line), time);
    }
}

void ConsoleLog::load(JsonArrayConst store) {
    lines_.clear();
    for (JsonVariantConst entry : store) {
        const std::string message = entry["message"] | "";
        const double time = entry["time"] | 0.0;
        if (std::string(entry["type"] | "") == "command") {
            add_command(message.substr(0, message.find('\n')), time);
        } else {
            add_reply(message, time);
        }
    }
}

const ConsoleLine* ConsoleLog::find(int id) const {
    const auto line = std::find_if(lines_.begin(), lines_.end(), [&](const ConsoleLine& l) { return l.id == id; });
    return line == lines_.end() ? nullptr : &*line;
}

bool can_send_gcode(const PrinterState& state) {
    return state.job != JobState::Unknown && !has_active_job(state) && !state.z_calibration.active;
}

} // namespace alabaster_screen
