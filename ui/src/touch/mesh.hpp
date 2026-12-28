#pragma once

#include "touch/painter.hpp"

#include "alabaster_screen/printer_state.hpp"
#include "alabaster_screen/ui/thumbnail.hpp"

#include <optional>
#include <string>
#include <vector>

namespace alabaster_screen::ui {

/** The distance from flat, in millimetres, that takes the full colour. */
double full_color_height(const std::vector<std::vector<double>>& points);
/** Alabaster's mesh colours: blue below the middle, red above it. */
theme::Color mesh_color(double height, double full_color);

/** A part of the bed, in millimetres. */
struct MeshArea {
    double min_x = 0;
    double min_y = 0;
    double max_x = 0;
    double max_y = 0;

    bool valid() const { return max_x > min_x && max_y > min_y; }
    bool operator==(const MeshArea& o) const {
        return min_x == o.min_x && min_y == o.min_y && max_x == o.max_x && max_y == o.max_y;
    }
};

/** What the 3D view draws. */
struct MeshSurface {
    std::vector<std::vector<double>> heights; // rows from the front of the bed, all as long
    MeshArea area;
    MeshArea bed;
    double full_color = 0;

    bool operator==(const MeshSurface& o) const {
        return heights == o.heights && area == o.area && bed == o.bed && full_color == o.full_color;
    }
};

/** Nothing when no mesh is loaded, or it is too small to be a surface. */
std::optional<MeshSurface> mesh_surface(const PrinterState& state);

/** A number on one of the axes, placed inside the picture. */
struct MeshLabel {
    int x = 0;
    int middle = 0;
    Align align = Align::Center;
    std::string text;
};

struct MeshPicture {
    Thumbnail pixels;
    lv_image_dsc_t image{};
    std::vector<MeshLabel> labels;
};

/**
 * Seen from above the front right corner, as Alabaster's 3D view is before it is turned. Leaves `image` empty.
 * The size and the labels are in layout units, and the picture has `factor` pixels for each.
 */
MeshPicture draw_mesh(const MeshSurface& surface, int width, int height, double factor);

} // namespace alabaster_screen::ui
