#include "touch/painter.hpp"

#include "alabaster_screen/script.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <tuple>
#include <utility>

namespace alabaster_screen::ui {

namespace {

// Source Code Pro's line box is 0.984 em above the baseline and 0.273 em
// below it, so the baseline sits this far under the middle.
constexpr double kBaselineBelowMiddle = 0.3555;

constexpr int kNearEnd = 30;
constexpr int kScrollAfter = 10;

auto tie_style(const Painter::BoxStyle& s) {
    return std::tie(s.fill, s.fill_opacity, s.border, s.border_opacity, s.border_width, s.radius, s.modal);
}

} // namespace

bool Painter::Node::operator==(const Node& o) const {
    const auto same_point = [](const lv_point_precise_t& a, const lv_point_precise_t& b) {
        return a.x == b.x && a.y == b.y;
    };
    return kind == o.kind && parent == o.parent && rect == o.rect && opacity == o.opacity && tie_style(box) == tie_style(o.box) &&
           command == o.command && key == o.key && lines == o.lines && face.weight == o.face.weight &&
           face.px == o.face.px && color == o.color && image == o.image && tinted == o.tinted &&
           from_row == o.from_row && line_width == o.line_width &&
           std::equal(points.begin(), points.end(), o.points.begin(), o.points.end(), same_point);
}

Scale scale_of(lv_obj_t* object) {
    lv_display_t* display = lv_obj_get_display(object);
    return {lv_display_get_horizontal_resolution(display), lv_display_get_vertical_resolution(display)};
}

Painter::~Painter() {
    if (screen_ != nullptr && lv_is_initialized() && lv_obj_is_valid(screen_)) drop_from(0);
}

void Painter::begin(lv_obj_t* screen, std::string_view language) {
    screen_ = screen;
    set_text_language(language);
    if (language_ != language) {
        // The same characters can look different now.
        drop_from(0);
        language_ = language;
    }
    const Scale scale = scale_of(screen);
    if (!(scale == scale_)) {
        drop_from(0);
        icons_.clear();
        scrolled_.clear();
        scale_ = scale;
    }
    for (lv_indev_t* finger = lv_indev_get_next(nullptr); finger; finger = lv_indev_get_next(finger)) {
        lv_indev_set_scroll_limit(finger, static_cast<std::uint8_t>(std::min(255, scale_.length(kScrollAfter))));
    }
    // Without this, LVGL hands a touch that starts on the background to the first button it slides onto.
    lv_obj_add_flag(screen, LV_OBJ_FLAG_PRESS_LOCK);
    next_ = 0;
    dimmed_ = false;
    parent_ = nullptr;
}

void Painter::end_scroll() {
    if (is_log_) {
        lv_obj_update_layout(parent_);
        if (at_end_) {
            lv_obj_scroll_to_y(parent_, lv_obj_get_scroll_y(parent_) + lv_obj_get_scroll_bottom(parent_), LV_ANIM_OFF);
        }
        away_from_end_ = lv_obj_get_scroll_bottom(parent_) >= scale_.length(kNearEnd);
        parent_ = nullptr;
        return;
    }
    // Only now does it hold enough to scroll that far.
    const auto found = scrolled_.find(scroll_key_);
    if (new_area_ && found != scrolled_.end()) {
        lv_obj_update_layout(parent_);
        const int furthest = std::max(0, static_cast<int>(lv_obj_get_scroll_bottom(parent_)));
        lv_obj_scroll_to_y(parent_, std::min(found->second, furthest), LV_ANIM_OFF);
    }
    parent_ = nullptr;
}

void Painter::end() { drop_from(next_); }

void Painter::drop_from(std::size_t index) {
    // Backwards, because a scroll area takes what is drawn in it along.
    for (std::size_t i = slots_.size(); i-- > index;) {
        if (slots_[i]->object == held_) {
            // LVGL would otherwise press whatever takes its place under the finger.
            for (lv_indev_t* finger = lv_indev_get_next(nullptr); finger; finger = lv_indev_get_next(finger)) {
                lv_indev_wait_release(finger);
            }
            held_ = nullptr;
        }
        if (slots_[i]->node.kind == Kind::Scroll) {
            scrolled_[slots_[i]->node.key] = lv_obj_get_scroll_y(slots_[i]->object);
        }
        lv_obj_delete(slots_[i]->object);
    }
    slots_.resize(std::min(index, slots_.size()));
}

void Painter::place(Node node) {
    if (parent_ != nullptr) {
        node.parent = parent_;
        node.rect.x -= scroll_area_.x;
        node.rect.y -= scroll_area_.y;
    }
    if (next_ < slots_.size()) {
        const Node& current = slots_[next_]->node;
        // A button that now does something else is a new button, so a finger
        // already on it cannot trigger what it did not aim at.
        if (current.kind != node.kind || current.parent != node.parent || !(current.command == node.command)) drop_from(next_);
    }
    if (next_ == slots_.size()) {
        auto slot = std::make_unique<Slot>();
        slot->object = create(node);
        if (node.kind == Kind::Scroll) new_area_ = true;
        lv_obj_set_user_data(slot->object, this);
        slot->node = std::move(node);
        listen(*slot);
        apply(*slot);
        slots_.push_back(std::move(slot));
    } else if (!(slots_[next_]->node == node)) {
        Slot& slot = *slots_[next_];
        slot.node = std::move(node);
        apply(slot);
    }
    ++next_;
}

void Painter::listen(Slot& slot) {
    const Node& node = slot.node;
    if (node.command || node.box.modal || node.kind == Kind::Scroll) {
        lv_obj_add_event_cb(slot.object, on_touch, LV_EVENT_ALL, &slot);
    }
}

void Painter::on_touch(lv_event_t* event) {
    const auto* slot = static_cast<const Slot*>(lv_event_get_user_data(event));
    lv_obj_t* object = slot->object;
    auto* painter = static_cast<Painter*>(lv_obj_get_user_data(object));
    const auto finger_is_here = [&] {
        lv_point_t point;
        lv_indev_get_point(lv_indev_active(), &point);
        return lv_indev_search_obj(painter->screen_, &point) == object;
    };
    switch (lv_event_get_code(event)) {
    case LV_EVENT_PRESSED: painter->held_ = object; break;
    case LV_EVENT_PRESSING:
        if (slot->node.command) lv_obj_set_state(object, LV_STATE_PRESSED, finger_is_here());
        break;
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST: painter->held_ = nullptr; break;
    case LV_EVENT_CLICKED: {
        if (!slot->node.command || !finger_is_here()) break;
        // Copied first: the handler may redraw, which can delete this very slot.
        const Command command = *slot->node.command;
        const ActionHandler handler = painter->on_action_;
        if (handler) handler(command.action, command.argument);
        break;
    }
    default: break;
    }
}

lv_obj_t* Painter::create(const Node& node) {
    lv_obj_t* object = nullptr;
    lv_obj_t* parent = node.parent != nullptr ? node.parent : screen_;
    switch (node.kind) {
    case Kind::Label: object = lv_image_create(parent); break;
    case Kind::Line: object = lv_line_create(parent); break;
    case Kind::Box:
    case Kind::Scroll: object = lv_obj_create(parent); break;
    case Kind::Image:
        object = lv_obj_create(parent); // clips the picture inside it
        lv_obj_t* picture = lv_image_create(object);
        lv_obj_remove_flag(picture, LV_OBJ_FLAG_CLICKABLE);
        break;
    }
    lv_obj_remove_style_all(object);
    if (node.kind == Kind::Scroll) {
        lv_obj_set_scroll_dir(object, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(object, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_width(object, scale_.length(4), LV_PART_SCROLLBAR);
        lv_obj_set_style_pad_right(object, scale_.length(3), LV_PART_SCROLLBAR);
        lv_obj_set_style_radius(object, scale_.length(2), LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_color(object, lv_color_hex(theme::kWhite), LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_opa(object, theme::opacity(33), LV_PART_SCROLLBAR);
        return object;
    }
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    if (!node.command && !node.box.modal) lv_obj_remove_flag(object, LV_OBJ_FLAG_CLICKABLE);
    return object;
}

void Painter::apply(Slot& slot) {
    lv_obj_t* object = slot.object;
    const Node& node = slot.node;
    lv_obj_set_pos(object, node.rect.x, node.rect.y);
    if (node.kind != Kind::Line) lv_obj_set_size(object, node.rect.w, node.rect.h);

    switch (node.kind) {
    case Kind::Box: {
        const BoxStyle& s = node.box;
        const theme::Color fill = s.fill.value_or(theme::kBlack);
        lv_obj_set_style_radius(object, s.radius, 0);
        lv_obj_set_style_bg_color(object, lv_color_hex(fill), 0);
        lv_obj_set_style_bg_opa(object, s.fill ? s.fill_opacity : LV_OPA_TRANSP, 0);
        if (node.command) {
            const theme::Color pressed =
                theme::mix(theme::kWhite, theme::kPressedVeil, s.fill ? fill : theme::kSurfaceCanvas);
            lv_obj_set_style_bg_color(object, lv_color_hex(pressed), LV_STATE_PRESSED);
            lv_obj_set_style_bg_opa(object, LV_OPA_COVER, LV_STATE_PRESSED);
        }
        lv_obj_set_style_border_width(object, s.border ? s.border_width : 0, 0);
        lv_obj_set_style_border_color(object, lv_color_hex(s.border.value_or(0)), 0);
        lv_obj_set_style_border_opa(object, s.border_opacity, 0);
        break;
    }
    case Kind::Label: {
        if (node.rect.w == 0) {
            lv_image_set_src(object, nullptr);
            slot.text = {};
            break;
        }
        Mask text = draw_text(node.lines, node.face, scale_.factor());
        std::swap(slot.text, text);
        lv_image_set_src(object, &slot.text.image);
        lv_obj_set_style_image_opa(object, node.opacity, 0);
        lv_obj_set_style_image_recolor(object, lv_color_hex(node.color), 0);
        lv_obj_set_style_image_recolor_opa(object, LV_OPA_COVER, 0);
        break;
    }
    case Kind::Image: {
        lv_obj_t* picture = lv_obj_get_child(object, 0);
        lv_image_set_src(picture, node.image);
        lv_obj_set_pos(picture, 0, -node.from_row);
        lv_obj_set_style_image_opa(picture, node.opacity, 0);
        lv_obj_set_style_image_recolor(picture, lv_color_hex(node.color), 0);
        lv_obj_set_style_image_recolor_opa(picture, node.tinted ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        break;
    }
    case Kind::Scroll: lv_obj_scroll_to_y(object, 0, LV_ANIM_OFF); break;
    case Kind::Line:
        lv_line_set_points(object, node.points.data(), static_cast<std::uint32_t>(node.points.size()));
        lv_obj_set_style_line_color(object, lv_color_hex(node.color), 0);
        lv_obj_set_style_line_width(object, node.line_width, 0);
        lv_obj_set_style_line_rounded(object, true, 0);
        break;
    }
}

void Painter::begin_scroll(const Rect& area, const std::string& key, bool log) {
    is_log_ = log;
    const Slot* last = next_ < slots_.size() ? slots_[next_].get() : nullptr;
    const bool same = last != nullptr && last->node.kind == Kind::Scroll && last->node.key == key;
    at_end_ = !same || lv_obj_get_scroll_bottom(last->object) < scale_.length(kNearEnd);
    Node node;
    node.kind = Kind::Scroll;
    node.rect = scale_.pixels(area);
    node.key = key;
    new_area_ = false;
    scroll_key_ = key;
    scroll_area_ = node.rect;
    place(std::move(node));
    parent_ = slots_[next_ - 1]->object;
}

void Painter::box(const Rect& rect, const BoxStyle& style, std::optional<Command> command) {
    Node node;
    node.kind = Kind::Box;
    node.rect = scale_.pixels(rect);
    node.box = style;
    node.box.border_width = scale_.length(style.border_width);
    const bool round_ends = style.radius > 0 && 2 * style.radius >= std::min(rect.w, rect.h);
    node.box.radius = round_ends ? LV_RADIUS_CIRCLE : scale_.length(style.radius);
    node.box.fill_opacity = dim(style.fill_opacity);
    node.box.border_opacity = dim(style.border_opacity);
    if (!dimmed_) node.command = command;
    place(std::move(node));
}

int Painter::baseline(double middle, const Face& face) const {
    return static_cast<int>(std::lround(scale_.y(middle) + kBaselineBelowMiddle * face.px * scale_.factor()));
}

void Painter::place_text(std::vector<TextLine> lines, const Face& face, const TextStyle& style) {
    if (parent_ != nullptr) {
        for (TextLine& line : lines) {
            line.x -= scroll_area_.x;
            line.baseline -= scroll_area_.y;
        }
    }
    const lv_area_t area = text_area(lines, face, scale_.factor());
    Node node;
    node.kind = Kind::Label;
    node.rect = {area.x1, area.y1, area.x2 - area.x1 + 1, area.y2 - area.y1 + 1};
    if (parent_ != nullptr) {
        node.rect.x += scroll_area_.x;
        node.rect.y += scroll_area_.y;
    }
    node.opacity = dim(style.opacity);
    node.lines = std::move(lines);
    node.face = face;
    node.color = style.color;
    place(std::move(node));
}

int Painter::text(int x, int middle, const std::string& value, const Face& face, const TextStyle& style) {
    std::string shown = style.max_width > 0 ? face.shorten(value, style.max_width) : value;
    const int width = face.width(shown);
    int left = x;
    if (style.align == Align::Center) left = x - width / 2;
    if (style.align == Align::Right) left = x - width;
    place_text({{std::move(shown), scale_.x(left), baseline(middle, face)}}, face, style);
    return width;
}

int Painter::count_lines(const std::string& value, const Face& face, int width) {
    return static_cast<int>(face.wrap(value, width, 0).size());
}

void Painter::paragraph(int x, int middle, int width, int line_height, int max_lines, const std::string& value,
                        const Face& face, const TextStyle& style) {
    if (max_lines <= 0) return;
    std::vector<TextLine> lines;
    std::vector<std::string> wrapped = face.wrap(value, width, max_lines);
    // Lines that are read from the right start under each other there.
    const Align align = style.align == Align::Left && wrapped.size() > 1 && is_right_to_left(language_) ? Align::Right : style.align;
    for (std::string& line : wrapped) {
        const int free = width - face.width(line);
        const int left = x + (align == Align::Center ? free / 2 : align == Align::Right ? free : 0);
        lines.push_back({std::move(line), scale_.x(left), baseline(middle, face)});
        middle += line_height;
    }
    place_text(std::move(lines), face, style);
}

const lv_image_dsc_t& Painter::icon_image(const icon_t& icon, int size) {
    const auto [entry, added] = icons_.try_emplace({icon.mask, size});
    if (added) entry->second = draw_icon(icon, size);
    return entry->second.image;
}

void Painter::icon(int x, int y, const icon_t& icon, theme::Color color, std::uint8_t opacity) {
    Node node;
    node.kind = Kind::Image;
    node.rect = scale_.pixels({x, y, icon.size, icon.size});
    node.opacity = dim(opacity);
    node.image = &icon_image(icon, node.rect.w);
    node.color = color;
    node.tinted = true;
    place(std::move(node));
}

void Painter::picture(const Rect& area, const lv_image_dsc_t& image, std::uint8_t opacity, int from_row) {
    const int width = static_cast<int>(image.header.w), height = static_cast<int>(image.header.h);
    const int first = std::clamp(from_row, 0, height);
    if (first == height) return;
    const Rect room = scale_.pixels(area);
    Node node;
    node.kind = Kind::Image;
    node.rect = {room.x + (room.w - width) / 2, room.y + (room.h - height) / 2 + first, width, height - first};
    node.opacity = dim(opacity);
    node.image = &image;
    node.from_row = first;
    place(std::move(node));
}

void Painter::line(const std::vector<Point>& points, theme::Color color, int width) {
    if (points.size() < 2) return;
    Node node;
    node.kind = Kind::Line;
    for (const Point& point : points) {
        node.points.push_back({static_cast<lv_value_precise_t>(std::lround(scale_.x(point.x))),
                               static_cast<lv_value_precise_t>(std::lround(scale_.y(point.y)))});
    }
    node.color = color;
    node.line_width = scale_.length(width);
    place(std::move(node));
}

} // namespace alabaster_screen::ui
