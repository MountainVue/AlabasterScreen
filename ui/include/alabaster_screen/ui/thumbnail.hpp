#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace alabaster_screen::ui {

/** A slicer thumbnail, decoded. Pixels are BGRA, four bytes each. */
class Thumbnail {
public:
    /** An empty thumbnail when the data is not a usable PNG. */
    static Thumbnail decode_png(const std::uint8_t* data, std::size_t size);

    Thumbnail() = default;
    Thumbnail(int width, int height, std::vector<std::uint8_t> pixels);

    bool empty() const { return pixels_.empty(); }
    int width() const { return width_; }
    int height() const { return height_; }
    const std::vector<std::uint8_t>& pixels() const { return pixels_; }

    /** The rows the model occupies, inside the transparent margin slicers leave. */
    int content_top() const { return content_top_; }
    int content_bottom() const { return content_bottom_; }

    /** Resized to fit `max_width` x `max_height`, keeping its proportions. */
    Thumbnail scaled(int max_width, int max_height) const;
    Thumbnail greyscale() const;

private:
    int width_ = 0;
    int height_ = 0;
    int content_top_ = 0;
    int content_bottom_ = 0;
    std::vector<std::uint8_t> pixels_;
};

} // namespace alabaster_screen::ui
