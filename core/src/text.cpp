#include "alabaster_screen/text.hpp"

#include <algorithm>
#include <cmath>

namespace alabaster_screen {

namespace {

std::string_view base_code(std::string_view language) {
    const std::string_view base = language.substr(0, language.find_first_of("_-.@"));
    if (base == "no" || base == "nn") return "nb";
    if (base != "zh") return base;
    for (const char* traditional : {"Hant", "TW", "HK", "MO"}) {
        if (language.find(traditional) != std::string_view::npos) return "zh-Hant";
    }
    return "zh-Hans";
}

} // namespace

Strings::Strings(std::string_view language) : table_(&detail::kLanguages[0]) {
    const std::string_view base = base_code(language);
    for (std::size_t i = 0; i < detail::kLanguageCount; ++i) {
        if (base == detail::kLanguages[i].code) {
            table_ = &detail::kLanguages[i];
            return;
        }
    }
}

const char* Strings::operator()(Text id) const {
    return table_->rows[static_cast<std::size_t>(id)];
}

std::vector<Strings> languages() {
    std::vector<Strings> all;
    for (std::size_t i = 0; i < detail::kLanguageCount; ++i) all.emplace_back(detail::kLanguages[i].code);
    return all;
}

std::string format(std::string_view pattern, Arguments arguments) {
    std::string result;
    result.reserve(pattern.size() + 16);
    std::size_t i = 0;
    while (i < pattern.size()) {
        if (pattern[i] == '{') {
            const auto close = pattern.find('}', i);
            if (close != std::string_view::npos) {
                const std::string_view name = pattern.substr(i + 1, close - i - 1);
                bool replaced = false;
                for (const auto& [key, value] : arguments) {
                    if (key == name) {
                        result += value;
                        replaced = true;
                        break;
                    }
                }
                if (replaced) {
                    i = close + 1;
                    continue;
                }
            }
        }
        result += pattern[i++];
    }
    return result;
}

std::string format_duration(const Strings& strings, double seconds) {
    const long total = std::lround(std::max(0.0, seconds));
    const long hours = total / 3600;
    const long minutes = (total % 3600) / 60;
    if (hours > 0) {
        return format(strings(Text::HoursMinutes),
                      {{"hours", std::to_string(hours)}, {"minutes", std::to_string(minutes)}});
    }
    return format(strings(Text::Minutes), {{"minutes", std::to_string(minutes)}});
}

} // namespace alabaster_screen
