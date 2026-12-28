#include "alabaster_screen/script.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;

TEST_CASE("Arabic letters join their neighbours") {
    CHECK(join_arabic("\u0628\u062A") == "\uFE91\uFE96");
    CHECK(join_arabic("\u0628\u0628\u0628") == "\uFE91\uFE92\uFE90");
    CHECK(join_arabic("\u062F\u0628") == "\uFEA9\uFE8F"); // dal does not reach out
    CHECK(join_arabic("\u0628 \u0628") == "\uFE8F \uFE8F");
    CHECK(join_arabic("\u0633\u0644\u0627\u0645") == "\uFEB3\uFEFC\uFEE1"); // lam and alef are one
    CHECK(join_arabic("\u064A") == "\uFEF1");
    CHECK(join_arabic("PLA 210\u00B0") == "PLA 210\u00B0");
}

TEST_CASE("Hebrew and Arabic are drawn from the right, and numbers and Latin in them are not") {
    CHECK(drawing_order("\u05D0\u05D1", true) == "\u05D1\u05D0");
    CHECK(drawing_order("\u05D0 12.5% \u05D1", true) == "\u05D1 12.5% \u05D0");
    CHECK(drawing_order("Klipper \u05D0\u05D1", true) == "\u05D1\u05D0 Klipper");
    CHECK(drawing_order("Klipper \u05D0\u05D1", false) == "Klipper \u05D1\u05D0");
    CHECK(drawing_order("\u05D0 (\u05D1)", true) == "(\u05D1) \u05D0");
    CHECK(drawing_order("\u05D0 PLA 210\u00B0.", true) == ".PLA 210\u00B0 \u05D0");
    CHECK(drawing_order("\u05D0 42.5 g ABS \u05D1", true) == "\u05D1 42.5 g ABS \u05D0");
    CHECK(drawing_order("\u05D0 1 \u05D1 2", false) == "2 \u05D1 1 \u05D0");
}

TEST_CASE("a line without right-to-left letters keeps its order") {
    CHECK(drawing_order("238 / 245 \u00B0C", true) == "238 / 245 \u00B0C");
    CHECK(drawing_order("\uFF08\u4E2D\uFF09", true) == "\uFF08\u4E2D\uFF09");
}

TEST_CASE("capitals follow the language") {
    CHECK(to_capitals("Arr\u00EAt", "fr") == "ARR\u00CAT");
    CHECK(to_capitals("Dikkat i\u0131", "tr") == "D\u0130KKAT \u0130I");
    CHECK(to_capitals("\u0421\u0442\u043E\u043F \u0457", "uk") == "\u0421\u0422\u041E\u041F \u0407");
    CHECK(to_capitals("Le\u00E1ll\u0151 \u017E\u0142\u0144", "hu") == "LE\u00C1LL\u0150 \u017D\u0141\u0143");
}
