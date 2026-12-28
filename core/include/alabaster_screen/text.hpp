#pragma once

#include "alabaster_screen/text_ids.hpp"

#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace alabaster_screen {

namespace detail {
struct LanguageTable {
    const char* code;
    const char* const* rows;
};
extern const LanguageTable kLanguages[];
extern const std::size_t kLanguageCount;
} // namespace detail

/**
 * The strings of one language. A code may name a region ("nb_NO" finds "nb"),
 * which chooses the script of Chinese. An unknown one falls back to English.
 */
class Strings {
public:
    explicit Strings(std::string_view language);

    const char* operator()(Text id) const;
    const char* code() const { return table_->code; }

private:
    const detail::LanguageTable* table_;
};

/** Every language there is, in the order a list shows them. */
std::vector<Strings> languages();

using Arguments = std::initializer_list<std::pair<std::string_view, std::string>>;

/** Fills `{name}` placeholders, the syntax Alabaster's catalogue uses. */
std::string format(std::string_view pattern, Arguments arguments);

/** "1 t 12 min" / "1h 12m", from the catalogue's duration patterns. */
std::string format_duration(const Strings& strings, double seconds);

} // namespace alabaster_screen
