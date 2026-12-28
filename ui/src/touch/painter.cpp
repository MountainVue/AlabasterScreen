#include "touch/painter.hpp"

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

int label_top(int middle, const Face& face) {
    const int baseline = static_cast<int>(std::lround(middle + kBaselineBelowMiddle * face.px));
    return baseline - (face.font->line_height - face.font->base_line);
}

bool is_at_end(lv_obj_t* area) {
    constexpr int kNear = 30;
    return lv_obj_get_scroll_bottom(area) < kNear;
}

auto tie_style(const Painter::BoxStyle& s) {
    return std::tie(s.fill, s.fill_opacity, s.border, s.border_opacity, s.border_width, s.radius, s.modal);
}

} // namespace

int Face::width(const std::string& text) const {
    return lv_text_get_width(text.c_str(), static_cast<std::uint32_t>(text.size()), font, 0);
}

bool Painter::Node::operator==(const Node& o) const {
    const auto same_point = [](const lv_point_precise_t& a, const lv_point_precise_t& b) {
        return a.x == b.x && a.y == b.y;
    };
    return kind == o.kind && parent == o.parent && rect == o.rect && opacity == o.opacity && tie_style(box) == tie_style(o.box) &&
           command == o.command && text == o.text && font == o.font && color == o.color && align == o.align &&
           wrap == o.wrap && line_space == o.line_space && image == o.image && tinted == o.tinted &&
           from_row == o.from_row && line_width == o.line_width &&
           std::equal(points.begin(), points.end(), o.points.begin(), o.points.end(), same_point);
}

Painter::~Painter() {
    if (screen_ != nullptr && lv_is_initialized() && lv_obj_is_valid(screen_)) drop_from(0);
}

void Painter::begin(lv_obj_t* screen) {
    screen_ = screen;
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
        away_from_end_ = !is_at_end(parent_);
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
            scrolled_[slots_[i]->node.text] = lv_obj_get_scroll_y(slots_[i]->object);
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
        apply(slot->object, slot->node);
        slots_.push_back(std::move(slot));
    } else if (!(slots_[next_]->node == node)) {
        Slot& slot = *slots_[next_];
        slot.node = std::move(node);
        apply(slot.object, slot.node);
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
    case Kind::Label: object = lv_label_create(parent); break;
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
        lv_obj_set_style_width(object, 4, LV_PART_SCROLLBAR);
        lv_obj_set_style_pad_right(object, 3, LV_PART_SCROLLBAR);
        lv_obj_set_style_radius(object, 2, LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_color(object, lv_color_hex(theme::kWhite), LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_opa(object, theme::opacity(33), LV_PART_SCROLLBAR);
        return object;
    }
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    if (!node.command && !node.box.modal) lv_obj_remove_flag(object, LV_OBJ_FLAG_CLICKABLE);
    return object;
}

void Painter::apply(lv_obj_t* object, const Node& node) {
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
        const lv_text_align_t align = node.align == Align::Center  ? LV_TEXT_ALIGN_CENTER
                                      : node.align == Align::Right ? LV_TEXT_ALIGN_RIGHT
                                                                   : LV_TEXT_ALIGN_LEFT;
        lv_obj_set_style_text_font(object, node.font, 0);
        lv_obj_set_style_text_color(object, lv_color_hex(node.color), 0);
        lv_obj_set_style_text_opa(object, node.opacity, 0);
        lv_obj_set_style_text_align(object, align, 0);
        lv_obj_set_style_text_line_space(object, node.line_space, 0);
        lv_label_set_long_mode(object, node.wrap ? LV_LABEL_LONG_DOT : LV_LABEL_LONG_CLIP);
        lv_label_set_text(object, node.text.c_str());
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
    const bool same = last != nullptr && last->node.kind == Kind::Scroll && last->node.text == key;
    at_end_ = !same || is_at_end(last->object);
    Node node;
    node.kind = Kind::Scroll;
    node.rect = area;
    node.text = key;
    new_area_ = false;
    scroll_key_ = key;
    place(std::move(node));
    parent_ = slots_[next_ - 1]->object;
    scroll_area_ = area;
}

void Painter::box(const Rect& rect, const BoxStyle& style, std::optional<Command> command) {
    Node node;
    node.kind = Kind::Box;
    node.rect = rect;
    node.box = style;
    node.box.fill_opacity = dim(style.fill_opacity);
    node.box.border_opacity = dim(style.border_opacity);
    if (!dimmed_) node.command = command;
    place(std::move(node));
}

int Painter::text(int x, int middle, const std::string& value, const Face& face, const TextStyle& style) {
    std::string shown = value;
    int width = face.width(shown);
    if (style.max_width > 0 && width > style.max_width) {
        const std::string dots = "\xE2\x80\xA6";
        while (!shown.empty() && face.width(shown + dots) > style.max_width) {
            while (!shown.empty() && (static_cast<unsigned char>(shown.back()) & 0xC0) == 0x80) shown.pop_back();
            if (!shown.empty()) shown.pop_back();
        }
        shown += dots;
        width = face.width(shown);
    }
    int left = x;
    if (style.align == Align::Center) left = x - width / 2;
    if (style.align == Align::Right) left = x - width;

    Node node;
    node.kind = Kind::Label;
    node.rect = {left, label_top(middle, face), width, face.font->line_height};
    node.opacity = dim(style.opacity);
    node.text = std::move(shown);
    node.font = face.font;
    node.color = style.color;
    place(std::move(node));
    return width;
}

int Painter::count_lines(const std::string& value, const Face& face, int width) {
    lv_point_t size;
    lv_text_get_size(&size, value.c_str(), face.font, 0, 0, width, LV_TEXT_FLAG_NONE);
    return std::max(1, static_cast<int>(size.y / face.font->line_height));
}

void Painter::paragraph(int x, int middle, int width, int line_height, int max_lines, const std::string& value,
                        const Face& face, const TextStyle& style) {
    const int lines = std::min(max_lines, count_lines(value, face, width));
    if (lines <= 0) return;
    Node node;
    node.kind = Kind::Label;
    node.wrap = true;
    node.line_space = line_height - face.font->line_height;
    node.align = style.align;
    node.rect = {x, label_top(middle, face), width, (lines - 1) * line_height + face.font->line_height};
    node.opacity = dim(style.opacity);
    node.text = value;
    node.font = face.font;
    node.color = style.color;
    place(std::move(node));
}

void Painter::icon(int x, int y, const lv_image_dsc_t& image, theme::Color color, std::uint8_t opacity) {
    Node node;
    node.kind = Kind::Image;
    node.rect = {x, y, static_cast<int>(image.header.w), static_cast<int>(image.header.h)};
    node.opacity = dim(opacity);
    node.image = &image;
    node.color = color;
    node.tinted = true;
    place(std::move(node));
}

void Painter::picture(int x, int y, const lv_image_dsc_t& image, std::uint8_t opacity, int from_row) {
    const int height = static_cast<int>(image.header.h);
    const int first = std::clamp(from_row, 0, height);
    if (first == height) return;
    Node node;
    node.kind = Kind::Image;
    node.rect = {x, y + first, static_cast<int>(image.header.w), height - first};
    node.opacity = dim(opacity);
    node.image = &image;
    node.from_row = first;
    place(std::move(node));
}

void Painter::line(std::vector<lv_point_precise_t> points, theme::Color color, int width) {
    if (points.size() < 2) return;
    Node node;
    node.kind = Kind::Line;
    node.points = std::move(points);
    node.color = color;
    node.line_width = width;
    place(std::move(node));
}

} // namespace alabaster_screen::ui
