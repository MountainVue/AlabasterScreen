#include "touch/raster.hpp"

#include "../fonts/noto_sans.h"
#include "../fonts/source_code_pro.h"

#include "alabaster_screen/script.hpp"

#include <src/misc/lv_text_private.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string_view>
#include <tuple>
#include <utility>

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include <src/libs/tiny_ttf/stb_truetype_htcw.h>
#pragma GCC diagnostic pop

namespace alabaster_screen::ui {

namespace {

constexpr char kDots[] = "\xE2\x80\xA6";
/** Letters are drawn at this many places between two pixels. */
constexpr int kPlaces = 4;

struct Outlines {
    stbtt_fontinfo font{};
    /** The language whose shapes these are, or null for Source Code Pro. */
    const char* language = nullptr;
    double x_height = 0; // of the font size

    Outlines(const unsigned char* data, const char* of) : language(of) {
        stbtt_InitFont(&font, data, 0);
        int left, bottom, right, top;
        if (language == nullptr && stbtt_GetCodepointBox(&font, 'x', &left, &bottom, &right, &top)) {
            x_height = static_cast<double>(top) * stbtt_ScaleForMappingEmToPixels(&font, 1);
        }
    }
};

std::string text_language;

constexpr std::size_t kFonts = 10;

/** Latin first, whose missing glyph stands for a character that no font has. */
const std::array<Outlines, kFonts>& outlines(int weight) {
    using Fonts = std::array<Outlines, kFonts>;
#define ALABASTER_SCREEN_FONTS(weight, noto)                                                                            \
    Fonts{Outlines{source_code_pro_latin_##weight, nullptr}, Outlines{source_code_pro_latin_ext_##weight, nullptr},     \
          Outlines{source_code_pro_cyrillic_##weight, nullptr}, Outlines{noto_sans_he_##noto, "he"},                    \
          Outlines{noto_sans_ar_##noto, "ar"}, Outlines{noto_sans_ja_##noto, "ja"},                                     \
          Outlines{noto_sans_zh_hans_##noto, "zh-Hans"}, Outlines{noto_sans_zh_hant_##noto, "zh-Hant"},                 \
          Outlines{noto_sans_yue_##noto, "yue"}, Outlines{noto_sans_ko_##noto, "ko"}}
    static const Fonts medium = ALABASTER_SCREEN_FONTS(500, 500), semibold = ALABASTER_SCREEN_FONTS(600, 700),
                       bold = ALABASTER_SCREEN_FONTS(700, 700);
#undef ALABASTER_SCREEN_FONTS
    return weight == 500 ? medium : weight == 600 ? semibold : bold;
}

struct Source {
    const Outlines* from;
    int index;
    /** Source Code Pro has the widths of a `Face`, and the others their own. */
    bool monospaced;
    double advance; // of the font size
};

/** The same Chinese character has other shapes in other languages, so the font of the current one goes first. */
const Source& source(int weight, std::uint32_t character) {
    static std::map<std::tuple<int, std::uint32_t, std::string>, Source> found;
    // Only these differ, and looking them up by language would slow down every other letter.
    const bool shared = character >= 0x2E80;
    const auto [entry, added] =
        found.try_emplace({weight, character, shared ? text_language : std::string()}, Source{nullptr, 0, true, 0});
    Source& result = entry->second;
    if (!added) return result;

    const auto& fonts = outlines(weight);
    const auto take = [&](const Outlines& font) {
        const int index = stbtt_FindGlyphIndex(&font.font, static_cast<int>(character));
        if (index == 0) return false;
        int advance = 0, bearing = 0;
        stbtt_GetGlyphHMetrics(&font.font, index, &advance, &bearing);
        result = {&font, index, font.language == nullptr, advance * double{stbtt_ScaleForMappingEmToPixels(&font.font, 1)}};
        return true;
    };
    result.from = &fonts.front();
    for (const Outlines& font : fonts) {
        if (font.language != nullptr && font.language == text_language && take(font)) return result;
    }
    for (const Outlines& font : fonts) {
        if (take(font)) return result;
    }
    return result;
}

double advance_of(const Face& face, std::uint32_t character) {
    const Source& from = source(face.weight, character);
    return from.monospaced ? face.advance() : from.advance * face.px;
}

struct Glyph {
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> alpha;
};

const Glyph& glyph(const Source& source, double size, int place) {
    static std::map<std::tuple<const Outlines*, int, double, int>, Glyph> drawn;
    const Outlines& from = *source.from;
    const auto [entry, added] = drawn.try_emplace({&from, source.index, size, place});
    Glyph& result = entry->second;
    if (!added) return result;

    const float across = stbtt_ScaleForMappingEmToPixels(&from.font, static_cast<float>(size));
    float down = across;
    if (source.monospaced) {
        // Small letters end on a whole pixel, or their upper edge would be a blur.
        const double x_height = from.x_height * size;
        down = across * static_cast<float>(std::max(1.0, std::round(x_height)) / x_height);
    }
    const float shift = static_cast<float>(place) / kPlaces;
    int right = 0, bottom = 0;
    stbtt_GetGlyphBitmapBoxSubpixel(&from.font, source.index, across, down, shift, 0, &result.left, &result.top, &right, &bottom);
    result.width = right - result.left;
    result.height = bottom - result.top;
    if (result.width <= 0 || result.height <= 0) return result;
    result.alpha.resize(static_cast<std::size_t>(result.width) * result.height);
    stbtt_MakeGlyphBitmapSubpixel(&from.font, result.alpha.data(), result.width, result.height, result.width, across, down,
                                  shift, 0, source.index);
    return result;
}

/** Tells LVGL's line breaking how wide a character is. */
lv_font_t metrics(const Face& face) {
    lv_font_t font{};
    font.get_glyph_dsc = [](const lv_font_t* self, lv_font_glyph_dsc_t* glyph, std::uint32_t character, std::uint32_t) {
        glyph->adv_w = character < 0x20 ? 0 : static_cast<std::uint16_t>(std::ceil(advance_of(*static_cast<const Face*>(self->dsc), character)));
        return true;
    };
    font.dsc = &face;
    font.line_height = face.px;
    return font;
}

/** LVGL breaks Chinese and Japanese anywhere, but no line starts with a mark that ends something. */
std::size_t before_punctuation(const std::string& text, std::size_t at, std::size_t taken) {
    constexpr std::string_view kNeverFirst = "\u3001\u3002\uFF0C\uFF01\uFF1F\uFF1A\uFF1B\uFF09\u300D\u300F\u30FC\u3063\u30C3\u3083\u3085\u3087\u30E3\u30E5\u30E7";
    constexpr std::size_t kBytes = 3; // of every character that this concerns
    while (taken > kBytes && at + taken + kBytes <= text.size() &&
           static_cast<unsigned char>(text[at + taken]) >= 0xE3 && static_cast<unsigned char>(text[at + taken - kBytes]) >= 0xE3 &&
           kNeverFirst.find(text.substr(at + taken, kBytes)) != std::string_view::npos) {
        taken -= kBytes;
    }
    return taken;
}

} // namespace

bool set_text_language(std::string_view language) {
    if (text_language == language) return false;
    text_language = language;
    return true;
}

int Face::width(const std::string& text) const {
    const std::string joined = join_arabic(text);
    double width = 0;
    std::uint32_t next = 0;
    while (next < joined.size()) width += advance_of(*this, lv_text_encoded_next(joined.c_str(), &next));
    return static_cast<int>(std::ceil(width - 0.001));
}

std::string Face::shorten(const std::string& text, int width) const {
    if (this->width(text) <= width) return text;
    std::string result = text;
    while (!result.empty() && this->width(result + kDots) > width) {
        while (!result.empty() && (static_cast<unsigned char>(result.back()) & 0xC0) == 0x80) result.pop_back();
        if (!result.empty()) result.pop_back();
    }
    return result + kDots;
}

std::vector<std::string> Face::wrap(const std::string& value, int width, int max_lines) const {
    const lv_font_t font = metrics(*this);
    const std::string text = join_arabic(value);
    std::vector<std::string> lines;
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t taken = lv_text_get_next_line(text.c_str() + at, &font, 0, width, nullptr, LV_TEXT_FLAG_NONE);
        if (taken == 0) break;
        taken = before_punctuation(text, at, taken);
        std::string line = text.substr(at, taken);
        at += taken;
        while (!line.empty() && (line.back() == ' ' || line.back() == '\n' || line.back() == '\r')) line.pop_back();
        if (static_cast<int>(lines.size()) + 1 == max_lines && at < text.size()) {
            lines.push_back(shorten(line + kDots, width));
            break;
        }
        lines.push_back(std::move(line));
    }
    if (lines.empty()) lines.emplace_back();
    return lines;
}

Mask::Mask(int width, int height) : alpha(static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_A8;
    image.header.w = static_cast<std::uint32_t>(width);
    image.header.h = static_cast<std::uint32_t>(height);
    image.header.stride = static_cast<std::uint32_t>(width);
    image.data_size = static_cast<std::uint32_t>(alpha.size());
    image.data = alpha.data();
}

lv_area_t text_area(const std::vector<TextLine>& lines, const Face& face, double factor) {
    const double size = face.px * factor;
    const int beside = static_cast<int>(std::ceil(size * 0.1)) + 1;
    lv_area_t area{0, 0, -1, -1};
    for (const TextLine& line : lines) {
        if (line.text.empty()) continue;
        const int left = static_cast<int>(std::floor(line.x)) - beside;
        const int right = static_cast<int>(std::ceil(line.x + face.width(line.text) * factor)) + beside;
        const int top = line.baseline - static_cast<int>(std::ceil(size));
        const int bottom = line.baseline + static_cast<int>(std::ceil(size * 0.3));
        const bool first = area.x2 < area.x1;
        area = {first ? left : std::min<int>(area.x1, left), first ? top : std::min<int>(area.y1, top),
                first ? right : std::max<int>(area.x2, right), first ? bottom : std::max<int>(area.y2, bottom)};
    }
    return area;
}

Mask draw_text(const std::vector<TextLine>& lines, const Face& face, double factor) {
    const lv_area_t area = text_area(lines, face, factor);
    const int width = area.x2 - area.x1 + 1, height = area.y2 - area.y1 + 1;
    Mask mask(width, height);
    for (const TextLine& line : lines) {
        double x = line.x - area.x1;
        std::uint32_t next = 0;
        const std::string text = drawing_order(join_arabic(line.text), is_right_to_left(text_language));
        while (next < text.size()) {
            const Source& from = source(face.weight, lv_text_encoded_next(text.c_str(), &next));
            const int place = static_cast<int>(std::lround(x * kPlaces));
            const Glyph& g = glyph(from, face.px * factor, place % kPlaces);
            const int left = place / kPlaces + g.left, top = line.baseline - area.y1 + g.top;
            for (int row = std::max(0, -top); row < g.height && top + row < height; ++row) {
                for (int column = std::max(0, -left); column < g.width && left + column < width; ++column) {
                    std::uint8_t& target = mask.alpha[static_cast<std::size_t>(top + row) * width + left + column];
                    target = std::max(target, g.alpha[static_cast<std::size_t>(row) * g.width + column]);
                }
            }
            x += (from.monospaced ? face.advance() : from.advance * face.px) * factor;
        }
    }
    return mask;
}

Mask draw_icon(const icon_t& icon, int size) {
    // Each pixel is the mean of what it covers in the larger mask, first along the rows and then down the columns.
    const double step = static_cast<double>(icon.mask_size) / size;
    const auto mean = [&](int place, const auto& at) {
        const double from = place * step, to = std::min<double>(icon.mask_size, from + step);
        double sum = 0;
        for (int i = static_cast<int>(from); i < to; ++i) sum += at(i) * (std::min<double>(i + 1, to) - std::max<double>(i, from));
        return sum / (to - from);
    };
    std::vector<double> rows(static_cast<std::size_t>(size) * icon.mask_size);
    for (int y = 0; y < icon.mask_size; ++y) {
        for (int x = 0; x < size; ++x) {
            rows[static_cast<std::size_t>(y) * size + x] = mean(x, [&](int i) { return icon.mask[y * icon.mask_size + i]; });
        }
    }
    Mask mask(size, size);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            mask.alpha[static_cast<std::size_t>(y) * size + x] = static_cast<std::uint8_t>(
                std::lround(mean(y, [&](int i) { return rows[static_cast<std::size_t>(i) * size + x]; })));
        }
    }
    return mask;
}

} // namespace alabaster_screen::ui
