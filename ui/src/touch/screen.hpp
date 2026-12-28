#pragma once

#include "touch/icons.h"
#include "touch/mesh.hpp"
#include "touch/painter.hpp"

#include "alabaster_screen/quick_controls.hpp"
#include "alabaster_screen/ui/profile.hpp"

#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

extern "C" {
LV_FONT_DECLARE(scp_500_14)
LV_FONT_DECLARE(scp_500_15)
LV_FONT_DECLARE(scp_500_32)
LV_FONT_DECLARE(scp_600_13)
LV_FONT_DECLARE(scp_600_14)
LV_FONT_DECLARE(scp_600_16)
LV_FONT_DECLARE(scp_600_17)
LV_FONT_DECLARE(scp_600_18)
LV_FONT_DECLARE(scp_600_20)
LV_FONT_DECLARE(scp_600_22)
LV_FONT_DECLARE(scp_600_26)
LV_FONT_DECLARE(scp_600_32)
LV_FONT_DECLARE(scp_600_46)
LV_FONT_DECLARE(scp_600_64)
LV_FONT_DECLARE(scp_600_168)
LV_FONT_DECLARE(scp_700_15)
}

namespace alabaster_screen::ui {

/** A picture at the size a card shows it. */
struct Picture {
    Thumbnail color;
    Thumbnail grey;
    lv_image_dsc_t color_image{};
    lv_image_dsc_t grey_image{};
};

/** Pictures prepared for drawing, which the profile keeps between frames. */
struct PictureSources {
    /** The view's thumbnail at this size, or null. */
    std::function<const Picture*(int width, int height)> card;
    /** The picture of a row in the file list, or null. */
    std::function<const lv_image_dsc_t*(const GcodeFile& file)> row;
    /** The picture of a file on Home at this size, or null. */
    std::function<const lv_image_dsc_t*(const GcodeFile& file, int width, int height)> file;
    /** The mesh in 3D at this size, or null. */
    std::function<const MeshPicture*(int width, int height)> mesh;
    /** The camera's latest picture, or null. */
    std::function<const lv_image_dsc_t*()> camera;
};

using namespace theme;

inline constexpr Face kSmall{&scp_500_14, 14};
inline constexpr Face kBody{&scp_500_15, 15};
inline constexpr Face kUnit{&scp_500_32, 32};
inline constexpr Face kRailLabel{&scp_600_13, 13};
inline constexpr Face kChip{&scp_600_14, 14};
inline constexpr Face kControl{&scp_600_16, 16};
inline constexpr Face kTitle{&scp_600_17, 17};
inline constexpr Face kName{&scp_600_18, 18};
inline constexpr Face kHeading{&scp_600_20, 20};
inline constexpr Face kValue{&scp_600_22, 22};
inline constexpr Face kDigitKey{&scp_600_26, 26};
inline constexpr Face kBig{&scp_600_32, 32};
inline constexpr Face kHero{&scp_600_46, 46};
inline constexpr Face kEntry{&scp_600_64, 64};
inline constexpr Face kClock{&scp_600_168, 168};
inline constexpr Face kStop{&scp_700_15, 15};

inline constexpr int kRail = 84;
inline constexpr int kHead = 52;
inline constexpr int kPad = 12;
inline constexpr int kGap = 10;
inline constexpr int kInset = 15; // a card's border and padding
inline constexpr int kIcon = 24;
inline constexpr int kBodyLine = 23;

inline Painter::TextStyle muted(int max_width = 0) { return {kWhite, kMutedText, Align::Left, max_width}; }
inline Painter::TextStyle colored(Color color, int max_width = 0) { return {color, LV_OPA_COVER, Align::Left, max_width}; }
inline Painter::TextStyle at_most(int max_width) { return colored(kWhite, max_width); }

inline int round(double value) { return static_cast<int>(std::lround(value)); }

/** A row of cells from `x`, `width` wide. Cells share what is left after `fixed` each in proportion to `shares`. */
inline std::vector<Rect> cells(int x, int y, int width, int height, const std::vector<double>& shares, int fixed = 0) {
    double total = 0;
    for (double share : shares) total += share;
    const double free = width - kGap * (static_cast<double>(shares.size()) - 1) - fixed * static_cast<double>(shares.size());
    std::vector<Rect> result;
    double left = x;
    for (double share : shares) {
        const double w = free * share / total + fixed;
        result.push_back({round(left), y, round(left + w) - round(left), height});
        left += w + kGap;
    }
    return result;
}

/** Buttons keep their own padding and border and share the rest, as CSS `flex` does. */
inline std::vector<Rect> buttons(int x, int y, int width, int height, const std::vector<double>& shares) {
    return cells(x, y, width, height, shares, 30);
}

inline std::string degrees(double value) { return std::to_string(std::lround(value)) + "°"; }

/** The whole degrees the hotend has reached. Rounded up, it would seem to be at its target while still heating. */
inline int reached_degrees(const Heater& extruder) { return static_cast<int>(std::floor(extruder.temperature)); }

inline std::string display_name(const std::string& filename) {
    const auto slash = filename.find_last_of('/');
    std::string name = slash == std::string::npos ? filename : filename.substr(slash + 1);
    const auto dot = name.rfind(".gcode");
    if (dot != std::string::npos && dot + 6 == name.size()) name.erase(dot);
    return name;
}

struct Reading {
    std::string object;
    std::string name;
    const lv_image_dsc_t* small_icon;
    const lv_image_dsc_t* icon;
    Color color;
    double temperature;
    std::optional<double> target;
    std::optional<HeaterId> heater;
    bool drawn = false; // in the graph
};

enum class ButtonKind { Neutral, Primary, Danger, Critical };

struct ButtonSpec {
    std::string label;
    Command command{Action::Back};
    const lv_image_dsc_t* icon = nullptr;
    ButtonKind kind = ButtonKind::Neutral;
    bool enabled = true;
    const Face* face = &kControl;
};

/** One frame of the touch layout: draws a ScreenView with a Painter. */
class Screen {
public:
    Screen(Painter& painter, const Strings& strings, const ScreenView& view, PictureSources pictures, int width, int height)
        : p_(painter), t_(strings), view_(view), s_(*view.state), pictures_(std::move(pictures)), width_(width),
          height_(height), body_(body(width, height)),
          live_(view.availability == Availability::Ready) {}

    void draw();

    /** The room for the picture on Camera. */
    static DisplayInfo camera_size(int width, int height);

private:
    static Rect body(int width, int height) {
        return {kRail + kPad, kHead + kPad, width - kRail - 2 * kPad, height - kHead - 2 * kPad};
    }

    void page();
    /** Moonraker answers, with or without Klipper. */
    bool reached() const;

    // ---- shared parts: screen.cpp ----
    void card(const Rect& r, std::optional<Command> command = std::nullopt);
    void button(const Rect& r, const ButtonSpec& spec);
    /** The icon above the label. */
    void stacked_button(const Rect& r, const ButtonSpec& spec, bool tile = false);
    /** An on/off switch, 56 x 32. Whatever it sits on takes the tap. */
    void toggle(int x, int middle, bool on);
    static int natural_width(const ButtonSpec& spec);
    /** A Back button and a title. Returns the room below them. */
    Rect subpage(const std::string& title);
    /** What is left of the body under its row for a title. */
    Rect below_title() const { return below_title(body_); }
    static Rect below_title(const Rect& body) { return {body.x, body.y + 54, body.w, body.h - 54}; }
    /** A card of equal rows that scroll. `row` draws what goes on top of a row's background. */
    void rows(const Rect& area, const std::string& key, std::size_t count, int row_height,
              const std::function<std::optional<Command>(std::size_t)>& command,
              const std::function<void(const Rect&, std::size_t)>& row);
    /** One muted line in the middle of an empty card. */
    void message(const Rect& r, const std::string& text);
    /** Texts below each other, in the middle of a card. */
    void paragraphs(const Rect& r, const std::vector<std::string>& texts);
    /** What to do before pressing Start. */
    void numbered_steps(const Rect& r, const std::vector<std::string>& steps);
    /** Offers to save what Klipper has learnt, at the bottom of `area`. Returns what is left above it. */
    Rect unsaved_results(const Rect& area);
    std::vector<Reading> readings() const;
    std::string target_suffix(const Reading& r) const;
    void tile(const Rect& r, const lv_image_dsc_t& icon, Color color, std::uint8_t opacity, const std::string& label,
              const std::string& value, const std::string& suffix, std::optional<Command> command);
    void tile(const Rect& r, const Reading& reading);

    // ---- the frame: screen.cpp ----
    void rail();
    struct Status {
        Color color;
        std::string label;
    };
    Status status(bool known) const;
    void header(bool known, int left = kRail, bool with_clock = true);
    /** Always in the top right corner. Returns its left edge. */
    int stop_button();
    /** The bar above a full-screen page: Back and the emergency stop. Returns the free room between them. */
    Rect fullscreen_bar();
    /** The room below that bar. */
    Rect fullscreen_body() const { return {kPad, kHead + kPad, width_ - 2 * kPad, height_ - kHead - 2 * kPad}; }

    // ---- Home: home.cpp ----
    std::string percent() const;
    /** Half of what a card gained in height over the mockup goes to its picture. */
    static int extra_picture_width(int height, int mockup_height);
    void picture(const Rect& area, std::optional<double> printed);
    void job();
    std::string outcome_line(const LastJob& last) const;
    std::string usage_line(const LastJob& last) const;
    void result(const Rect& area, const LastJob& last);
    void idle();
    void recent_files(const Rect& area, const std::vector<GcodeFile>& files);
    /** What decides whether the next print goes well. */
    struct Check {
        std::string label;
        std::string value;
        bool ok;
        Page page;
    };
    std::vector<Check> checks() const;
    void ready_check(const Rect& area, const std::vector<Check>& checks);
    std::vector<QuickControl> all_quick_controls() const;
    std::string label(const QuickControl& control) const;
    const lv_image_dsc_t* icon(const QuickControl& control) const;
    void quick_controls(const Rect& area, const std::vector<QuickControl>& controls);
    void quick_control(const Rect& r, const QuickControl& control);

    // ---- the clock of an idle printer: clock.cpp ----
    void clock();

    // ---- Heat: heat.cpp ----
    void heat();
    void graph(const Rect& r, const std::vector<Reading>& all, std::optional<Command> command = std::nullopt);
    void graph_fullscreen();
    /** Degrees at the top of the graph. */
    int graph_top(const std::vector<Reading>& all, std::size_t seconds) const;
    void keypad(const Keypad& pad);
    void digit(const Rect& r, int value);

    // ---- Move, Filament, Tune, Outputs and Macros: controls.cpp ----
    void move();
    void position(const Rect& r);
    void filament();
    void spool_card(const Rect& r);
    void spools();
    void tune();
    void outputs();
    int output_height(const Output& output) const;
    /** What the user asked for, until the printer reports it. */
    double output_value(const Output& output) const;
    static const lv_image_dsc_t* output_icon(const Output& output, bool on);
    static bool lights_up(const Output& output);
    void output(const Rect& row, std::size_t place);
    void macros();
    /** Says that the page's controls wait for a pause. */
    void locked(Text title, Text detail);
    /** `usable`: which of them can be chosen; empty for all. */
    void segments(const Rect& r, const std::vector<std::string>& labels, std::size_t chosen, Action action,
                  const std::vector<bool>& usable = {});
    /** The machine is busy with something that moves it. */
    bool moving() const;
    /** Nothing that a calibration or a print would disturb. */
    bool is_idle() const { return live_ && is_free(s_) && !moving(); }
    bool may_calibrate() const { return is_idle() && can_calibrate(s_); }
    ButtonSpec home_all() const;
    /** A button that starts a calibration, next to one for homing until the axes are homed. */
    void calibration_button(const Rect& r, const ButtonSpec& spec);

    // ---- Files: files.cpp ----
    void files();
    void row_picture(const Rect& frame, const GcodeFile& file);
    void file_row(const Rect& row, const GcodeFile& file);
    static std::string filament_amount(const FileMetadata& metadata);
    /** How long it prints and what it uses. */
    std::string file_facts(const FileMetadata& metadata) const;
    /** The file whose details are open, or null. */
    const GcodeFile* chosen_file() const;
    void file_details();
    void folders();

    // ---- Camera: camera.cpp ----
    void camera();

    // ---- More and Bed mesh: more.cpp ----
    void more();
    /** On the tile of Notices. */
    void notice_count(const Rect& tile);
    void mesh();
    void mesh_points(const Rect& r);
    bool mesh_loaded() const;
    void mesh_fullscreen();
    /** The mesh on a card, in the view the user chose. */
    void mesh_plot(const Rect& card);
    void mesh_views(const Rect& r);
    void mesh_profiles();

    // ---- Z offset: z_offset.cpp ----
    void z_offset();
    void paper_test(const Rect& area);

    // ---- Bed screws: bed_screws.cpp ----
    struct ScrewCell {
        std::string value;
        std::string detail;
        const lv_image_dsc_t* icon = nullptr;
        Color color = kWhite;
        std::uint8_t strength = LV_OPA_COVER;
        /** The nozzle stands here. */
        bool here = false;
    };
    void bed_screws();
    void bed_screws_paper();
    void screw_round(const Rect& area);
    /** The screws as they lie on the bed, seen from in front of the printer. */
    void screw_plate(const Rect& r, const std::vector<BedScrew>& screws,
                     const std::function<ScrewCell(std::size_t)>& describe);
    std::string screw_turns(int minutes) const;

    // ---- Input shaper: input_shaper.cpp ----
    void input_shaper();
    void shaper_card(const Rect& r, std::size_t axis);
    void shaper_axis();
    double shaper_frequency(std::size_t axis) const;

    // ---- Limits: limits.cpp ----
    void limits();

    // ---- Notices: notices.cpp ----
    void notices();
    void notice_details();
    std::string notice_title(const Notice& notice) const;
    std::string notice_text(const Notice& notice) const;
    std::string notice_origin(const Notice& notice) const;

    // ---- History: history.cpp ----
    struct Outcome {
        std::string label;
        const lv_image_dsc_t* icon;
        Color color;
    };
    void history();
    void past_print_row(const Rect& r, const PastPrint& print);
    void past_print();
    Outcome outcome(const PastPrint& print) const;
    std::string filament_used(const PastPrint& print) const;
    std::string started_at(const PastPrint& print) const;

    // ---- material presets on Home, Heat and Settings: presets.cpp ----
    /** The number of buttons that `preset_buttons` and `preset_menu` need. */
    std::size_t preset_count() const;
    std::size_t direct_presets() const;
    bool can_preheat() const;
    void preset_buttons(const std::vector<Rect>& rects);
    void cooldown_button(const Rect& r);
    /** The list above the last of the buttons, when it is open. Drawn last, on top of the page. */
    void preset_menu(const std::vector<Rect>& rects);
    std::string preset_temperatures(const Preset& preset) const;
    void preset_keyboard(const std::string& name);

    // ---- Settings: settings.cpp ----
    void settings();

    // ---- Updates: updates.cpp ----
    static constexpr int kUpdateRow = 76;
    void updates();
    void update_row(const Rect& r, const Updates& updates, std::size_t place);
    std::string update_name(const std::string& id) const;
    std::string update_versions(const UpdateSource& source) const;
    bool can_install() const;

    // ---- System: system.cpp ----
    struct HostReading {
        const lv_image_dsc_t* icon;
        std::string label;
        std::string value;
        std::string detail;
        Color color = kWhite;
    };
    void system();
    std::vector<HostReading> host_readings(const Host& host) const;
    void host_tile(const Rect& r, const HostReading& reading);
    const char* restart_label(Restart restart) const;
    const char* restart_detail(Restart restart) const;
    bool may_restart(Restart restart) const;

    // ---- Power: power.cpp ----
    void power();
    void power_row(const Rect& r, const PowerDevice& device, bool switching);
    bool can_toggle(const PowerDevice& device) const;
    bool is_switching(std::size_t place) const;
    const PowerDevice* power_device(const std::string& id) const;

    // ---- Console: console.cpp ----
    void console();
    bool can_send() const;

    // ---- the keyboard for G-code and passwords: keyboard.cpp ----
    void keyboard(const Typing& typing);

    // ---- Network: network.cpp ----
    void network();
    void connection(const Rect& r);
    void network_row(const Rect& r, const WifiNetwork& network);
    void signal_bars(int x, int middle, int signal);

    // ---- interruptions: interruptions.cpp ----
    void dialog();
    void notice();
    void fault();
    void connecting();

    Painter& p_;
    const Strings& t_;
    const ScreenView& view_;
    const PrinterState& s_;
    PictureSources pictures_;
    int width_;
    int height_;
    Rect body_;
    /** Readings are current and commands reach the printer. */
    bool live_;
};

} // namespace alabaster_screen::ui
