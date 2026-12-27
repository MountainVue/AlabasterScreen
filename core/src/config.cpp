#include "alabaster_screen/config.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <utility>

namespace alabaster_screen {

namespace {

std::string_view trim(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) text.remove_prefix(1);
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.remove_suffix(1);
    return text;
}

std::string lower(std::string_view text) {
    std::string result(text);
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

std::optional<int> parse_int(std::string_view text) {
    int value = 0;
    const auto* end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, value);
    if (ec != std::errc() || ptr != end) return std::nullopt;
    return value;
}

enum class Section { None, Main, Printer, Preset, Unknown };

} // namespace

std::vector<Preset> default_presets() {
    return {{"PLA", 210, 60}, {"PETG", 240, 80}, {"ABS", 250, 100}};
}

Config parse_config(std::string_view text) {
    Config config;
    Section section = Section::None;
    std::size_t line_number = 0;
    bool presets_seen = false;

    auto warn = [&](const std::string& message) {
        config.warnings.push_back("line " + std::to_string(line_number) + ": " + message);
    };

    while (!text.empty()) {
        const auto newline = text.find('\n');
        std::string_view line = text.substr(0, newline);
        text = newline == std::string_view::npos ? std::string_view() : text.substr(newline + 1);
        ++line_number;

        line = trim(line);
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;

        if (line.front() == '[') {
            if (line.back() != ']') {
                warn("unterminated section header");
                section = Section::Unknown;
                continue;
            }
            const std::string_view header = trim(line.substr(1, line.size() - 2));
            const auto space = header.find(' ');
            const std::string kind = lower(header.substr(0, space));
            const std::string_view name =
                space == std::string_view::npos ? std::string_view() : trim(header.substr(space + 1));
            if (kind == "main" && name.empty()) {
                section = Section::Main;
            } else if (kind == "printer" && !name.empty()) {
                section = Section::Printer;
                PrinterEntry printer;
                printer.name = std::string(name);
                config.printers.push_back(std::move(printer));
            } else if (kind == "preset" && !name.empty()) {
                section = Section::Preset;
                presets_seen = true;
                config.presets.push_back(Preset{std::string(name), std::nullopt, std::nullopt});
            } else {
                warn("unknown section [" + std::string(header) + "]");
                section = Section::Unknown;
            }
            continue;
        }

        const auto separator = line.find_first_of(":=");
        if (separator == std::string_view::npos) {
            warn("expected key: value");
            continue;
        }
        const std::string key = lower(trim(line.substr(0, separator)));
        const std::string_view value = trim(line.substr(separator + 1));

        auto integer = [&](auto assign) {
            if (auto parsed = parse_int(value)) {
                assign(*parsed);
            } else {
                warn(key + " is not a whole number");
            }
        };

        switch (section) {
        case Section::Main:
            if (key == "language") {
                config.language = std::string(value);
            } else if (key == "screen") {
                config.screen = value.empty() ? "auto" : lower(value);
            } else if (key == "rotation") {
                integer([&](int v) {
                    if (v == 0 || v == 90 || v == 180 || v == 270) {
                        config.rotation = v;
                    } else {
                        warn("rotation must be 0, 90, 180 or 270");
                    }
                });
            } else {
                warn("unknown option " + key);
            }
            break;
        case Section::Printer: {
            PrinterEntry& printer = config.printers.back();
            if (key == "moonraker_host") {
                printer.moonraker_host = std::string(value);
            } else if (key == "moonraker_port") {
                integer([&](int v) { printer.moonraker_port = v; });
            } else if (key == "moonraker_api_key") {
                printer.moonraker_api_key = std::string(value);
            } else {
                warn("unknown option " + key);
            }
            break;
        }
        case Section::Preset: {
            Preset& preset = config.presets.back();
            if (key == "extruder") {
                integer([&](int v) { preset.extruder = v; });
            } else if (key == "heater_bed") {
                integer([&](int v) { preset.bed = v; });
            } else {
                warn("unknown option " + key);
            }
            break;
        }
        case Section::None:
            warn("option outside a section");
            break;
        case Section::Unknown:
            break;
        }
    }

    if (!presets_seen) config.presets = default_presets();
    return config;
}

} // namespace alabaster_screen
