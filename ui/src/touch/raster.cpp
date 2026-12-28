#include "touch/raster.hpp"

#include "../fonts/source_code_pro.h"

#include <src/misc/lv_text_private.h>

#include <algorithm>
#include <cmath>
#include <map>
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
    double x_height = 0; // of the font size

    explicit Outlines(const unsigned char* data) {
        stbtt_InitFont(&font, data, 0);
        int left, bottom, right, top;
        stbtt_GetCodepointBox(&font, 'x', &left, &bottom, &right, &top);
        x_height = static_cast<double>(top) * stbtt_ScaleForMappingEmToPixels(&font, 1);
    }
};

const Outlines& outlines(int weight) {
    static const Outlines medium(source_code_pro_500), semibold(source_code_pro_600), bold(source_code_pro_700);
    return weight == 500 ? medium : weight == 600 ? semibold : bold;
}

struct Glyph {
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> alpha;
};

const Glyph& glyph(const Face& face, double size, std::uint32_t character, int place) {
    static std::map<std::tuple<int, double, std::uint32_t, int>, Glyph> drawn;
    const auto [entry, added] = drawn.try_emplace({face.weight, size, character, place});
    Glyph& result = entry->second;
    if (!added) return result;

    const Outlines& from = outlines(face.weight);
    const float across = stbtt_ScaleForMappingEmToPixels(&from.font, static_cast<float>(size));
    // Small letters end on a whole pixel, or their upper edge would be a blur.
    const double x_height = from.x_height * size;
    const float down = across * static_cast<float>(std::max(1.0, std::round(x_height)) / x_height);
    const float shift = static_cast<float>(place) / kPlaces;
    const int index = stbtt_FindGlyphIndex(&from.font, static_cast<int>(character));
    int right = 0, bottom = 0;
    stbtt_GetGlyphBitmapBoxSubpixel(&from.font, index, across, down, shift, 0, &result.left, &result.top, &right, &bottom);
    result.width = right - result.left;
    result.height = bottom - result.top;
    if (result.width <= 0 || result.height <= 0) return result;
    result.alpha.resize(static_cast<std::size_t>(result.width) * result.height);
    stbtt_MakeGlyphBitmapSubpixel(&from.font, result.alpha.data(), result.width, result.height, result.width, across, down,
                                  shift, 0, index);
    return result;
}

std::size_t count_characters(const std::string& text) {
    return static_cast<std::size_t>(
        std::count_if(text.begin(), text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

/** Tells LVGL's line breaking how wide a character is. */
lv_font_t metrics(const Face& face) {
    lv_font_t font{};
    font.get_glyph_dsc = [](const lv_font_t* self, lv_font_glyph_dsc_t* glyph, std::uint32_t character, std::uint32_t) {
        glyph->adv_w = character < 0x20 ? 0 : static_cast<std::uint16_t>(static_cast<const Face*>(self->dsc)->advance());
        return true;
    };
    font.dsc = &face;
    font.line_height = face.px;
    return font;
}

} // namespace

int Face::width(const std::string& text) const { return static_cast<int>(count_characters(text)) * advance(); }

std::string Face::shorten(const std::string& text, int width) const {
    if (this->width(text) <= width) return text;
    std::string result = text;
    while (!result.empty() && this->width(result + kDots) > width) {
        while (!result.empty() && (static_cast<unsigned char>(result.back()) & 0xC0) == 0x80) result.pop_back();
        if (!result.empty()) result.pop_back();
    }
    return result + kDots;
}

std::vector<std::string> Face::wrap(const std::string& text, int width, int max_lines) const {
    const lv_font_t font = metrics(*this);
    std::vector<std::string> lines;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t taken = lv_text_get_next_line(text.c_str() + at, &font, 0, width, nullptr, LV_TEXT_FLAG_NONE);
        if (taken == 0) break;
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
        while (next < line.text.size()) {
            const std::uint32_t character = lv_text_encoded_next(line.text.c_str(), &next);
            const int place = static_cast<int>(std::lround(x * kPlaces));
            const Glyph& g = glyph(face, face.px * factor, character, place % kPlaces);
            const int left = place / kPlaces + g.left, top = line.baseline - area.y1 + g.top;
            for (int row = std::max(0, -top); row < g.height && top + row < height; ++row) {
                for (int column = std::max(0, -left); column < g.width && left + column < width; ++column) {
                    std::uint8_t& target = mask.alpha[static_cast<std::size_t>(top + row) * width + left + column];
                    target = std::max(target, g.alpha[static_cast<std::size_t>(row) * g.width + column]);
                }
            }
            x += face.advance() * factor;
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
