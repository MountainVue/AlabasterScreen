#pragma once

#include <string>
#include <string_view>

namespace alabaster_screen {

/** Whether a language, by its code, is written from right to left. */
bool is_right_to_left(std::string_view language);

/** Arabic letters in the forms that join their neighbours, still in reading order. Other text is unchanged. */
std::string join_arabic(const std::string& text);

/**
 * One line of text in the order it is drawn from left to right. `right_to_left`
 * is the direction of the language around it, and matters only for a line that
 * has Hebrew or Arabic letters: "238 / 245" reads the same everywhere.
 * Follows the Unicode bidirectional algorithm, without its control characters,
 * but keeps "42 g" together.
 */
std::string drawing_order(const std::string& text, bool right_to_left);

/** Capitals for the Latin and Cyrillic letters of the languages there are. Other text is unchanged. */
std::string to_capitals(const std::string& text, std::string_view language);

} // namespace alabaster_screen
