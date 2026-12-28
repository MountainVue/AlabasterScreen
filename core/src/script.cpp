#include "alabaster_screen/script.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace alabaster_screen {

namespace {

std::u32string decode(const std::string& text) {
    std::u32string result;
    result.reserve(text.size());
    for (std::size_t i = 0; i < text.size();) {
        const auto lead = static_cast<unsigned char>(text[i]);
        const std::size_t length = lead < 0xC0 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        char32_t character = length == 1 ? lead : lead & (0xFF >> (length + 1));
        for (std::size_t j = 1; j < length && i + j < text.size(); ++j) {
            character = character << 6 | (static_cast<unsigned char>(text[i + j]) & 0x3F);
        }
        result += character;
        i += length;
    }
    return result;
}

std::string encode(const std::u32string& text) {
    std::string result;
    result.reserve(text.size() * 2);
    const auto tail = [&](char32_t c, int shift) { result += static_cast<char>(0x80 | ((c >> shift) & 0x3F)); };
    for (const char32_t c : text) {
        if (c < 0x80) {
            result += static_cast<char>(c);
        } else if (c < 0x800) {
            result += static_cast<char>(0xC0 | c >> 6);
            tail(c, 0);
        } else if (c < 0x10000) {
            result += static_cast<char>(0xE0 | c >> 12);
            tail(c, 6);
            tail(c, 0);
        } else {
            result += static_cast<char>(0xF0 | c >> 18);
            tail(c, 12);
            tail(c, 6);
            tail(c, 0);
        }
    }
    return result;
}

bool is_hebrew_or_arabic(char32_t c) {
    return (c >= 0x590 && c <= 0x8FF) || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFC);
}

/** Every letter of these scripts has one of these bytes in UTF-8. Some of other scripts do too. */
bool may_be_right_to_left(const std::string& text) {
    return std::any_of(text.begin(), text.end(), [](char c) {
        const auto byte = static_cast<unsigned char>(c);
        return (byte >= 0xD6 && byte <= 0xE0) || byte == 0xEF;
    });
}

constexpr char32_t kLam = 0x644;
constexpr char32_t kTatweel = 0x640;

/** The forms of a letter are consecutive in Unicode: alone, last, first, middle. */
struct Letter {
    char32_t alone = 0;
    int forms = 0;
};

Letter arabic_letter(char32_t c) {
    // For U+0621 to U+064A, in the order of Unicode's Arabic Presentation Forms-B.
    static constexpr std::array<int, 42> kForms{1, 2, 2, 2, 2, 4, 2, 4, 2, 4, 4, 4, 4, 4, 2, 2, 2, 2, 4, 4, 4,
                                                4, 4, 4, 4, 4, 0, 0, 0, 0, 0, 0, 4, 4, 4, 4, 4, 4, 4, 2, 2, 4};
    if (c < 0x621 || c > 0x64A) return {};
    char32_t alone = 0xFE80;
    for (char32_t i = 0x621; i < c; ++i) alone += static_cast<char32_t>(kForms[i - 0x621]);
    return {alone, kForms[c - 0x621]};
}

/** Lam and the alef after it are one letter. */
char32_t lam_alef(char32_t alef) {
    switch (alef) {
    case 0x622: return 0xFEF5;
    case 0x623: return 0xFEF7;
    case 0x625: return 0xFEF9;
    case 0x627: return 0xFEFB;
    default: return 0;
    }
}

enum class Direction { Left, Right, Number, Separator, Sign, Neutral };

Direction direction_of(char32_t c) {
    if (c >= '0' && c <= '9') return Direction::Number;
    if (is_hebrew_or_arabic(c)) {
        const bool punctuation = c == 0x60C || c == 0x61B || c == 0x61F;
        return punctuation ? Direction::Neutral : Direction::Right;
    }
    switch (c) {
    case '+': case '-': case '.': case ',': case ':': case '/': return Direction::Separator;
    case '%': case '#': case '$': case 0xB0: return Direction::Sign;
    default: break;
    }
    const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= 0xC0 && !(c >= 0x2000 && c <= 0x2BFF) &&
                                                                             !(c >= 0x3000 && c <= 0x3020));
    return letter ? Direction::Left : Direction::Neutral;
}

char32_t mirrored(char32_t c) {
    constexpr std::u32string_view kPairs = U"()[]{}<>\u00AB\u00BB";
    const auto place = kPairs.find(c);
    return place == std::u32string_view::npos ? c : kPairs[place ^ 1];
}

} // namespace

bool is_right_to_left(std::string_view language) { return language == "ar" || language == "he"; }

std::string join_arabic(const std::string& text) {
    if (!may_be_right_to_left(text)) return text;
    const std::u32string letters = decode(text);
    std::u32string result;
    result.reserve(letters.size());
    bool joined = false; // the letter before reaches out to this one
    for (std::size_t i = 0; i < letters.size(); ++i) {
        const char32_t c = letters[i];
        const char32_t next = i + 1 < letters.size() ? letters[i + 1] : 0;
        if (c == kTatweel) {
            result += c;
            joined = true;
            continue;
        }
        if (const char32_t both = c == kLam ? lam_alef(next) : 0) {
            result += both + (joined ? 1 : 0);
            joined = false;
            ++i;
            continue;
        }
        const Letter letter = arabic_letter(c);
        if (letter.forms == 0) {
            result += c;
            joined = false;
            continue;
        }
        const bool from_before = joined && letter.forms > 1;
        const bool to_next = letter.forms == 4 && (next == kTatweel || arabic_letter(next).forms > 1);
        result += letter.alone + (from_before ? 1 : 0) + (to_next ? 2 : 0);
        joined = to_next;
    }
    return encode(result);
}

std::string drawing_order(const std::string& text, bool right_to_left) {
    if (!may_be_right_to_left(text)) return text;
    std::u32string line = decode(text);
    if (std::none_of(line.begin(), line.end(), is_hebrew_or_arabic)) return text;

    const std::size_t size = line.size();
    std::vector<Direction> found(size);
    std::transform(line.begin(), line.end(), found.begin(), direction_of);

    // A separator inside a number and a sign beside one belong to it.
    for (std::size_t i = 1; i + 1 < size; ++i) {
        if (found[i] == Direction::Separator && found[i - 1] == Direction::Number && found[i + 1] == Direction::Number) {
            found[i] = Direction::Number;
        }
    }
    for (std::size_t i = 1; i < size; ++i) {
        if (found[i] == Direction::Sign && found[i - 1] == Direction::Number) found[i] = Direction::Number;
    }
    for (std::size_t i = size - 1; i-- > 0;) {
        if (found[i] == Direction::Sign && found[i + 1] == Direction::Number) found[i] = Direction::Number;
    }
    // Unicode would draw "42 g" as "g 42" here. A number stays in front of its unit.
    for (std::size_t i = size - 1; i-- > 1;) {
        if (line[i] != ' ' || found[i + 1] != Direction::Left || found[i - 1] != Direction::Number) continue;
        for (found[i] = Direction::Left; i > 0 && found[i - 1] == Direction::Number; --i) found[i - 1] = Direction::Left;
    }
    const Direction around = right_to_left ? Direction::Right : Direction::Left;
    Direction last = around;
    for (Direction& d : found) {
        if (d == Direction::Separator || d == Direction::Sign) d = Direction::Neutral;
        if (d == Direction::Number && last == Direction::Left) d = Direction::Left;
        if (d == Direction::Left || d == Direction::Right) last = d;
    }

    // What is between two pieces of the same direction follows them, and otherwise the language.
    const auto side = [](Direction d) { return d == Direction::Number ? Direction::Right : d; };
    for (std::size_t i = 0; i < size;) {
        if (found[i] != Direction::Neutral) {
            ++i;
            continue;
        }
        std::size_t end = i;
        while (end < size && found[end] == Direction::Neutral) ++end;
        const Direction before = i == 0 ? around : side(found[i - 1]);
        const Direction after = end == size ? around : side(found[end]);
        std::fill(found.begin() + static_cast<std::ptrdiff_t>(i), found.begin() + static_cast<std::ptrdiff_t>(end),
                  before == after ? before : around);
        i = end;
    }

    std::vector<int> levels(size);
    for (std::size_t i = 0; i < size; ++i) {
        if (found[i] == Direction::Right) levels[i] = 1;
        else if (found[i] == Direction::Number || right_to_left) levels[i] = 2;
        if (levels[i] == 1) line[i] = mirrored(line[i]);
    }
    for (int level = 2; level > 0; --level) {
        for (std::size_t i = 0; i < size;) {
            std::size_t end = i;
            while (end < size && levels[end] >= level) ++end;
            std::reverse(line.begin() + static_cast<std::ptrdiff_t>(i), line.begin() + static_cast<std::ptrdiff_t>(end));
            // Later levels look at the same places, whatever moved there.
            std::reverse(levels.begin() + static_cast<std::ptrdiff_t>(i), levels.begin() + static_cast<std::ptrdiff_t>(end));
            i = std::max(end, i + 1);
        }
    }
    return encode(line);
}

std::string to_capitals(const std::string& text, std::string_view language) {
    std::u32string letters = decode(text);
    for (char32_t& c : letters) {
        if (c == 'i' && language == "tr") c = 0x130;
        else if (c == 0x131) c = 'I';
        else if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7) || (c >= 0x430 && c <= 0x44F)) c -= 0x20;
        else if (c >= 0x450 && c <= 0x45F) c -= 0x50;
        else if (c == 0x491 || (c > 0x131 && c < 0x138 && c % 2 == 1) || (c > 0x100 && c < 0x131 && c % 2 == 1) ||
                 (c > 0x14A && c < 0x178 && c % 2 == 1)) c -= 1;
        else if ((c > 0x138 && c < 0x149 && c % 2 == 0) || c == 0x17A || c == 0x17C || c == 0x17E) c -= 1;
    }
    return encode(letters);
}

} // namespace alabaster_screen
