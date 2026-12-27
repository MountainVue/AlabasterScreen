#include "epaper_strip.hpp"

#include "alabaster_screen/ui/icons.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>

extern "C" {
LV_FONT_DECLARE(scp_600_12)
LV_FONT_DECLARE(scp_700_12)
LV_FONT_DECLARE(scp_700_14)
LV_FONT_DECLARE(scp_700_18)
LV_FONT_DECLARE(scp_700_20)
LV_FONT_DECLARE(scp_700_30)
LV_FONT_DECLARE(scp_700_36)
}

namespace alabaster_screen::ui {

namespace {

enum class Align { Left, Right, Center };
enum class Variant { Outline, Solid, Pressed, Dashed };
enum class ChipStyle { Solid, Outline, Dashed, Plain };

lv_color_t ink(bool inverse) { return inverse ? lv_color_white() : lv_color_black(); }

int text_width(const char* text, const lv_font_t* font) {
    return lv_text_get_width(text, static_cast<uint32_t>(std::strlen(text)), font, 0);
}

lv_obj_t* plain_object(lv_obj_t* parent) {
    lv_obj_t* object = lv_obj_create(parent);
    lv_obj_remove_style_all(object);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_CLICKABLE);
    return object;
}

/**
 * A label placed by its baseline, as the mockup places text. `max` > 0
 * truncates with dots.
 */
lv_obj_t* text(lv_obj_t* parent, const std::string& value, const lv_font_t* font, int x, int baseline,
               Align align = Align::Left, bool inverse = false, int max = 0) {
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, ink(inverse), 0);
    lv_label_set_text(label, value.c_str());

    int width = text_width(value.c_str(), font);
    if (max > 0 && width > max) {
        width = max;
        lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    }
    lv_obj_set_width(label, width);
    lv_obj_set_height(label, font->line_height);

    const int top = baseline - (font->line_height - font->base_line);
    int left = x;
    if (align == Align::Right) left = x - width;
    if (align == Align::Center) left = x - width / 2;
    lv_obj_set_pos(label, left, top);
    return label;
}

lv_obj_t* fill(lv_obj_t* parent, int x, int y, int w, int h, bool inverse = false) {
    lv_obj_t* rect = plain_object(parent);
    lv_obj_set_pos(rect, x, y);
    lv_obj_set_size(rect, w, h);
    lv_obj_set_style_bg_color(rect, ink(inverse), 0);
    lv_obj_set_style_bg_opa(rect, LV_OPA_COVER, 0);
    return rect;
}

// LVGL borders cannot be dashed, so a dashed outline draws its own four sides.
// The corners stay open, which reads as rounded at this size.
void draw_dashed_outline(lv_event_t* event) {
    lv_obj_t* object = lv_event_get_target_obj(event);
    lv_area_t a;
    lv_obj_get_coords(object, &a);
    const int r = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(event)));

    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = lv_color_black();
    dsc.width = 1;
    dsc.dash_width = 3;
    dsc.dash_gap = 3;
    lv_layer_t* layer = lv_event_get_layer(event);

    auto line = [&](int x1, int y1, int x2, int y2) {
        dsc.p1.x = x1;
        dsc.p1.y = y1;
        dsc.p2.x = x2;
        dsc.p2.y = y2;
        lv_draw_line(layer, &dsc);
    };
    line(a.x1 + r, a.y1, a.x2 - r + 1, a.y1);
    line(a.x1 + r, a.y2, a.x2 - r + 1, a.y2);
    line(a.x1, a.y1 + r, a.x1, a.y2 - r + 1);
    line(a.x2, a.y1 + r, a.x2, a.y2 - r + 1);
}

lv_obj_t* frame(lv_obj_t* parent, int x, int y, int w, int h, int radius, Variant variant) {
    lv_obj_t* box = plain_object(parent);
    lv_obj_set_pos(box, x, y);
    lv_obj_set_size(box, w, h);
    lv_obj_set_style_radius(box, radius, 0);
    switch (variant) {
    case Variant::Solid:
    case Variant::Pressed:
        lv_obj_set_style_bg_color(box, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
        break;
    case Variant::Outline:
        lv_obj_set_style_border_color(box, lv_color_black(), 0);
        lv_obj_set_style_border_width(box, 2, 0);
        break;
    case Variant::Dashed:
        lv_obj_add_event_cb(box, draw_dashed_outline, LV_EVENT_DRAW_MAIN,
                            reinterpret_cast<void*>(static_cast<intptr_t>(radius / 2)));
        break;
    }
    return box;
}

struct ButtonSpec {
    std::string label;
    std::optional<Icon> icon;
    Variant variant = Variant::Outline;
    Action action = Action::Back;
    int argument = 0;
};

class Painter {
public:
    Painter(lv_obj_t* screen, const Strings& t, const ActionHandler& on_action)
        : screen_(screen), t_(t), on_action_(on_action) {}

    lv_obj_t* screen() const { return screen_; }
    const Strings& t() const { return t_; }

    void button(int x, int y, int w, int h, const ButtonSpec& spec) {
        // The outline is its own layer: LVGL lays children out inside a
        // border, which would shift every label by its width.
        lv_obj_t* box = plain_object(screen_);
        lv_obj_set_pos(box, x, y);
        lv_obj_set_size(box, w, h);
        frame(box, 0, 0, w, h, 6, spec.variant);
        const bool inverse = spec.variant == Variant::Solid || spec.variant == Variant::Pressed;

        const lv_font_t* font = &scp_700_12;
        lv_point_t size;
        lv_text_get_size(&size, spec.label.c_str(), font, 0, -1, w - 6, LV_TEXT_FLAG_NONE);
        // The mockup's metrics: 13 px between lines, and a block that ends at
        // the last baseline rather than below its descenders.
        const int lines = std::max(1, static_cast<int>((size.y - 1) / 13));
        // The icon is the first thing to go when the button is too short for
        // it and every line of its label.
        const int icon_size = spec.icon && 18 + 4 + lines * 13 - 3 + 4 <= h ? 18 : 0;
        const int gap = icon_size ? 4 : 0;
        const int block = icon_size + gap + lines * 13 - 3;
        int top = (h - block) / 2;

        if (icon_size && spec.variant == Variant::Pressed) {
            // Pending: three dots take the icon's place, the stand-in for a spinner.
            for (int dx : {-6, 0, 6}) fill(box, w / 2 + dx - 2, top + icon_size / 2 - 2, 4, 4, true);
        } else if (icon_size) {
            lv_obj_t* icon = create_icon(box, *spec.icon, icon_size);
            lv_obj_set_style_text_color(icon, ink(inverse), 0);
            lv_obj_set_pos(icon, (w - icon_size) / 2, top);
        }
        top += icon_size + gap;

        lv_obj_t* label = lv_label_create(box);
        lv_obj_set_style_text_font(label, font, 0);
        lv_obj_set_style_text_color(label, ink(inverse), 0);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(label, -1, 0);
        lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
        lv_label_set_text(label, spec.label.c_str());
        lv_obj_set_width(label, w - 6);
        lv_obj_set_pos(label, 3, top - 2);

        if (spec.variant != Variant::Dashed) {
            lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
            auto* binding = new Binding{on_action_, spec.action, spec.argument};
            lv_obj_add_event_cb(box, on_click, LV_EVENT_CLICKED, binding);
            lv_obj_add_event_cb(box, on_delete, LV_EVENT_DELETE, binding);
        }
    }

private:
    struct Binding {
        ActionHandler handler;
        Action action;
        int argument;
    };

    static void on_click(lv_event_t* event) {
        auto* binding = static_cast<Binding*>(lv_event_get_user_data(event));
        if (binding->handler) binding->handler(binding->action, binding->argument);
    }

    static void on_delete(lv_event_t* event) { delete static_cast<Binding*>(lv_event_get_user_data(event)); }

    lv_obj_t* screen_;
    const Strings& t_;
    const ActionHandler& on_action_;
};

/**
 * Where everything goes on a panel of a given size. The 296x128 mockup is the
 * reference: at that size every value below reproduces its coordinates
 * exactly, and other sizes are derived from it by these rules.
 *
 * - The header (21 px and a rule) and the 12 px text never scale: they are
 *   already the smallest that reads at arm's length.
 * - The action column takes about a quarter of the width, and never less
 *   than the longest word on its buttons in the current language needs, so a
 *   label wraps between words and never inside one.
 * - Rows keep their order and spread over the height that is left. The hero
 *   figures step down a font size when the panel is too short for them.
 * - What does not fit is dropped from the right of a row first: the finish
 *   clock before the layer, a target temperature at target before the reading.
 *   A figure is never truncated; it steps down a font size instead, and so
 *   does the progress figure when its neighbour's label would not fit.
 */
struct Layout {
    int width = 0;
    int height = 0;
    int column_x = 0;
    int column_width = 0;
    int data_right = 0;
    int data_width = 0;
    double sy = 1;
    const lv_font_t* hero = &scp_700_36;
    const lv_font_t* hero_suffix = &scp_700_18;
    const lv_font_t* value = &scp_700_20;
    const lv_font_t* value_small = &scp_700_18;
    const lv_font_t* reading = &scp_700_30;

    static constexpr int kReferenceContent = 128 - 22;

    /** A y coordinate from the reference layout, moved to this panel. */
    int y(int reference) const { return 22 + static_cast<int>(std::lround((reference - 22) * sy)); }
};

/** The width the action column needs so no label breaks inside a word. */
int column_minimum(const Strings& t) {
    int widest = 0;
    for (Text id : {Text::Pause, Text::Resume, Text::Cancel, Text::PrintAgain, Text::Clear, Text::Cooldown,
                    Text::FirmwareRestart}) {
        std::string label = t(id);
        std::size_t start = 0;
        while (start < label.size()) {
            std::size_t end = label.find_first_of(" -", start);
            if (end == std::string::npos) end = label.size() - 1;
            const std::string word = label.substr(start, end - start + 1);
            widest = std::max(widest, text_width(word.c_str(), &scp_700_12));
            start = end + 1;
        }
    }
    return widest + 6;
}

Layout make_layout(int width, int height, int column_minimum) {
    Layout l;
    l.width = width;
    l.height = height;
    l.column_width = std::clamp(static_cast<int>(std::lround(width * 0.243)), std::max(64, column_minimum), 96);
    l.column_x = width - 2 - l.column_width;
    l.data_right = l.column_x - 6;
    l.data_width = l.data_right - 5;
    l.sy = static_cast<double>(height - 22) / Layout::kReferenceContent;
    if (height < 120) {
        l.hero = &scp_700_30;
        l.hero_suffix = &scp_700_14;
        l.value = &scp_700_18;
        l.value_small = &scp_700_14;
    }
    if (height < 100) l.reading = &scp_700_20;
    return l;
}

struct Chip {
    Text label;
    Icon icon;
    ChipStyle style;
};

void header(Painter& p, const Layout& l, const Chip& chip, const std::string& right) {
    const lv_font_t* font = &scp_700_12;
    const char* label = p.t()(chip.label);
    const int x = 2, y = 2, h = 17;
    const int w = 4 + 13 + 4 + text_width(label, font) + 6;
    const bool inverse = chip.style == ChipStyle::Solid;

    switch (chip.style) {
    case ChipStyle::Solid: frame(p.screen(), x, y, w, h, 4, Variant::Solid); break;
    case ChipStyle::Outline: frame(p.screen(), x, y, w, h, 4, Variant::Outline); break;
    case ChipStyle::Dashed: frame(p.screen(), x, y, w, h, 4, Variant::Dashed); break;
    case ChipStyle::Plain: break;
    }
    lv_obj_t* icon = create_icon(p.screen(), chip.icon, 13);
    lv_obj_set_style_text_color(icon, ink(inverse), 0);
    lv_obj_set_pos(icon, x + 4, y + 2);
    text(p.screen(), label, font, x + 4 + 13 + 4, y + 13, Align::Left, inverse, l.width - 4 - (x + 4 + 13 + 4));

    // A cut-off name identifies nothing, so it is shown whole or not at all.
    if (!right.empty() && text_width(right.c_str(), &scp_600_12) <= l.width - w - 14) {
        text(p.screen(), right, &scp_600_12, l.width - 3, 15, Align::Right);
    }
    fill(p.screen(), 0, 21, l.width, 1);
}

std::string temperature(const Heater& heater, bool show_target = true) {
    const long actual = std::lround(heater.temperature);
    const long target = std::lround(heater.target);
    if (target > 0 && show_target) return std::to_string(actual) + "/" + std::to_string(target) + "°";
    return std::to_string(actual) + "°";
}

bool at_target(const Heater& heater) {
    return heater.target > 0 && std::abs(heater.temperature - heater.target) < 2;
}

/** A left and a right text on one row; the right one gives way first. */
void row(lv_obj_t* scr, const Layout& l, int baseline, const std::string& left, std::string right) {
    const lv_font_t* font = &scp_600_12;
    const int gap = 8;
    if (!right.empty() && text_width(left.c_str(), font) + gap + text_width(right.c_str(), font) > l.data_width) {
        right.clear();
    }
    if (!left.empty()) {
        const int max = right.empty() ? l.data_width : l.data_width - gap - text_width(right.c_str(), font);
        text(scr, left, font, 5, baseline, Align::Left, false, max);
    }
    if (!right.empty()) text(scr, right, font, l.data_right, baseline, Align::Right);
}

bool is_stale(Availability availability) {
    return availability == Availability::MoonrakerReconnecting || availability == Availability::KlipperStarting;
}

Chip stale_chip(Availability availability) {
    return {availability == Availability::KlipperStarting ? Text::KlipperStarting : Text::MoonrakerReconnecting,
            Icon::Refresh, ChipStyle::Dashed};
}

std::string layer_text(const Strings& t, const PrinterState& state) {
    const Layer layer_info = layer(state);
    if (!layer_info.current || !layer_info.total) return {};
    return std::string(t(Text::Layer)) + " " +
           format(t(Text::LayerOf),
                  {{"current", std::to_string(*layer_info.current)}, {"total", std::to_string(*layer_info.total)}});
}

void temperatures_row(Painter& p, const Layout& l, const PrinterState& s) {
    const Strings& t = p.t();
    const lv_font_t* font = &scp_600_12;
    // A reading is never truncated. Reached targets go first, then the gap
    // narrows, and only then do the labels.
    struct Attempt {
        bool targets;
        int gap;
        bool labels;
    };
    for (const Attempt a : {Attempt{true, 8, true}, Attempt{false, 8, true}, Attempt{false, 6, true},
                            Attempt{false, 4, true}, Attempt{false, 8, false}}) {
        auto build = [&](Text label, const Heater& heater) {
            const std::string value = temperature(heater, a.targets || !at_target(heater));
            return a.labels ? std::string(t(label)) + " " + value : value;
        };
        const std::string hotend = build(Text::Hotend, s.extruder);
        const std::string bed = build(Text::Bed, s.bed);
        if (text_width(hotend.c_str(), font) + a.gap + text_width(bed.c_str(), font) > l.data_width && a.labels) {
            continue;
        }
        text(p.screen(), hotend, font, 5, l.y(120));
        text(p.screen(), bed, font, l.data_right, l.y(120), Align::Right);
        return;
    }
}

void job_data(Painter& p, const Layout& l, const ScreenView& view, const std::string& value_label,
              const std::string& value, const std::string& row_left, const std::string& row_right) {
    const PrinterState& s = *view.state;
    lv_obj_t* scr = p.screen();
    text(scr, s.filename, &scp_600_12, 5, l.y(36), Align::Left, false, l.data_width);

    const double fraction = progress(s);
    const std::string pct = std::to_string(static_cast<int>(std::floor(fraction * 100)));
    const lv_font_t* hero_font = l.hero;
    const lv_font_t* suffix_font = l.hero_suffix;
    int pw = 0;
    int hero = 0;
    for (auto [figure, suffix] : {std::pair{l.hero, l.hero_suffix}, std::pair{&scp_700_30, &scp_700_14},
                                  std::pair{&scp_700_20, &scp_700_12}}) {
        hero_font = figure;
        suffix_font = suffix;
        pw = text_width(pct.c_str(), figure);
        hero = pw + 1 + text_width("%", suffix);
        if (text_width(value_label.c_str(), &scp_600_12) <= l.data_width - hero - 12) break;
    }
    text(scr, pct, hero_font, 4, l.y(72));
    text(scr, "%", suffix_font, 4 + pw + 1, l.y(72));

    // A figure is never truncated: it steps down a size until it fits.
    const int room = l.data_width - hero - 12;
    text(scr, value_label, &scp_600_12, l.data_right, l.y(50), Align::Right, false, room);
    const lv_font_t* value_font = &scp_600_12;
    for (const lv_font_t* candidate : {l.value, l.value_small, &scp_700_14, &scp_700_12}) {
        if (text_width(value.c_str(), candidate) <= room) {
            value_font = candidate;
            break;
        }
    }
    text(scr, value, value_font, l.data_right, l.y(72), Align::Right);

    const int bar_height = std::max(6, static_cast<int>(std::lround(9 * l.sy)));
    lv_obj_t* outline = frame(scr, 5, l.y(78), l.data_width, bar_height, 0, Variant::Outline);
    lv_obj_set_style_border_width(outline, 1, 0);
    fill(scr, 5, l.y(78), static_cast<int>(std::lround(l.data_width * fraction)), bar_height);

    row(scr, l, l.y(101), row_left, row_right);
    temperatures_row(p, l, s);
}

/** Two full-height actions in the right-hand column. */
void two_actions(Painter& p, const Layout& l, const ButtonSpec* first, const ButtonSpec* second) {
    const int h = (l.height - 24 - 2 - 4) / 2;
    if (first) p.button(l.column_x, 24, l.column_width, h, *first);
    if (second) p.button(l.column_x, 24 + h + 4, l.column_width, h, *second);
}

Variant pending_or(const ScreenView& view, Action action, Variant otherwise) {
    return view.pending == action ? Variant::Pressed : otherwise;
}

void draw_job(Painter& p, const Layout& l, const ScreenView& view) {
    const PrinterState& s = *view.state;
    const Strings& t = p.t();
    const bool stale = is_stale(view.availability);

    Chip chip{Text::Printing, Icon::Play, ChipStyle::Solid};
    switch (s.job) {
    case JobState::Paused: chip = {Text::Paused, Icon::Pause, ChipStyle::Outline}; break;
    case JobState::Complete: chip = {Text::Complete, Icon::Check, ChipStyle::Outline}; break;
    case JobState::Cancelled: chip = {Text::Cancelled, Icon::Stop, ChipStyle::Outline}; break;
    case JobState::Error: chip = {Text::JobError, Icon::Warning, ChipStyle::Solid}; break;
    default: break;
    }
    header(p, l, stale ? stale_chip(view.availability) : chip, stale ? std::string() : view.printer_name);

    const std::string layer_row = stale ? std::string(t(Text::LastKnownData)) : layer_text(t, s);

    if (!has_active_job(s)) {
        job_data(p, l, view, t(Text::PrintTime), format_duration(t, s.print_duration), layer_row, {});
        const Variant base = stale ? Variant::Dashed : Variant::Outline;
        const ButtonSpec again{t(Text::PrintAgain), Icon::Play, pending_or(view, Action::PrintAgain, base),
                               Action::PrintAgain};
        const ButtonSpec clear{t(Text::Clear), Icon::Close, pending_or(view, Action::Clear, base), Action::Clear};
        two_actions(p, l, &again, &clear);
        return;
    }

    const auto remaining = remaining_seconds(s);
    const std::string finish = !stale && s.job == JobState::Printing && !view.finish_clock.empty()
                                   ? format(t(Text::FinishesAt), {{"time", view.finish_clock}})
                                   : std::string();
    job_data(p, l, view, t(Text::Remaining), remaining ? format_duration(t, *remaining) : std::string("-"),
             layer_row, finish);

    ButtonSpec first;
    if (s.job == JobState::Paused) {
        first = {t(Text::Resume), Icon::Play, pending_or(view, Action::Resume, Variant::Solid), Action::Resume};
    } else {
        first = {t(Text::Pause), Icon::Pause, pending_or(view, Action::Pause, Variant::Outline), Action::Pause};
    }
    ButtonSpec cancel{t(Text::Cancel), Icon::Stop, Variant::Outline, Action::Cancel};
    if (stale) {
        first.variant = Variant::Dashed;
        cancel.variant = Variant::Dashed;
    }
    two_actions(p, l, &first, &cancel);
}

void draw_ready(Painter& p, const Layout& l, const ScreenView& view) {
    const PrinterState& s = *view.state;
    const Strings& t = p.t();
    const bool stale = is_stale(view.availability);
    header(p, l, stale ? stale_chip(view.availability) : Chip{Text::Ready, Icon::Check, ChipStyle::Plain},
           stale ? std::string() : view.printer_name);

    struct Column {
        Text label;
        const Heater& heater;
        int x;
    };
    const int second = 5 + static_cast<int>(std::lround(l.data_width * 0.536));
    auto suffix = [](const Heater& heater, bool target) {
        const long value = std::lround(heater.target);
        return target && value > 0 ? "/" + std::to_string(value) + "°" : std::string("°");
    };
    // The hotend reading has to end before the bed column starts: first the
    // reading steps down, then a reached target is dropped.
    const lv_font_t* reading = l.reading;
    bool targets = true;
    auto hotend_width = [&] {
        const std::string actual = std::to_string(std::lround(s.extruder.temperature));
        return text_width(actual.c_str(), reading) + 1 + text_width(suffix(s.extruder, targets).c_str(), &scp_700_14);
    };
    if (hotend_width() > second - 5 - 8) reading = &scp_700_20;
    if (hotend_width() > second - 5 - 8) targets = false;
    for (const Column& c : {Column{Text::Hotend, s.extruder, 5}, Column{Text::Bed, s.bed, second}}) {
        text(p.screen(), t(c.label), &scp_600_12, c.x, l.y(38));
        const std::string actual = std::to_string(std::lround(c.heater.temperature));
        const int w = text_width(actual.c_str(), reading);
        text(p.screen(), actual, reading, c.x - 1, l.y(72));
        text(p.screen(), suffix(c.heater, targets), &scp_700_14, c.x - 1 + w + 1, l.y(72));
    }
    if (stale) text(p.screen(), t(Text::LastKnownData), &scp_600_12, 5, l.y(101), Align::Left, false, l.data_width);

    // Three rows of buttons while each stays at least 28 px tall; otherwise one
    // preset and Cooldown, so no target gets too small for a finger.
    const int content = l.height - 24 - 2;
    const int rows = (content - 6) / 3 >= 28 ? 3 : 2;
    const int h = (content - (rows - 1) * 3) / rows;
    const auto& presets = *view.presets;
    const std::size_t shown = std::min<std::size_t>(presets.size(), static_cast<std::size_t>(rows - 1));
    for (std::size_t i = 0; i < shown; ++i) {
        const bool active = view.active_preset == static_cast<int>(i);
        Variant variant = active ? Variant::Solid : Variant::Outline;
        if (stale) variant = Variant::Dashed;
        p.button(l.column_x, 24 + static_cast<int>(i) * (h + 3), l.column_width, h,
                 {presets[i].name, std::nullopt, variant, Action::Preset, static_cast<int>(i)});
    }
    const bool heating = s.extruder.target > 0 || s.bed.target > 0;
    const Variant cool = stale || !heating ? Variant::Dashed : pending_or(view, Action::Cooldown, Variant::Outline);
    p.button(l.column_x, 24 + (rows - 1) * (h + 3), l.column_width, h,
             {t(Text::Cooldown), std::nullopt, cool, Action::Cooldown});
}

void draw_shutdown(Painter& p, const Layout& l, const ScreenView& view) {
    const PrinterState& s = *view.state;
    const Strings& t = p.t();
    const bool error = view.availability == Availability::KlipperError;
    header(p, l, {error ? Text::KlipperError : Text::KlipperShutdown, Icon::Warning, ChipStyle::Solid},
           view.printer_name);

    // Klipper's message: its first line is the cause, the rest is boilerplate.
    const std::string& message = s.klippy_message;
    const auto split = message.find('\n');
    const std::string cause = message.substr(0, split);
    const std::string detail = split == std::string::npos ? std::string() : message.substr(split + 1);

    const int available = 1 + std::max(0, (l.height - 16 - 37) / 15);
    lv_point_t size;
    lv_text_get_size(&size, cause.c_str(), &scp_700_12, 0, 1, l.data_width, LV_TEXT_FLAG_NONE);
    const int cause_lines = std::min({std::max(1, static_cast<int>((size.y + 1) / 15)), 3, available});

    auto block = [&](const std::string& value, const lv_font_t* font, int top, int lines) {
        lv_obj_t* label = lv_label_create(p.screen());
        lv_obj_set_style_text_font(label, font, 0);
        lv_obj_set_style_text_color(label, lv_color_black(), 0);
        lv_obj_set_style_text_line_space(label, 1, 0);
        lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
        lv_label_set_text(label, value.c_str());
        lv_obj_set_size(label, l.data_width, lines * 15 - 1);
        lv_obj_set_pos(label, 5, top);
    };
    const int top = 37 - (scp_700_12.line_height - scp_700_12.base_line);
    block(cause, &scp_700_12, top, cause_lines);
    const int rest = available - cause_lines;
    if (!detail.empty() && rest > 0) block(detail, &scp_600_12, top + cause_lines * 15 + 3, rest);

    const ButtonSpec restart{t(Text::FirmwareRestart), Icon::Refresh,
                             pending_or(view, Action::FirmwareRestart, Variant::Solid), Action::FirmwareRestart};
    two_actions(p, l, &restart, nullptr);
}

void draw_connecting(Painter& p, const Layout& l, const ScreenView& view) {
    const Strings& t = p.t();
    Text chip = Text::MoonrakerConnecting;
    if (view.availability == Availability::KlipperStarting) chip = Text::KlipperStarting;
    if (view.availability == Availability::MoonrakerReconnecting) chip = Text::MoonrakerReconnecting;
    header(p, l, {chip, Icon::Refresh, ChipStyle::Dashed}, {});
    text(p.screen(), view.moonraker_address, &scp_700_14, 5, l.y(44), Align::Left, false, l.width - 8);
    if (!view.device_address.empty()) {
        text(p.screen(), format(t(Text::DeviceAddress), {{"address", view.device_address}}), &scp_600_12, 5,
             l.y(101), Align::Left, false, l.width - 8);
    }
}

void draw_confirm(Painter& p, const Layout& l, const ScreenView& view) {
    const PrinterState& s = *view.state;
    const Strings& t = p.t();
    const bool cancel = view.overlay == Overlay::ConfirmCancel;

    text(p.screen(), t(cancel ? Text::ConfirmCancelTitle : Text::ConfirmStartTitle), &scp_700_14, 4, 15,
         Align::Left, false, l.width - 8);
    fill(p.screen(), 0, 21, l.width, 1);
    text(p.screen(), s.filename, &scp_600_12, 5, l.y(41), Align::Left, false, l.width - 8);

    std::string detail;
    if (cancel) {
        detail = std::to_string(static_cast<int>(std::floor(progress(s) * 100))) + "%";
        const std::string layer_row = layer_text(t, s);
        if (!layer_row.empty()) detail += " · " + layer_row;
    } else {
        detail = std::string(t(Text::PrintTime)) + " " + format_duration(t, s.print_duration);
    }
    text(p.screen(), detail, &scp_600_12, 5, l.y(58), Align::Left, false, l.width - 8);

    // Dialog-system order: the affirmative action first, both on one equal track.
    const int top = l.y(70);
    const int h = l.height - 2 - top;
    const int w = (l.width - 2 - 2 - 4) / 2;
    const Action yes = cancel ? Action::ConfirmCancel : Action::ConfirmStart;
    p.button(2, top, w, h,
             {t(cancel ? Text::CancelPrint : Text::PrintAgain), cancel ? Icon::Stop : Icon::Play,
              pending_or(view, yes, Variant::Solid), yes});
    p.button(2 + w + 4, top, w, h,
             {t(cancel ? Text::KeepPrinting : Text::Dismiss), cancel ? Icon::Play : Icon::Close, Variant::Outline,
              Action::Back});
}

} // namespace

int EpaperStripProfile::fit(const DisplayInfo& display) {
    if (display.depth == ColorDepth::Color) return 0;
    const int w = std::max(display.width, display.height);
    const int h = std::min(display.width, display.height);
    if (w < kMinWidth || w > kMaxWidth || h < kMinHeight || h > kMaxHeight) return 0;
    if (w < h * 16 / 10) return 0;
    // Closer to the reference panel fits better.
    return 100 - std::min(50, (std::abs(w - 296) + std::abs(h - 128)) / 4);
}

std::unique_ptr<Profile> EpaperStripProfile::create() { return std::make_unique<EpaperStripProfile>(); }

void EpaperStripProfile::attach(lv_obj_t* screen, const Strings& strings, ActionHandler on_action) {
    screen_ = screen;
    strings_ = &strings;
    on_action_ = std::move(on_action);
    lv_obj_set_style_bg_color(screen_, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(screen_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen_, LV_OBJ_FLAG_SCROLLABLE);
}

void EpaperStripProfile::show(const ScreenView& view) {
    lv_obj_clean(screen_);
    lv_display_t* display = lv_obj_get_display(screen_);
    const Layout l = make_layout(lv_display_get_horizontal_resolution(display),
                                 lv_display_get_vertical_resolution(display), column_minimum(*strings_));
    Painter p(screen_, *strings_, on_action_);

    const PrinterState& s = *view.state;
    const bool has_data = s.job != JobState::Unknown;

    if (view.overlay != Overlay::None && has_data) {
        draw_confirm(p, l, view);
    } else if (view.availability == Availability::KlipperShutdown ||
               view.availability == Availability::KlipperError) {
        draw_shutdown(p, l, view);
    } else if (!has_data) {
        draw_connecting(p, l, view);
    } else if (s.job == JobState::Standby) {
        draw_ready(p, l, view);
    } else {
        draw_job(p, l, view);
    }
}

} // namespace alabaster_screen::ui
