#pragma once

#include "alabaster_screen/console.hpp"
#include "alabaster_screen/files.hpp"
#include "alabaster_screen/history.hpp"
#include "alabaster_screen/host.hpp"
#include "alabaster_screen/power.hpp"
#include "alabaster_screen/printer_state.hpp"
#include "alabaster_screen/rpc_client.hpp"
#include "alabaster_screen/temperature_history.hpp"
#include "alabaster_screen/transport.hpp"
#include "alabaster_screen/updates.hpp"
#include "alabaster_screen/webcam.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace alabaster_screen {

/**
 * Whether what is on screen is current. The names follow Alabaster's
 * availability vocabulary, so the two describe a restart the same way.
 */
enum class Availability {
    MoonrakerConnecting,   // never reached since start
    MoonrakerReconnecting, // reached before, socket now closed: values are last-known
    KlipperStarting,
    KlipperShutdown,
    KlipperError,
    Ready,
};

struct ClientIdentity {
    std::string name = "AlabasterScreen";
    std::string version = "0.0.0";
    std::string url = "https://github.com/MountainVue/AlabasterScreen";
    std::string api_key;
};

using CommandResult = std::function<void(const RpcError* error)>;

/**
 * One printer's Moonraker session: identify, wait for Klipper, subscribe,
 * keep `state` current from notifications, and send commands.
 */
class Session {
public:
    Session(Transport& transport, ClientIdentity identity);

    const PrinterState& state() const { return state_; }
    const TemperatureHistory& temperatures() const { return temperatures_; }
    Availability availability() const { return availability_; }
    /** The folder last asked for with `browse`. */
    const Folder& folder() const { return folder_; }
    /** The last print has ended and nobody has closed its result yet, on this screen or before a restart. */
    bool has_open_result() const;
    void close_result();
    /** The newest files in `gcodes` and the folders below it; none until Moonraker has answered. */
    const std::optional<std::vector<GcodeFile>>& recent_files() const { return recent_files_; }
    /** Spoolman's spools, once `fetch_spools` has been answered. */
    const std::vector<Spool>& spools() const { return spools_; }
    /** The camera to show; none when Moonraker has none configured. */
    const std::optional<Webcam>& camera() const { return camera_; }
    /** What Moonraker can update, once `fetch_updates` has been answered. */
    const Updates& updates() const { return updates_; }
    /** Kept in Moonraker's database, so it survives a restart; none until Moonraker has answered. */
    const std::optional<ScreenCheck>& screen_check() const { return screen_check_; }
    /** The computer that runs Klipper, once `fetch_host` has been answered. */
    const Host& host() const { return host_; }
    /** What Moonraker can switch. Known without Klipper, which may have no power itself. */
    const std::vector<PowerDevice>& power_devices() const { return power_devices_; }
    /** The console, while it is followed. */
    const ConsoleLog& console() const { return console_; }
    /** Warnings first, then a new version of this screen, then news. */
    const std::vector<Notice>& notices() const { return notices_; }
    /** Past prints, while they are followed. */
    const PrintHistory& history() const { return history_; }
    const std::string& hostname() const { return hostname_; }

    /** Called after every change to `state()` or `availability()`. */
    void set_change_handler(std::function<void()> handler);

    /** Extends the temperature graph. Call once a second; ignored while the readings are not current. */
    void sample_temperatures();

    /**
     * Asks Moonraker how Klipper is doing. It does not announce every change on
     * the way to Ready, so call this now and then while Klipper is starting or
     * has failed to.
     */
    void refresh();

    void pause(CommandResult done);
    void resume(CommandResult done);
    void cancel(CommandResult done);
    void start(const std::string& filename, CommandResult done);
    void firmware_restart(CommandResult done);
    void restart_klipper(CommandResult done);
    void emergency_stop(CommandResult done);
    /** `SET_HEATER_TEMPERATURE`; a null target leaves that heater alone. */
    void set_targets(std::optional<int> extruder, std::optional<int> bed, CommandResult done);
    void cooldown(CommandResult done);
    /** Returns a finished job's printer to Ready. */
    void clear_job(CommandResult done);

    /** `axes` is "XY", "Z" and so on; empty homes them all. Answered when the machine has stopped. */
    void home(const std::string& axes, CommandResult done);
    /** Moves by up to `step` mm, see `jog_distance`. Answered once `state()` has the new position. */
    void jog(Axis axis, double step, bool forward, CommandResult done);
    void motors_off(CommandResult done);
    /** Millimetres of filament; negative retracts. */
    void extrude(double length, CommandResult done);
    void set_speed_factor(int percent, CommandResult done);
    void set_flow_factor(int percent, CommandResult done);
    void set_z_offset(double offset, CommandResult done);
    /** Makes the live Z offset part of the configuration Klipper writes at the next `SAVE_CONFIG`. */
    void keep_z_offset(CommandResult done);
    /** `value` is 0-1; lights and switches are on above 0. */
    void set_output(const Output& output, double value, CommandResult done);
    void run_macro(const std::string& name, CommandResult done);
    /** This and every other calibration need `can_calibrate`. */
    void calibrate_mesh(CommandResult done);
    void load_mesh(const std::string& profile, CommandResult done);
    void clear_mesh(CommandResult done);

    /** Moves over the bed and starts the paper test. */
    void start_z_calibration(CommandResult done);
    /** One press of the paper test, see `paper_distance`. Answered once `state()` has the new height. */
    void move_paper_test(double step, bool closer, CommandResult done);
    /** Ends the paper test, keeping its result or not, and lifts the nozzle off the paper. */
    void end_z_calibration(bool accept, CommandResult done);
    /** Probes the bed at every screw. Answered once `state()` has the result. */
    void measure_screws(CommandResult done);
    /** Lowers the nozzle at the first screw. */
    void start_screw_round(CommandResult done);
    /** Goes on to the next screw. `adjusted`: this one was turned, so all of them are checked again. */
    void accept_screw(bool adjusted, CommandResult done);
    /** Ends the round and lifts the nozzle off the bed. */
    void abort_screw_round(CommandResult done);

    /** Asks for the input shaper's values, which Klipper answers on the console. */
    void fetch_shaper();
    /** Shakes the toolhead for minutes. Nothing but an emergency stop ends it early. */
    void measure_shaper(ShaperAxes axes, CommandResult done);
    void set_shaper_type(Axis axis, const std::string& type, CommandResult done);
    void set_shaper_frequency(Axis axis, double frequency, CommandResult done);
    void set_limit(Limit limit, double value, CommandResult done);
    /** Writes what Klipper has learnt to its configuration, and restarts it. */
    void save_config(CommandResult done);

    /** Lists a folder below `gcodes`, and keeps the list current until another is asked for. */
    void browse(const std::string& path);
    void delete_file(const std::string& path, CommandResult done);

    /** Reads Moonraker's warnings and announcements again; Klipper's come by themselves. */
    void fetch_notices();
    /** Moonraker remembers it for every client. */
    void dismiss_notice(const std::string& id, CommandResult done);

    /** Reads the newest past prints and keeps them current, or stops doing so. */
    void follow_history(bool follow);
    void fetch_more_history();
    /** Keeps the file and the totals. */
    void remove_past_print(const std::string& id, CommandResult done);

    /** Reads the loaded spool again; Spoolman does not announce how much is left. */
    void fetch_spoolman();
    void fetch_spools();
    /** No id: no spool is loaded. */
    void set_spool(std::optional<int> id, CommandResult done);

    /** Reads what Moonraker already knows, which is quick. Then checks MountainVue's sources for news if asked to. */
    void fetch_updates(bool check_mountainvue);
    /**
     * Looks for new versions of MountainVue's sources, or of all the others.
     * Moonraker checks one source at a time and answers a full check only at
     * its end, so each source is asked for on its own, and MountainVue's go
     * ahead of the others that wait.
     */
    void check_updates(bool mountainvue);
    /**
     * Looks for a new version of this screen alone, ahead of the checks that
     * wait, and remembers `now` as `screen_check`.
     */
    void check_screen_update(double now);
    /** Answered when it is installed. Drops the checks that wait. */
    void install_update(const std::string& id, CommandResult done);

    /** Reads everything about the computer. */
    void fetch_host();
    /** Reads only what changes all the time. Does nothing while the last answer is still on its way. */
    void fetch_host_stats();
    /** Does nothing when `can_restart` forbids it or an update is being installed. */
    void restart(Restart restart, CommandResult done);

    /** Does nothing when `can_switch` forbids it. */
    void set_power(const std::string& id, bool on, CommandResult done);

    /** Reads the console's history and keeps it current, or stops doing so. */
    void follow_console(bool follow);
    /** The only G-code that goes out as it is, macros included: the user typed it. */
    void send_gcode(const std::string& line, CommandResult done);

private:
    void on_open();
    void on_close();
    void on_notification(std::string_view method, JsonArrayConst params);
    void query_server();
    void discover_and_subscribe();
    void subscribe(const std::vector<std::string>& sensors);
    void fetch_folder();
    void fetch_recent_files();
    void fetch_recent_metadata(const GcodeFile& file);
    void fetch_active_spool(std::optional<int> id);
    void fetch_klippy_message();
    void fetch_webcams();
    void fetch_power_devices();
    void fetch_console();
    void apply_power_device(JsonVariantConst device);
    void fetch_limits();
    void fetch_temperature_store();
    void fetch_last_job();
    void fetch_closed_result();
    void fetch_screen_check();
    void save_screen_check();
    void fetch_announcements();
    void fetch_history();
    void collect_notices();
    void run_then_reread(const std::string& script, const char* object, CommandResult done);
    void set_shaper(Axis axis, const std::string& setting, const std::string& value, CommandResult done);
    void fetch_metadata();
    void apply(JsonObjectConst status, bool resubscribed = false);
    void apply_updates(JsonVariantConst status);
    void check_next_source();
    void read_updates(std::function<void()> then);
    void set_availability(Availability availability);
    void klippy_state_changed();
    void gcode(const std::string& script, CommandResult done);
    /** Reads one of Klipper's objects again, ahead of its next report. */
    void reread(const char* object, CommandResult done);
    void command(const char* method, CommandResult done);
    void command(const char* method, const JsonDocument& params, CommandResult done);
    void changed();

    Transport& transport_;
    RpcClient rpc_;
    ClientIdentity identity_;
    PrinterState state_;
    TemperatureHistory temperatures_;
    Availability availability_ = Availability::MoonrakerConnecting;
    std::string hostname_;
    Folder folder_;
    bool browsing_ = false;
    std::optional<std::vector<GcodeFile>> recent_files_;
    /** The id of the job whose result was closed last; none until Moonraker has answered. */
    std::optional<std::string> closed_result_;
    std::vector<Spool> spools_;
    std::optional<Webcam> camera_;
    Updates updates_;
    std::optional<ScreenCheck> screen_check_;
    Host host_;
    bool host_asked_ = false;
    std::vector<PowerDevice> power_devices_;
    ConsoleLog console_;
    bool following_console_ = false;
    std::vector<Notice> moonraker_warnings_;
    std::vector<Notice> announcements_;
    std::vector<Notice> notices_;
    PrintHistory history_;
    bool following_history_ = false;
    /** The input shaper is or has been on screen. */
    bool shaper_asked_ = false;
    int history_rows_ = 0;
    /** Counts the questions, so only the answer to the last one is used. */
    int history_asked_ = 0;
    /** Moonraker has not answered this screen's own update yet. */
    bool update_in_flight_ = false;
    bool reached_ = false;
    std::uint32_t connection_ = 0;
    std::function<void()> on_change_;
};

} // namespace alabaster_screen
