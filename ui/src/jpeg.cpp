#include "alabaster_screen/ui/thumbnail.hpp"

#include <lvgl.h>
#include <src/libs/tjpgd/tjpgd.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace alabaster_screen::ui {

namespace {

constexpr std::size_t kWorkspace = 16 * 1024;

struct Decoding {
    const std::uint8_t* data;
    std::size_t left;
    /** Where a source column and a source row end up: their sum is the place of the target pixel. */
    std::vector<std::size_t> column, row;
    /** Blue, green, red and the number of source pixels added, for each target pixel. */
    std::vector<std::uint32_t> sums;
};

std::size_t read(JDEC* decoder, std::uint8_t* target, std::size_t size) {
    auto& decoding = *static_cast<Decoding*>(decoder->device);
    size = std::min(size, decoding.left);
    if (target != nullptr) std::memcpy(target, decoding.data, size);
    decoding.data += size;
    decoding.left -= size;
    return size;
}

int add_block(JDEC* decoder, void* pixels, JRECT* block) {
    auto& decoding = *static_cast<Decoding*>(decoder->device);
    const auto* p = static_cast<const std::uint8_t*>(pixels);
    for (std::size_t y = block->top; y <= block->bottom; ++y) {
        for (std::size_t x = block->left; x <= block->right; ++x, p += 3) {
            std::uint32_t* sum = &decoding.sums[(decoding.column[x] + decoding.row[y]) * 4];
            for (int c = 0; c < 3; ++c) sum[c] += p[c];
            ++sum[3];
        }
    }
    return 1;
}

} // namespace

Thumbnail decode_jpeg(const std::uint8_t* data, std::size_t size, int max_width, int max_height,
                      const Orientation& orientation) {
    if (max_width <= 0 || max_height <= 0) return {};
    Decoding decoding{data, size, {}, {}, {}};
    std::vector<std::uint32_t> workspace(kWorkspace / sizeof(std::uint32_t));
    JDEC decoder;
    if (jd_prepare(&decoder, read, workspace.data(), kWorkspace, &decoding) != JDR_OK) return {};
    const int width = decoder.width, height = decoder.height;
    if (width == 0 || height == 0) return {};

    const bool sideways = orientation.degrees == 90 || orientation.degrees == 270;
    const int upright_width = sideways ? height : width, upright_height = sideways ? width : height;
    const double scale = std::min({1.0, static_cast<double>(max_width) / upright_width,
                                   static_cast<double>(max_height) / upright_height});
    const int w = std::max(1, static_cast<int>(std::lround(upright_width * scale)));
    const int h = std::max(1, static_cast<int>(std::lround(upright_height * scale)));
    const auto target_column = [&](int x) { return static_cast<std::size_t>(std::int64_t{x} * w / upright_width); };
    const auto target_row = [&](int y) { return static_cast<std::size_t>(std::int64_t{y} * h / upright_height) * w; };

    const bool right_to_left = orientation.degrees == 180 || orientation.degrees == 270;
    const bool bottom_to_top = orientation.degrees == 90 || orientation.degrees == 180;
    for (int x = 0; x < width; ++x) {
        const int at = orientation.flip_horizontal != right_to_left ? width - 1 - x : x;
        decoding.column.push_back(sideways ? target_row(at) : target_column(at));
    }
    for (int y = 0; y < height; ++y) {
        const int at = orientation.flip_vertical != bottom_to_top ? height - 1 - y : y;
        decoding.row.push_back(sideways ? target_column(at) : target_row(at));
    }
    decoding.sums.resize(static_cast<std::size_t>(w) * h * 4);
    if (jd_decomp(&decoder, add_block, 0) != JDR_OK) return {};

    std::vector<std::uint8_t> pixels(decoding.sums.size());
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        const std::uint32_t count = std::max<std::uint32_t>(1, decoding.sums[i + 3]);
        for (std::size_t c = 0; c < 3; ++c) pixels[i + c] = static_cast<std::uint8_t>(decoding.sums[i + c] / count);
        pixels[i + 3] = 255;
    }
    Thumbnail picture(w, h, std::move(pixels));
    return scale < 1 ? picture : picture.scaled(max_width, max_height);
}

} // namespace alabaster_screen::ui
