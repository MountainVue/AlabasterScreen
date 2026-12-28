#pragma once

#include "touch/raster.hpp"
#include "touch/scale.hpp"
#include "touch/theme.hpp"

#include "alabaster_screen/ui/profile.hpp"

#include <lvgl.h>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace alabaster_screen::ui {

enum class Align { Left, Center, Right };

/** Of the display that `object` is on. */
Scale scale_of(lv_obj_t* object);

/**
 * Draws a screen top to bottom, like the mockup, onto widgets that stay alive
 * between frames. Each call claims the next widget and touches it only where
 * it differs from the last frame. Rebuilding instead would delete the button
 * under the user's finger whenever a temperature changed, and lose the tap.
 *
 * A tap counts only when the finger lifts from the element it first touched:
 * dragging off a button, or onto one, does nothing.
 *
 * Coordinates are absolute and in layout units, and this is the only place that
 * turns them into pixels. Text is placed by the vertical middle of its line,
 * as CSS centres it.
 */
class Painter {
public:
    explicit Painter(ActionHandler on_action) : on_action_(std::move(on_action)) {}

    ~Painter();
    Painter(const Painter&) = delete;
    Painter& operator=(const Painter&) = delete;

    void begin(lv_obj_t* screen, std::string_view language);
    /** Of the screen that `begin` was given. */
    const Scale& scale() const { return scale_; }
    void end();

    struct BoxStyle {
        std::optional<theme::Color> fill;
        std::uint8_t fill_opacity = LV_OPA_COVER;
        std::optional<theme::Color> border;
        std::uint8_t border_opacity = LV_OPA_COVER;
        int border_width = 1;
        int radius = 0;
        /** A box that swallows taps, to cover what is behind a dialog. */
        bool modal = false;
    };
    void box(const Rect& rect, const BoxStyle& style, std::optional<Command> command = std::nullopt);

    struct TextStyle {
        theme::Color color = theme::kWhite;
        std::uint8_t opacity = LV_OPA_COVER;
        Align align = Align::Left;
        /** Longer text ends in dots. 0 = no limit. */
        int max_width = 0;
    };
    /** Returns the width the text took. */
    int text(int x, int middle, const std::string& value, const Face& face, const TextStyle& style);
    int text(int x, int middle, const std::string& value, const Face& face) {
        return text(x, middle, value, face, TextStyle{});
    }

    /** Wrapped text whose first line's middle is at `middle`; ends in dots after `max_lines`. */
    void paragraph(int x, int middle, int width, int line_height, int max_lines, const std::string& value,
                   const Face& face, const TextStyle& style);
    static int count_lines(const std::string& value, const Face& face, int width);

    void icon(int x, int y, const icon_t& icon, theme::Color color, std::uint8_t opacity = LV_OPA_COVER);
    /**
     * A picture in its own colours in the middle of `area`, showing only the
     * rows from `from_row` down. It is drawn pixel for pixel, so it has to be
     * made for the scale.
     */
    void picture(const Rect& area, const lv_image_dsc_t& image, std::uint8_t opacity = LV_OPA_COVER, int from_row = 0);

    struct Point {
        double x;
        double y;
    };
    void line(const std::vector<Point>& points, theme::Color color, int width);

    /**
     * What is drawn until `end_scroll` scrolls inside `area`, by finger. It
     * starts from the top again when `key`, which names the content, changes.
     */
    void begin_scroll(const Rect& area, const std::string& key) { begin_scroll(area, key, false); }
    /** For content that grows at its end: starts there, and stays there until scrolled away. */
    void begin_log(const Rect& area, const std::string& key) { begin_scroll(area, key, true); }
    /** Areas that come back, after a dialog or a page below theirs, start from the top again. */
    void forget_scrolling() { scrolled_.clear(); }
    void end_scroll();
    /** The log that `end_scroll` closed is scrolled away from its end. */
    bool away_from_end() const { return away_from_end_; }

    /** Draws everything until the next call at half strength, the disabled look. */
    void set_dimmed(bool dimmed) { dimmed_ = dimmed; }

private:
    enum class Kind { Box, Label, Image, Line, Scroll };

    struct Node {
        Kind kind = Kind::Box;
        lv_obj_t* parent = nullptr; // null: the screen itself
        Rect rect; // this and all below are in pixels
        std::uint8_t opacity = LV_OPA_COVER;
        BoxStyle box;
        std::optional<Command> command;
        std::string key;
        std::vector<TextLine> lines;
        Face face{};
        theme::Color color = 0;
        const lv_image_dsc_t* image = nullptr;
        bool tinted = false;
        int from_row = 0;
        std::vector<lv_point_precise_t> points;
        int line_width = 0;

        bool operator==(const Node& other) const;
    };

    struct Slot {
        Node node;
        lv_obj_t* object = nullptr;
        Mask text;
    };

    void begin_scroll(const Rect& area, const std::string& key, bool log);
    void place(Node node);
    void place_text(std::vector<TextLine> lines, const Face& face, const TextStyle& style);
    int baseline(double middle, const Face& face) const;
    const lv_image_dsc_t& icon_image(const icon_t& icon, int size);
    void drop_from(std::size_t index);
    lv_obj_t* create(const Node& node);
    void apply(Slot& slot);
    std::uint8_t dim(std::uint8_t opacity) const { return dimmed_ ? opacity / 2 : opacity; }
    void listen(Slot& slot);
    static void on_touch(lv_event_t* event);

    ActionHandler on_action_;
    lv_obj_t* screen_ = nullptr;
    lv_obj_t* parent_ = nullptr;
    /** What the finger touched first, until it lifts. */
    const lv_obj_t* held_ = nullptr;
    Rect scroll_area_;
    std::string language_;
    Scale scale_;
    std::map<std::pair<const std::uint8_t*, int>, Mask> icons_;
    /** How far each area was scrolled when it was last taken down, by its key. */
    std::map<std::string, int> scrolled_;
    std::string scroll_key_;
    /** The current area was made this frame, not kept from the last one. */
    bool new_area_ = false;
    bool is_log_ = false;
    /** The current area is a log that shows its end. */
    bool at_end_ = false;
    bool away_from_end_ = false;
    std::vector<std::unique_ptr<Slot>> slots_;
    std::size_t next_ = 0;
    bool dimmed_ = false;
};

} // namespace alabaster_screen::ui
