#pragma once

#include <algorithm>
#include <cmath>

namespace alabaster_screen::ui {

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    int right() const { return x + w; }
    int bottom() const { return y + h; }
    bool operator==(const Rect& o) const { return x == o.x && y == o.y && w == o.w && h == o.h; }
};

/**
 * Pages are laid out in units, of which the smaller side of the mockup always
 * fills the screen. Screens of the same proportions therefore have the same
 * number of units, and show the same page at another size.
 */
class Scale {
public:
    static constexpr int kMockupWidth = 800;
    static constexpr int kMockupHeight = 480;

    Scale() = default;
    Scale(int width, int height)
        : factor_(std::min(static_cast<double>(width) / kMockupWidth, static_cast<double>(height) / kMockupHeight)),
          width_(static_cast<int>(std::lround(width / factor_))), height_(static_cast<int>(std::lround(height / factor_))),
          across_(static_cast<double>(width) / width_), down_(static_cast<double>(height) / height_) {}

    bool operator==(const Scale& o) const { return across_ == o.across_ && down_ == o.down_; }

    /** The screen, in units. */
    int width() const { return width_; }
    int height() const { return height_; }

    /** Pixels per unit. */
    double factor() const { return factor_; }
    double x(double units) const { return units * across_; }
    double y(double units) const { return units * down_; }
    /** A length that stands alone, in whole pixels. What is there at all stays visible. */
    int length(int units) const { return units <= 0 ? units : std::max(1, round(units * factor_)); }

    /** Neighbours stay neighbours, while lines keep their thickness and squares stay square. */
    Rect pixels(const Rect& r) const {
        if (r.w == r.h) {
            const int side = length(r.w);
            return {round(x(r.x + r.w / 2.0) - side / 2.0), round(y(r.y + r.h / 2.0) - side / 2.0), side, side};
        }
        const int left = round(x(r.x)), top = round(y(r.y));
        return {left, top, r.w <= kThin ? length(r.w) : round(x(r.right())) - left,
                r.h <= kThin ? length(r.h) : round(y(r.bottom())) - top};
    }

private:
    static constexpr int kThin = 2;
    static int round(double value) { return static_cast<int>(std::lround(value)); }

    double factor_ = 1;
    int width_ = kMockupWidth;
    int height_ = kMockupHeight;
    double across_ = 1;
    double down_ = 1;
};

} // namespace alabaster_screen::ui
