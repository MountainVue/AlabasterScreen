#pragma once

#include "alabaster_screen/config.hpp"
#include "alabaster_screen/network.hpp"
#include "alabaster_screen/session.hpp"
#include "alabaster_screen/text.hpp"
#include "alabaster_screen/ui/profile.hpp"

#include <ctime>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace alabaster_screen::app {

/** What the Settings page changes outside the controller. */
struct Settings {
    /** Rewrites .AlabasterScreen.conf with what `edit` makes of it. False when that failed or `edit` gave nothing. */
    using Edit = std::function<std::optional<std::string>(const std::string& text)>;
    std::function<bool(const Edit& edit)> save;
    std::function<void(const std::string& code)> use_language;
    std::function<void(int degrees)> rotate;
    /** Whether a layout fits the display turned that way. Without one the program cannot start again. */
    std::function<bool(int degrees)> can_rotate;
    int rotation = 0;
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
    bool mesh_3d = false;
};

/** The network of this computer. Each starts at once and is answered from another thread. */
struct NetworkAccess {
    /** Looks for networks first when asked to, which takes some seconds. */
    std::function<std::future<Network>(bool search)> read;
    std::function<std::future<JoinResult>(const WifiNetwork& network, const std::string& password)> join;
    std::function<std::future<JoinResult>(const WifiNetwork& network)> forget;
};

/**
 * Joins the session, the navigation and the profile: turns what the printer
 * reports into a ScreenView, and taps into navigation or commands.
 */
class Controller {
public:
    /** Starts fetching a file from the `gcodes` folder. */
    using Fetch = std::function<std::future<std::optional<std::string>>(const std::string& path)>;

    /** Starts fetching a camera's picture, resized to fit `room`. Null when there is none to be had. */
    using Snapshot =
        std::function<std::future<std::shared_ptr<const ui::Thumbnail>>(const Webcam& camera, ui::DisplayInfo room)>;

    Controller(Session& session, const PrinterEntry& printer, std::vector<Preset> presets, const Strings& strings,
               ui::Profile& profile, Fetch fetch, Snapshot snapshot, Settings settings, NetworkAccess network);

    void on_action(ui::Action action, int argument);

    /** Call from the main loop with the current time; redraws when something changed. */
    void tick(std::time_t now);

    /** Call while the screen is touched, also where nothing takes the tap. */
    void touched() { quiet_seconds_ = unused_seconds_ = 0; }

private:
    /** A value the user turns faster than the printer follows. Only the latest is sent. */
    struct Turn {
        double wanted = 0;
        bool in_flight = false;
        std::time_t settled_by = 0;
        std::function<double()> reported;
        std::function<void(double, CommandResult)> send;
    };

    /** Taps that name something by its place in a list, and pages that need fresh data. */
    bool open(ui::Action action, int argument);
    /** What the Settings page asks for. The file comes first, so the screen never shows what is not saved. */
    bool change_setting(ui::Action action, int argument);
    void entered(ui::Page from);
    /** Changes the page without a tap. */
    void show_page(ui::Page page);
    /** Nothing is going on that the clock would hide. */
    bool may_show_clock() const;
    /** Looks for a new version of this screen, and installs it, as Settings says. Call once a second. */
    void keep_up_to_date();
    bool update_check_is_due() const;
    void command(ui::Action action, int argument);
    void turn(const std::string& key, Turn next);
    void send_turn(const std::string& key);
    void drop_settled_turns();
    bool is_pending(ui::Action action) const;
    CommandResult track(ui::Action action, int argument = 0);
    void report(ui::Action action, const RpcError& error);
    void show_notice(std::string text);
    std::string describe_time(double time) const;
    const GcodeFile* chosen_file() const;
    void update_file_pictures();
    /** A new picture every second, only while the Camera page is open. */
    void update_camera();
    void read_network(bool search);
    void join_network();
    void forget_network();
    void update_network();
    void report_join(JoinResult result);
    void drop_stale_dialogs();
    bool may_change_targets(const ui::Command& change) const;
    void change_targets(const ui::Command& change, bool confirmed);
    void leave_missing_page();
    void set_limit(Limit limit, double value);
    void update_thumbnail();
    std::optional<int> active_preset() const;
    void show(std::time_t now);

    Session& session_;
    PrinterEntry printer_;
    std::vector<Preset> presets_;
    const Strings& strings_;
    ui::Profile& profile_;
    Fetch fetch_;
    Snapshot snapshot_;
    Settings settings_;
    NetworkAccess network_access_;

    ui::Navigation navigation_;
    std::vector<ui::Command> pending_;
    std::map<std::string, Turn> turns_;
    std::string notice_;
    std::time_t notice_until_ = 0;
    std::time_t now_ = 0;
    bool dirty_ = true;
    /** Counted, not read off the wall clock, which jumps when the computer gets the time. */
    int quiet_seconds_ = 0;
    /** The same, but goes on while the clock shows and starts over while a heater is on. */
    int unused_seconds_ = 0;
    int seconds_running_ = 0;
    /** Since it last looked for a new version of this screen by itself. None: not since it started. */
    std::optional<int> seconds_since_check_;
    /** The same for installing one. */
    std::optional<int> seconds_since_install_;

    std::string thumbnail_path_;
    std::future<std::optional<std::string>> thumbnail_download_;
    ui::Thumbnail thumbnail_;

    std::map<std::string, ui::Thumbnail> row_pictures_;
    std::map<std::string, ui::Thumbnail> card_pictures_;
    /** The one being fetched, for a card on Home or for a row of the file list. */
    std::string file_picture_key_;
    bool for_card_ = false;
    std::future<std::optional<std::string>> file_picture_download_;

    ui::CameraView camera_;
    std::time_t camera_asked_ = 0;
    std::future<std::shared_ptr<const ui::Thumbnail>> camera_download_;

    ui::NetworkView network_;
    std::future<Network> network_reading_;
    std::future<JoinResult> joining_;
    std::future<JoinResult> forgetting_;
    /** Kept while connecting, to be corrected when the network refuses it. */
    std::string password_;
    bool search_next_ = false;
    std::time_t network_asked_ = 0;

    /** When opening Updates last checked MountainVue's sources by itself. */
    std::optional<std::time_t> updates_checked_;
};

} // namespace alabaster_screen::app
