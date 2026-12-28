#include "touch/mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

namespace alabaster_screen::ui {

using namespace theme;

namespace {

constexpr Color kLow = kBlue;
constexpr Color kMiddle = mix(kWhite, 92, kBlack);
constexpr Color kHigh = kVermillion;
constexpr double kFullColor = 0.11;

// The camera is `scene.ts` in Alabaster's bedMesh feature: its right front angle, in perspective.
constexpr double kElevation = 25;
constexpr double kTurn = 40;
constexpr double kDistance = 4;
/** The height of the box against the shorter side of the bed. */
constexpr double kBoxHeight = 0.85;
/** The height axis spans at least this many millimetres either way, so a good bed looks flat. */
constexpr double kHeightAxis = 0.5;

/** Pixels are drawn at this multiple and averaged, which smooths the edges. */
constexpr int kOversampling = 2;
constexpr int kMostWires = 40;
constexpr double kWireOpacity = 0.45;
constexpr double kGuideOpacity = 0.3;
/** Lifts the wires off the surface they lie on. */
constexpr double kWireDepth = 0.004;

struct Point {
    double x = 0;
    double y = 0;
    double depth = 0; // larger is nearer
};

class Camera {
public:
    Camera(const MeshArea& bed, double height_axis, const Rect& room)
        : center_x_((bed.min_x + bed.max_x) / 2), center_y_((bed.min_y + bed.max_y) / 2),
          longest_(std::max(bed.max_x - bed.min_x, bed.max_y - bed.min_y)),
          height_scale_(std::min(bed.max_x - bed.min_x, bed.max_y - bed.min_y) / longest_ * kBoxHeight / 2 / height_axis) {
        double left = std::numeric_limits<double>::max(), top = left, right = -left, bottom = -left;
        for (double x : {bed.min_x, bed.max_x}) {
            for (double y : {bed.min_y, bed.max_y}) {
                for (double z : {-height_axis, height_axis}) {
                    const Point p = place(x, y, z);
                    left = std::min(left, p.x);
                    right = std::max(right, p.x);
                    top = std::min(top, p.y);
                    bottom = std::max(bottom, p.y);
                }
            }
        }
        scale_ = std::min(room.w / (right - left), room.h / (bottom - top));
        offset_x_ = room.x + room.w / 2.0 - (left + right) / 2 * scale_;
        offset_y_ = room.y + room.h / 2.0 - (top + bottom) / 2 * scale_;
    }

    Point place(double x, double y, double z) const {
        constexpr double kRadians = 3.14159265358979323846 / 180;
        static const double sin_a = std::sin(kElevation * kRadians), cos_a = std::cos(kElevation * kRadians);
        static const double sin_b = std::sin(kTurn * kRadians), cos_b = std::cos(kTurn * kRadians);
        const double across = (x - center_x_) / longest_;
        const double nearer = -(y - center_y_) / longest_;
        const double up = z * height_scale_;
        const double turned_x = across * cos_b - nearer * sin_b;
        const double turned_y = across * sin_b + nearer * cos_b;
        const double depth = turned_y * cos_a + up * sin_a;
        const double lens = kDistance / (kDistance - depth);
        return {turned_x * lens * scale_ + offset_x_, (turned_y * sin_a - up * cos_a) * lens * scale_ + offset_y_, depth};
    }

private:
    double center_x_;
    double center_y_;
    double longest_;
    double height_scale_;
    double scale_ = 1;
    double offset_x_ = 0;
    double offset_y_ = 0;
};

/** Pixels with a depth each, so what is nearer covers what is behind it whatever the order. */
class Canvas {
public:
    Canvas(int width, int height, double factor, Color background)
        : enlargement_(factor * kOversampling), line_width_(std::max(1, static_cast<int>(std::lround(enlargement_)))),
          width_(static_cast<int>(std::lround(width * factor)) * kOversampling),
          height_(static_cast<int>(std::lround(height * factor)) * kOversampling),
          colors_(static_cast<std::size_t>(width_) * height_, background),
          depths_(colors_.size(), -std::numeric_limits<float>::max()) {}

    struct Corner {
        Point at;
        double height;
    };

    void triangle(Corner a, Corner b, Corner c, const std::array<Color, 256>& ramp, double full_color) {
        for (Corner* corner : {&a, &b, &c}) enlarge(corner->at);
        const double area = (b.at.x - a.at.x) * (c.at.y - a.at.y) - (c.at.x - a.at.x) * (b.at.y - a.at.y);
        if (area == 0) return;
        const int left = std::max(0, static_cast<int>(std::floor(std::min({a.at.x, b.at.x, c.at.x}))));
        const int right = std::min(width_ - 1, static_cast<int>(std::ceil(std::max({a.at.x, b.at.x, c.at.x}))));
        const int top = std::max(0, static_cast<int>(std::floor(std::min({a.at.y, b.at.y, c.at.y}))));
        const int bottom = std::min(height_ - 1, static_cast<int>(std::ceil(std::max({a.at.y, b.at.y, c.at.y}))));
        for (int y = top; y <= bottom; ++y) {
            for (int x = left; x <= right; ++x) {
                const double px = x + 0.5, py = y + 0.5;
                const double in_b = ((px - a.at.x) * (c.at.y - a.at.y) - (c.at.x - a.at.x) * (py - a.at.y)) / area;
                const double in_c = ((b.at.x - a.at.x) * (py - a.at.y) - (px - a.at.x) * (b.at.y - a.at.y)) / area;
                const double in_a = 1 - in_b - in_c;
                if (in_a < 0 || in_b < 0 || in_c < 0) continue;
                const auto depth = static_cast<float>(in_a * a.at.depth + in_b * b.at.depth + in_c * c.at.depth);
                const std::size_t i = index(x, y);
                if (depth <= depths_[i]) continue;
                depths_[i] = depth;
                const double height = in_a * a.height + in_b * b.height + in_c * c.height;
                colors_[i] = ramp[static_cast<std::size_t>(std::clamp(height / full_color, -1.0, 1.0) * 127.5 + 127.5)];
            }
        }
    }

    /** One unit wide. */
    void line(Point a, Point b, Color color, double opacity, double lift = 0) {
        enlarge(a);
        enlarge(b);
        const bool steep = std::abs(b.y - a.y) > std::abs(b.x - a.x);
        const double from = steep ? a.y : a.x, to = steep ? b.y : b.x;
        const double length = to - from;
        if (length == 0) return;
        const int first = static_cast<int>(std::lround(std::min(from, to)));
        const int last = static_cast<int>(std::lround(std::max(from, to)));
        const int percent = static_cast<int>(std::lround(opacity * 100));
        for (int along = first; along < last; ++along) {
            const double t = std::clamp((along + 0.5 - from) / length, 0.0, 1.0);
            const double across = steep ? a.x + (b.x - a.x) * t : a.y + (b.y - a.y) * t;
            const auto depth = static_cast<float>(a.depth + (b.depth - a.depth) * t + lift);
            const int start = static_cast<int>(std::lround(across - line_width_ / 2.0));
            for (int side = start; side < start + line_width_; ++side) {
                const int x = steep ? side : along, y = steep ? along : side;
                if (x < 0 || y < 0 || x >= width_ || y >= height_) continue;
                const std::size_t i = index(x, y);
                if (depth > depths_[i]) colors_[i] = mix(color, percent, colors_[i]);
            }
        }
    }

    Thumbnail picture() const {
        const int width = width_ / kOversampling, height = height_ / kOversampling;
        std::vector<std::uint8_t> pixels;
        pixels.reserve(static_cast<std::size_t>(width) * height * 4);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                for (int shift = 0; shift <= 16; shift += 8) {
                    unsigned sum = 0;
                    for (int i = 0; i < kOversampling * kOversampling; ++i) {
                        const Color color = colors_[index(x * kOversampling + i % kOversampling, y * kOversampling + i / kOversampling)];
                        sum += (color >> shift) & 0xFF;
                    }
                    pixels.push_back(static_cast<std::uint8_t>(sum / (kOversampling * kOversampling)));
                }
                pixels.push_back(0xFF);
            }
        }
        return {width, height, std::move(pixels)};
    }

private:
    std::size_t index(int x, int y) const { return static_cast<std::size_t>(y) * width_ + x; }
    void enlarge(Point& p) const {
        p.x *= enlargement_;
        p.y *= enlargement_;
    }

    double enlargement_;
    int line_width_;
    int width_;
    int height_;
    std::vector<Color> colors_;
    std::vector<float> depths_;
};

/** 1, 2 or 5 times a power of ten, whichever divides `span` into about four. */
double tick_step(double span) {
    const double rough = span / 4;
    const double magnitude = std::pow(10, std::floor(std::log10(rough)));
    const double lead = rough / magnitude;
    return magnitude * (lead < 1.414 ? 1 : lead < 3.162 ? 2 : lead < 7.071 ? 5 : 10);
}

std::vector<double> ticks(double low, double high, double step) {
    std::vector<double> values;
    for (double i = std::ceil(low / step - 1e-6); i * step <= high + step * 1e-6; ++i) values.push_back(i * step + 0.0);
    return values;
}

/** The rows or columns that get a wire: all of them, or a selection of a dense mesh. */
std::vector<std::size_t> wires(std::size_t count) {
    const std::size_t step = (count + kMostWires - 1) / kMostWires;
    std::vector<std::size_t> result;
    for (std::size_t i = 0; i + 1 < count; i += step) result.push_back(i);
    result.push_back(count - 1);
    return result;
}

bool is_surface(const std::vector<std::vector<double>>& points) {
    return points.size() >= 2 && points.front().size() >= 2 &&
           std::all_of(points.begin(), points.end(), [&](const auto& row) { return row.size() == points.front().size(); });
}

} // namespace

double full_color_height(const std::vector<std::vector<double>>& points) {
    double full = kFullColor;
    for (const auto& row : points) {
        for (double value : row) full = std::max(full, std::abs(value));
    }
    return full;
}

Color mesh_color(double height, double full_color) {
    const int strength = static_cast<int>(std::lround(std::min(1.0, std::abs(height) / full_color) * 100));
    return mix(height < 0 ? kLow : kHigh, strength, kMiddle);
}

std::optional<MeshSurface> mesh_surface(const PrinterState& state) {
    if (!state.mesh || state.mesh->profile.empty()) return std::nullopt;
    const BedMesh& mesh = *state.mesh;
    const auto& heights = is_surface(mesh.surface) ? mesh.surface : mesh.points;
    if (!is_surface(heights)) return std::nullopt;

    const Motion& motion = state.motion;
    MeshArea bed{motion.minimum[0].value_or(0), motion.minimum[1].value_or(0), motion.maximum[0].value_or(0),
                 motion.maximum[1].value_or(0)};
    MeshArea area{mesh.minimum[0], mesh.minimum[1], mesh.maximum[0], mesh.maximum[1]};
    if (!area.valid()) area = bed.valid() ? bed : MeshArea{0, 0, 200, 200};
    if (!bed.valid()) bed = area;
    return MeshSurface{heights, area, bed, full_color_height(mesh.points)};
}

MeshPicture draw_mesh(const MeshSurface& surface, int width, int height, double factor) {
    const auto& heights = surface.heights;
    const MeshArea& area = surface.area;
    const MeshArea& bed = surface.bed;

    double reach = 0;
    for (const auto& row : heights) {
        for (double value : row) reach = std::max(reach, std::abs(value));
    }
    const double top = std::max(kHeightAxis, std::ceil(reach * 10) / 10);
    const Camera camera(bed, top, {52, 14, width - 104, height - 44});
    Canvas canvas(width, height, factor, kSurfaceRaised);

    std::array<Color, 256> ramp{};
    for (std::size_t i = 0; i < ramp.size(); ++i) {
        ramp[i] = mesh_color((static_cast<double>(i) - 127.5) / 127.5, 1);
    }
    const std::size_t rows = heights.size(), columns = heights.front().size();
    std::vector<std::vector<Canvas::Corner>> corners(rows);
    for (std::size_t row = 0; row < rows; ++row) {
        const double y = area.min_y + (area.max_y - area.min_y) * static_cast<double>(row) / static_cast<double>(rows - 1);
        for (std::size_t column = 0; column < columns; ++column) {
            const double x =
                area.min_x + (area.max_x - area.min_x) * static_cast<double>(column) / static_cast<double>(columns - 1);
            corners[row].push_back({camera.place(x, y, heights[row][column]), heights[row][column]});
        }
    }
    for (std::size_t row = 0; row + 1 < rows; ++row) {
        for (std::size_t column = 0; column + 1 < columns; ++column) {
            const auto &a = corners[row][column], &b = corners[row][column + 1];
            const auto &c = corners[row + 1][column + 1], &d = corners[row + 1][column];
            canvas.triangle(a, b, c, ramp, surface.full_color);
            canvas.triangle(a, c, d, ramp, surface.full_color);
        }
    }
    for (std::size_t row : wires(rows)) {
        for (std::size_t column = 0; column + 1 < columns; ++column) {
            canvas.line(corners[row][column].at, corners[row][column + 1].at, kBlack, kWireOpacity, kWireDepth);
        }
    }
    for (std::size_t column : wires(columns)) {
        for (std::size_t row = 0; row + 1 < rows; ++row) {
            canvas.line(corners[row][column].at, corners[row + 1][column].at, kBlack, kWireOpacity, kWireDepth);
        }
    }

    // The box: its floor and the two walls behind the bed.
    const double ground = std::min(tick_step(bed.max_x - bed.min_x), tick_step(bed.max_y - bed.min_y));
    const std::vector<double> xs = ticks(bed.min_x, bed.max_x, ground), ys = ticks(bed.min_y, bed.max_y, ground);
    const std::vector<double> zs = ticks(-top, top, tick_step(2 * top));
    const auto guide = [&](std::array<double, 3> from, std::array<double, 3> to) {
        canvas.line(camera.place(from[0], from[1], from[2]), camera.place(to[0], to[1], to[2]), kWhite, kGuideOpacity);
    };
    for (double x : xs) {
        guide({x, bed.min_y, -top}, {x, bed.max_y, -top});
        guide({x, bed.max_y, -top}, {x, bed.max_y, top});
    }
    for (double y : ys) {
        guide({bed.min_x, y, -top}, {bed.max_x, y, -top});
        guide({bed.min_x, y, -top}, {bed.min_x, y, top});
    }
    for (double z : zs) {
        guide({bed.min_x, bed.max_y, z}, {bed.max_x, bed.max_y, z});
        guide({bed.min_x, bed.min_y, z}, {bed.min_x, bed.max_y, z});
    }

    MeshPicture result;
    const auto label = [&](const Point& at, double dx, double dy, Align align, const char* format, double value) {
        char text[16];
        std::snprintf(text, sizeof text, format, value);
        result.labels.push_back({static_cast<int>(std::lround(at.x + dx)), static_cast<int>(std::lround(at.y + dy)), align, text});
    };
    for (double x : xs) label(camera.place(x, bed.min_y, -top), -6, 13, Align::Right, "%.0f", x);
    for (double y : ys) label(camera.place(bed.max_x, y, -top), 6, 13, Align::Left, "%.0f", y);
    for (double z : zs) label(camera.place(bed.min_x, bed.min_y, z), -8, 0, Align::Right, "%+.1f", z);
    result.pixels = canvas.picture();
    return result;
}

} // namespace alabaster_screen::ui
