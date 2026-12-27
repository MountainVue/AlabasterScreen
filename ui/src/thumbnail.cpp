#include "alabaster_screen/ui/thumbnail.hpp"

#include <lvgl.h>
// Without this the header includes <string> and <vector> inside extern "C".
#define LODEPNG_NO_COMPILE_CPP
#include <src/libs/lodepng/lodepng.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace alabaster_screen::ui {

namespace {

constexpr unsigned kMaxSide = 2048;
constexpr int kVisibleAlpha = 32;

std::uint32_t big_endian(const std::uint8_t* p) {
    return (std::uint32_t{p[0]} << 24) | (std::uint32_t{p[1]} << 16) | (std::uint32_t{p[2]} << 8) | p[3];
}

} // namespace

Thumbnail Thumbnail::decode_png(const std::uint8_t* data, std::size_t size) {
    // The size comes first in a PNG, so an absurd one is refused before anything is allocated for it.
    if (size < 24 || big_endian(data + 16) - 1 >= kMaxSide || big_endian(data + 20) - 1 >= kMaxSide) return {};

    unsigned width = 0;
    unsigned height = 0;
    lv_draw_buf_t* decoded = nullptr; // LVGL's lodepng hands back a draw buffer behind this signature
    const unsigned error = lodepng_decode32(reinterpret_cast<unsigned char**>(&decoded), &width, &height, data, size);
    Thumbnail result;
    if (error == 0 && decoded != nullptr) {
        std::vector<std::uint8_t> pixels(decoded->data, decoded->data + std::size_t{width} * height * 4);
        for (std::size_t i = 0; i < pixels.size(); i += 4) std::swap(pixels[i], pixels[i + 2]);
        result = Thumbnail(static_cast<int>(width), static_cast<int>(height), std::move(pixels));
    }
    if (decoded != nullptr) lv_draw_buf_destroy(decoded);
    return result;
}

Thumbnail::Thumbnail(int width, int height, std::vector<std::uint8_t> pixels)
    : width_(width), height_(height), content_bottom_(height), pixels_(std::move(pixels)) {
    auto row_visible = [&](int y) {
        for (int x = 0; x < width_; ++x) {
            if (pixels_[(static_cast<std::size_t>(y) * width_ + x) * 4 + 3] >= kVisibleAlpha) return true;
        }
        return false;
    };
    while (content_top_ < height_ && !row_visible(content_top_)) ++content_top_;
    while (content_bottom_ > content_top_ && !row_visible(content_bottom_ - 1)) --content_bottom_;
}

Thumbnail Thumbnail::scaled(int max_width, int max_height) const {
    if (empty() || max_width <= 0 || max_height <= 0) return {};
    const double scale = std::min(static_cast<double>(max_width) / width_, static_cast<double>(max_height) / height_);
    const int w = std::max(1, static_cast<int>(std::lround(width_ * scale)));
    const int h = std::max(1, static_cast<int>(std::lround(height_ * scale)));

    // Averages the source area behind each pixel, weighted by alpha so the
    // transparent surroundings do not darken the edges.
    std::vector<std::uint8_t> out(static_cast<std::size_t>(w) * h * 4);
    for (int y = 0; y < h; ++y) {
        const double y0 = y / scale, y1 = std::min<double>(height_, (y + 1) / scale);
        for (int x = 0; x < w; ++x) {
            const double x0 = x / scale, x1 = std::min<double>(width_, (x + 1) / scale);
            double sum[3] = {0, 0, 0}, alpha = 0, area = 0;
            for (int sy = static_cast<int>(y0); sy < height_ && sy < y1; ++sy) {
                const double wy = std::min<double>(sy + 1, y1) - std::max<double>(sy, y0);
                for (int sx = static_cast<int>(x0); sx < width_ && sx < x1; ++sx) {
                    const double weight = wy * (std::min<double>(sx + 1, x1) - std::max<double>(sx, x0));
                    const std::uint8_t* p = &pixels_[(static_cast<std::size_t>(sy) * width_ + sx) * 4];
                    area += weight;
                    alpha += weight * p[3];
                    for (int c = 0; c < 3; ++c) sum[c] += weight * p[3] * p[c];
                }
            }
            std::uint8_t* target = &out[(static_cast<std::size_t>(y) * w + x) * 4];
            if (area > 0 && alpha > 0) {
                for (int c = 0; c < 3; ++c) target[c] = static_cast<std::uint8_t>(std::lround(sum[c] / alpha));
                target[3] = static_cast<std::uint8_t>(std::lround(alpha / area));
            }
        }
    }
    return Thumbnail(w, h, std::move(out));
}

Thumbnail Thumbnail::greyscale() const {
    Thumbnail result = *this;
    for (std::size_t i = 0; i < result.pixels_.size(); i += 4) {
        std::uint8_t* p = &result.pixels_[i];
        const auto grey = static_cast<std::uint8_t>((p[0] * 72 + p[1] * 715 + p[2] * 213) / 1000);
        p[0] = p[1] = p[2] = grey;
    }
    return result;
}

} // namespace alabaster_screen::ui
