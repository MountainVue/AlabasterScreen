#include "alabaster_screen/notices.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace alabaster_screen {

namespace {

void add_warning(std::vector<Notice>& notices, Notice::Kind kind, const char* source, std::string text) {
    if (text.empty()) return;
    const std::string id = std::string(source) + ": " + text;
    if (std::any_of(notices.begin(), notices.end(), [&](const Notice& n) { return n.id == id; })) return;
    notices.push_back({kind, id, source, {}, std::move(text), 0, {}});
}

std::string with_line_breaks(std::string text) {
    constexpr std::string_view kBreak = "<br/>";
    for (auto at = text.find(kBreak); at != std::string::npos; at = text.find(kBreak, at)) {
        text.replace(at, kBreak.size(), "\n");
    }
    return text;
}

} // namespace

std::vector<Notice> parse_klipper_warnings(JsonArrayConst warnings) {
    std::vector<Notice> notices;
    for (JsonVariantConst warning : warnings) {
        add_warning(notices, Notice::Kind::Warning, "Klipper", warning["message"] | "");
    }
    return notices;
}

std::vector<Notice> parse_moonraker_warnings(JsonVariantConst info) {
    std::vector<Notice> notices;
    for (JsonVariantConst component : info["failed_components"].as<JsonArrayConst>()) {
        add_warning(notices, Notice::Kind::FailedComponent, "Moonraker", component | "");
    }
    for (JsonVariantConst warning : info["warnings"].as<JsonArrayConst>()) {
        add_warning(notices, Notice::Kind::Warning, "Moonraker", with_line_breaks(warning | ""));
    }
    return notices;
}

std::vector<Notice> parse_announcements(JsonArrayConst entries) {
    std::vector<Notice> notices;
    for (JsonVariantConst entry : entries) {
        const std::string id = entry["entry_id"] | "";
        if (id.empty() || (entry["dismissed"] | false)) continue;
        std::string source = entry["feed"] | "";
        if (source.empty()) source = "Moonraker";
        source[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(source[0])));
        notices.push_back({Notice::Kind::News, id, source, entry["title"] | "", entry["description"] | "",
                           entry["date"] | 0.0, entry["url"] | ""});
    }
    return notices;
}

} // namespace alabaster_screen
