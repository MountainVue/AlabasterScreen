#pragma once

#include "alabaster_screen/printer_state.hpp"
#include "alabaster_screen/rpc_client.hpp"
#include "alabaster_screen/temperature_history.hpp"
#include "alabaster_screen/transport.hpp"

#include <functional>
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

private:
    void on_open();
    void on_close();
    void on_notification(std::string_view method, JsonArrayConst params);
    void query_server();
    void discover_and_subscribe();
    void subscribe(const std::vector<std::string>& sensors);
    void fetch_klippy_message();
    void fetch_limits();
    void fetch_temperature_store();
    void fetch_last_job();
    void fetch_metadata_if_needed();
    void apply(JsonObjectConst status);
    void set_availability(Availability availability);
    void klippy_state_changed();
    void gcode(const std::string& script, CommandResult done);
    void command(const char* method, CommandResult done);
    void changed();

    Transport& transport_;
    RpcClient rpc_;
    ClientIdentity identity_;
    PrinterState state_;
    TemperatureHistory temperatures_;
    Availability availability_ = Availability::MoonrakerConnecting;
    std::string hostname_;
    bool reached_ = false;
    std::uint32_t connection_ = 0;
    std::function<void()> on_change_;
};

} // namespace alabaster_screen
