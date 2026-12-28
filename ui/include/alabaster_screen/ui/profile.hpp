#pragma once

#include "alabaster_screen/build_log.hpp"
#include "alabaster_screen/config.hpp"
#include "alabaster_screen/network.hpp"
#include "alabaster_screen/printer_state.hpp"
#include "alabaster_screen/session.hpp"
#include "alabaster_screen/temperature_history.hpp"
#include "alabaster_screen/text.hpp"
#include "alabaster_screen/ui/navigation.hpp"
#include "alabaster_screen/ui/thumbnail.hpp"

#include <lvgl.h>

#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace alabaster_screen::ui {

/** What a target knows about its screen, used to pick a profile. */
struct DisplayInfo {
    int width = 0;
    int height = 0;
};

/** The printer's camera, for the Camera page. */
struct CameraView {
    /** The latest picture, or null. */
    std::shared_ptr<const Thumbnail> picture;
    /** The camera did not answer with a usable picture. */
    bool failed = false;
};

struct NetworkView {
    Network network;
    bool searching = false;
    /** The network being connected to, or empty. */
    std::string joining;
};

/** Everything a profile draws, assembled by the controller. */
struct ScreenView {
    const PrinterState* state = nullptr;
    Availability availability = Availability::MoonrakerConnecting;
    std::string printer_name;
    std::string moonraker_address;
    std::string device_address;
    std::string finish_clock; // empty when no wall clock is known
    const std::vector<Preset>* presets = nullptr;
    std::optional<int> active_preset;
    Overlay overlay = Overlay::None;
    Page page = Page::Home;
    std::optional<Keypad> keypad;
    /** See `Navigation::preset_name`. */
    std::optional<std::string> preset_name;
    /** See `Navigation::typing`. */
    std::optional<Typing> typing;
    std::string clock; // empty when no wall clock is known
    /** See `Session::has_open_result`. */
    bool open_result = false;
    /** When `state->last_job` ended: a clock time if that was today, else a date. */
    std::string last_job_time;
    bool last_job_today = false;
    /** Today, for the clock: "Monday 28 December". */
    std::string date;
    const TemperatureHistory* temperatures = nullptr;
    /** The slicer's picture of the file being printed, just printed, or whose details are open; or null. */
    const Thumbnail* thumbnail = nullptr;
    /** None: no camera is configured. */
    std::optional<CameraView> camera;
    Choices choices;
    int rotation = 0;
    /** For each of `kRotations`, whether a layout fits the display turned that way. */
    std::array<bool, kRotations.size()> rotation_fits{};
    /** See `Config::invert_z`. */
    bool invert_z = false;
    bool startup_animation = true;
    HomeView home_view = HomeView::ReadyCheck;
    /** See `Config::quick_controls`. */
    std::optional<std::vector<std::string>> quick_controls;
    /** See `Config::confirm_temperature`. */
    bool confirm_temperature = true;
    /** See `Config::clock_minutes`. */
    int clock_minutes = 0;
    /** See `Config::update_check_days`. */
    int update_check_days = 0;
    /** See `Config::update_install_minutes`. */
    int update_install_minutes = 0;
    GraphOptions graph;
    /** See `Config::mesh_3d`. */
    bool mesh_3d = false;
    const Folder* folder = nullptr;
    /** See `Session::recent_files`; null until they are known. */
    const std::vector<GcodeFile>* recent_files = nullptr;
    /** Their pictures as the slicer made them, by `card_picture_key`. */
    const std::map<std::string, Thumbnail>* card_pictures = nullptr;
    const std::vector<Spool>* spools = nullptr;
    const Updates* updates = nullptr;
    const Host* host = nullptr;
    const std::vector<PowerDevice>* power_devices = nullptr;
    const ConsoleLog* console = nullptr;
    const NetworkView* network = nullptr;
    /** See `Session::notices`. */
    const std::vector<Notice>* notices = nullptr;
    const PrintHistory* history = nullptr;
    /** Pictures for the rows of the file list, by `row_picture_key`. */
    const std::map<std::string, Thumbnail>* row_pictures = nullptr;
    /** Reads a time since the epoch as "Today 11:20", "Yesterday" or a date. */
    std::function<std::string(double)> describe_time;
    /** Reads it as a clock time. */
    std::function<std::string(double)> clock_time;

    /** Dials the user has turned further than the printer has reported. */
    std::map<Dial, double> wanted_dials;
    /** The same for `PrinterState::outputs` by object, for the limits by `limit_key` and for the input shaper by `shaper_key`. */
    std::map<std::string, double> wanted_values;

    /** The commands in flight, drawn as pending. */
    std::vector<Command> pending;

    bool is_pending(Action action) const {
        return std::any_of(pending.begin(), pending.end(), [&](const Command& c) { return c.action == action; });
    }
    bool is_pending(const Command& command) const {
        return std::find(pending.begin(), pending.end(), command) != pending.end();
    }
    /** Why the last command failed, or empty. */
    std::string notice;
};

/** Changes with the file, so a new version never shows an old picture. */
std::string row_picture_key(const GcodeFile& file);
std::string card_picture_key(const GcodeFile& file);

std::string limit_key(Limit limit);
std::string shaper_key(std::size_t axis);

/** What a dial stands at: 1 is 100 % for all but the Z offset, which is in millimetres. */
double dial_value(const PrinterState& state, Dial dial);

/** One press of its button away from `value`, inside the dial's range. */
double turn_dial(Dial dial, double value, bool up);

using ActionHandler = std::function<void(Action action, int argument)>;

/**
 * One layout for one class of display. A profile owns the widgets on the
 * screen it is given and redraws them from a ScreenView; it never talks to
 * Moonraker.
 */
class Profile {
public:
    virtual ~Profile() = default;
    virtual void attach(lv_obj_t* screen, const Strings& strings, ActionHandler on_action) = 0;
    virtual void show_startup() {}
    virtual void show(const ScreenView& view) = 0;
    /** The room for a camera's picture. A picture that fits it is drawn as it is. */
    virtual DisplayInfo camera_size() const { return {}; }
    /** The side of the square that a picture in `ScreenView::row_pictures` has to fit. */
    virtual int row_picture_size() const { return 64; }
    /** Shows the next version being compiled, in place of everything else. */
    virtual void show_build(const BuildLog& log) = 0;
};

struct ProfileInfo {
    const char* id;
    const char* description;
    /** 0 = cannot drive this display; higher = better fit. */
    int (*fit)(const DisplayInfo& display);
    std::unique_ptr<Profile> (*create)();
};

const std::vector<ProfileInfo>& profiles();

struct ProfileChoice {
    const ProfileInfo* profile = nullptr;
    std::string reason;
};

/**
 * `requested` is the config's `screen` option: "auto" picks the best fit for
 * the display, anything else names a profile and wins even when it does not
 * fit, so the user can always override detection.
 */
ProfileChoice choose_profile(const DisplayInfo& display, std::string_view requested);

} // namespace alabaster_screen::ui
