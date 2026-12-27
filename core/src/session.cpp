#include "alabaster_screen/session.hpp"

#include "alabaster_screen/subscription.hpp"

#include <cstring>
#include <utility>

namespace alabaster_screen {

Session::Session(Transport& transport, ClientIdentity identity)
    : transport_(transport), rpc_(transport), identity_(std::move(identity)) {
    transport_.set_handlers({
        [this] { on_open(); },
        [this] { on_close(); },
        [this](std::string_view text) { rpc_.handle_message(text); },
    });
    rpc_.set_notification_handler(
        [this](std::string_view method, JsonArrayConst params) { on_notification(method, params); });
}

void Session::set_change_handler(std::function<void()> handler) { on_change_ = std::move(handler); }

void Session::changed() {
    if (on_change_) on_change_();
}

void Session::set_availability(Availability availability) {
    if (availability_ == availability) return;
    availability_ = availability;
    changed();
}

void Session::on_open() {
    const std::uint32_t connection = ++connection_;
    JsonDocument params;
    params["client_name"] = identity_.name;
    params["version"] = identity_.version;
    params["type"] = "display";
    params["url"] = identity_.url;
    if (!identity_.api_key.empty()) params["api_key"] = identity_.api_key;

    rpc_.call("server.connection.identify", params.as<JsonVariantConst>(),
              [this, connection](JsonVariantConst, const RpcError* error) {
                  if (error != nullptr || connection != connection_) return;
                  reached_ = true;
                  query_server();
              });
}

void Session::on_close() {
    rpc_.fail_pending("connection closed");
    set_availability(reached_ ? Availability::MoonrakerReconnecting : Availability::MoonrakerConnecting);
}

void Session::query_server() {
    const std::uint32_t connection = connection_;
    rpc_.call("server.info", [this, connection](JsonVariantConst result, const RpcError* error) {
        if (error != nullptr || connection != connection_) return;
        const char* klippy = result["klippy_state"] | "";
        if (std::strcmp(klippy, "ready") == 0) {
            discover_and_subscribe();
        } else if (std::strcmp(klippy, "shutdown") == 0) {
            fetch_klippy_message();
            set_availability(Availability::KlipperShutdown);
        } else if (std::strcmp(klippy, "error") == 0) {
            fetch_klippy_message();
            set_availability(Availability::KlipperError);
        } else {
            set_availability(Availability::KlipperStarting);
        }
    });
}

void Session::refresh() {
    if (transport_.is_open() && reached_) query_server();
}

void Session::fetch_klippy_message() {
    const std::uint32_t connection = connection_;
    rpc_.call("printer.info", [this, connection](JsonVariantConst result, const RpcError* error) {
        if (error != nullptr || connection != connection_) return;
        if (result["hostname"].is<const char*>()) hostname_ = result["hostname"].as<const char*>();
        if (result["state_message"].is<const char*>()) state_.klippy_message = result["state_message"].as<const char*>();
        changed();
    });
}

void Session::discover_and_subscribe() {
    const std::uint32_t connection = connection_;
    rpc_.call("printer.objects.list", [this, connection](JsonVariantConst result, const RpcError*) {
        if (connection != connection_) return;
        // On an error the list is empty, and the screen works without the sensors.
        std::vector<std::string> sensors;
        for (JsonVariantConst object : result["objects"].as<JsonArrayConst>()) {
            const char* name = object | "";
            if (is_sensor(name)) sensors.emplace_back(name);
        }
        subscribe(sensors);
        fetch_limits();
        fetch_temperature_store();
        fetch_last_job();
    });
}

void Session::subscribe(const std::vector<std::string>& sensors) {
    const std::uint32_t connection = connection_;
    // A restart may have removed a sensor or the fan from the configuration.
    state_.sensors.clear();
    state_.fan_speed.reset();
    JsonDocument params;
    write_subscription(params["objects"].to<JsonObject>(), sensors);

    rpc_.call("printer.objects.subscribe", params.as<JsonVariantConst>(),
              [this, connection](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr || connection != connection_) return;
                  apply(result["status"]);
                  klippy_state_changed();
              });
    rpc_.call("printer.info", [this, connection](JsonVariantConst result, const RpcError* error) {
        if (error != nullptr || connection != connection_) return;
        if (result["hostname"].is<const char*>()) {
            hostname_ = result["hostname"].as<const char*>();
            changed();
        }
    });
}

void Session::fetch_limits() {
    const std::uint32_t connection = connection_;
    JsonDocument params;
    params["objects"]["configfile"].to<JsonArray>().add("settings");
    rpc_.call("printer.objects.query", params.as<JsonVariantConst>(),
              [this, connection](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr || connection != connection_) return;
                  apply_settings(state_, result["status"]["configfile"]["settings"]);
                  changed();
              });
}

void Session::fetch_temperature_store() {
    const std::uint32_t connection = connection_;
    rpc_.call("server.temperature_store", [this, connection](JsonVariantConst result, const RpcError* error) {
        if (error != nullptr || connection != connection_) return;
        temperatures_.load(result);
        changed();
    });
}

void Session::fetch_last_job() {
    const std::uint32_t connection = connection_;
    JsonDocument params;
    params["limit"] = 1;
    params["order"] = "desc";
    rpc_.call("server.history.list", params.as<JsonVariantConst>(),
              [this, connection](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr || connection != connection_) return;
                  if (auto job = parse_last_job(result["jobs"][0])) {
                      state_.last_job = std::move(job);
                      changed();
                  }
              });
}

void Session::sample_temperatures() {
    if (availability_ != Availability::Ready) return;
    temperatures_.sample(state_);
    changed();
}

void Session::on_notification(std::string_view method, JsonArrayConst params) {
    if (method == "notify_status_update") {
        apply(params[0]);
        klippy_state_changed();
    } else if (method == "notify_klippy_ready") {
        discover_and_subscribe();
    } else if (method == "notify_klippy_shutdown") {
        state_.klippy = KlippyState::Shutdown;
        set_availability(Availability::KlipperShutdown);
    } else if (method == "notify_history_changed") {
        if (auto job = parse_last_job(params[0]["job"])) {
            state_.last_job = std::move(job);
            changed();
        }
    } else if (method == "notify_klippy_disconnected") {
        set_availability(Availability::KlipperStarting);
    }
}

void Session::apply(JsonObjectConst status) {
    if (status.isNull()) return;
    apply_status(state_, status);
    fetch_metadata_if_needed();
    changed();
}

void Session::klippy_state_changed() {
    switch (state_.klippy) {
    case KlippyState::Ready: set_availability(Availability::Ready); break;
    case KlippyState::Shutdown: set_availability(Availability::KlipperShutdown); break;
    case KlippyState::Error: set_availability(Availability::KlipperError); break;
    case KlippyState::Startup: set_availability(Availability::KlipperStarting); break;
    case KlippyState::Unknown: break;
    }
}

void Session::fetch_metadata_if_needed() {
    if (state_.filename.empty() || state_.filename == state_.metadata_for) return;
    const std::string filename = state_.filename;
    state_.metadata_for = filename;
    state_.metadata.reset();

    JsonDocument params;
    params["filename"] = filename;
    rpc_.call("server.files.metadata", params.as<JsonVariantConst>(),
              [this, filename](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr || state_.metadata_for != filename) return;
                  state_.metadata = parse_metadata(result);
                  changed();
              });
}

void Session::command(const char* method, CommandResult done) {
    rpc_.call(method, [done = std::move(done)](JsonVariantConst, const RpcError* error) {
        if (done) done(error);
    });
}

void Session::gcode(const std::string& script, CommandResult done) {
    JsonDocument params;
    params["script"] = script;
    rpc_.call("printer.gcode.script", params.as<JsonVariantConst>(),
              [done = std::move(done)](JsonVariantConst, const RpcError* error) {
                  if (done) done(error);
              });
}

void Session::pause(CommandResult done) { command("printer.print.pause", std::move(done)); }
void Session::resume(CommandResult done) { command("printer.print.resume", std::move(done)); }
void Session::cancel(CommandResult done) { command("printer.print.cancel", std::move(done)); }
void Session::firmware_restart(CommandResult done) { command("printer.firmware_restart", std::move(done)); }
void Session::restart_klipper(CommandResult done) { command("printer.restart", std::move(done)); }
void Session::emergency_stop(CommandResult done) { command("printer.emergency_stop", std::move(done)); }

void Session::start(const std::string& filename, CommandResult done) {
    JsonDocument params;
    params["filename"] = filename;
    rpc_.call("printer.print.start", params.as<JsonVariantConst>(),
              [done = std::move(done)](JsonVariantConst, const RpcError* error) {
                  if (done) done(error);
              });
}

void Session::set_targets(std::optional<int> extruder, std::optional<int> bed, CommandResult done) {
    std::string script;
    if (extruder) script += "SET_HEATER_TEMPERATURE HEATER=extruder TARGET=" + std::to_string(*extruder);
    if (bed) {
        if (!script.empty()) script += '\n';
        script += "SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=" + std::to_string(*bed);
    }
    if (script.empty()) {
        if (done) done(nullptr);
        return;
    }
    gcode(script, std::move(done));
}

void Session::cooldown(CommandResult done) { gcode("TURN_OFF_HEATERS", std::move(done)); }
void Session::clear_job(CommandResult done) { gcode("SDCARD_RESET_FILE", std::move(done)); }

} // namespace alabaster_screen
