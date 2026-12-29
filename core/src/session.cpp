#include "alabaster_screen/session.hpp"

#include "alabaster_screen/subscription.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <utility>

namespace alabaster_screen {

namespace {

constexpr std::size_t kRecentFiles = 3;
/** Where Moonraker's database keeps what must outlive this app. */
constexpr const char* kDatabase = "alabaster_screen";
constexpr const char* kClosedResult = "closed_result";
constexpr const char* kScreenCheck = "update_check";

/** Without trailing zeros, and never in the exponent form Klipper cannot read. */
std::string number(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.3f", value);
    std::string result = text;
    result.erase(result.find_last_not_of('0') + 1);
    if (result.back() == '.') result.pop_back();
    return result == "-0" ? "0" : result;
}

} // namespace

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
                  fetch_webcams();
                  fetch_power_devices();
                  fetch_announcements();
                  if (following_history_) fetch_history();
                  if (following_console_) fetch_console();
                  fetch_updates(false);
                  if (!screen_check_) fetch_screen_check();
              });
}

void Session::on_close() {
    rpc_.fail_pending("connection closed");
    updates_.queue.clear();
    updates_.installing = false;
    updates_.installing_id.clear();
    set_availability(reached_ ? Availability::MoonrakerReconnecting : Availability::MoonrakerConnecting);
}

void Session::query_server() {
    const std::uint32_t connection = connection_;
    rpc_.call("server.info", [this, connection](JsonVariantConst result, const RpcError* error) {
        if (error != nullptr || connection != connection_) return;
        moonraker_warnings_ = parse_moonraker_warnings(result);
        collect_notices();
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

void Session::fetch_webcams() {
    const std::uint32_t connection = connection_;
    rpc_.call("server.webcams.list", [this, connection](JsonVariantConst result, const RpcError* error) {
        if (error != nullptr || connection != connection_) return;
        camera_ = parse_webcam(result["webcams"]);
        changed();
    });
}

void Session::discover_and_subscribe() {
    const std::uint32_t connection = connection_;
    rpc_.call("printer.objects.list", [this, connection](JsonVariantConst result, const RpcError*) {
        if (connection != connection_) return;
        // On an error the list is empty, and the screen works without what it names.
        std::vector<std::string> objects;
        std::vector<std::string> sensors;
        for (JsonVariantConst object : result["objects"].as<JsonArrayConst>()) {
            objects.emplace_back(object | "");
            if (is_sensor(objects.back())) sensors.push_back(objects.back());
        }
        apply_objects(state_, objects);
        subscribe(sensors);
        fetch_limits();
        fetch_temperature_store();
        fetch_last_job();
        fetch_closed_result();
        fetch_spoolman();
        fetch_recent_files();
        if (browsing_) fetch_folder();
    });
}

void Session::subscribe(const std::vector<std::string>& sensors) {
    const std::uint32_t connection = connection_;
    JsonDocument params;
    write_subscription(params["objects"].to<JsonObject>(), state_, sensors);

    rpc_.call("printer.objects.subscribe", params.as<JsonVariantConst>(),
              [this, connection](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr || connection != connection_) return;
                  apply(result["status"], true);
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
                  if (shaper_asked_) fetch_shaper();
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

void Session::fetch_closed_result() {
    const std::uint32_t connection = connection_;
    JsonDocument params;
    params["namespace"] = kDatabase;
    params["key"] = kClosedResult;
    rpc_.call("server.database.get_item", params.as<JsonVariantConst>(),
              [this, connection](JsonVariantConst result, const RpcError* error) {
                  if (connection != connection_) return;
                  // Moonraker answers with an error until something has been saved.
                  if (error == nullptr) closed_result_ = result["value"] | "";
                  if (!closed_result_) closed_result_ = "";
                  changed();
              });
}

void Session::fetch_screen_check() {
    JsonDocument params;
    params["namespace"] = kDatabase;
    params["key"] = kScreenCheck;
    rpc_.call("server.database.get_item", params.as<JsonVariantConst>(),
              [this](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr && (error->code == RpcClient::kConnectionLostCode || error->code == RpcClient::kNotSentCode)) {
                      return;
                  }
                  // Moonraker answers with an error until something has been saved.
                  screen_check_.emplace();
                  if (error != nullptr) return;
                  screen_check_->time = result["value"]["time"] | 0.0;
                  screen_check_->succeeded = result["value"]["succeeded"] | false;
              });
}

void Session::save_screen_check() {
    JsonDocument params;
    params["namespace"] = kDatabase;
    params["key"] = kScreenCheck;
    params["value"]["time"] = screen_check_->time;
    params["value"]["succeeded"] = screen_check_->succeeded;
    rpc_.call("server.database.post_item", params.as<JsonVariantConst>(), [](JsonVariantConst, const RpcError*) {});
}

bool Session::has_open_result() const {
    if (!closed_result_ || has_active_job(state_)) return false;
    const std::optional<LastJob> job = finished_job(state_);
    return job && !job->id.empty() && job->id > *closed_result_;
}

void Session::close_result() {
    if (!has_open_result()) return;
    closed_result_ = finished_job(state_)->id;
    JsonDocument params;
    params["namespace"] = kDatabase;
    params["key"] = kClosedResult;
    params["value"] = *closed_result_;
    rpc_.call("server.database.post_item", params.as<JsonVariantConst>(), [](JsonVariantConst, const RpcError*) {});
    changed();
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
        if (following_history_) fetch_history();
    } else if (method == "notify_filelist_changed") {
        const std::string_view action = params[0]["action"] | "";
        const std::string_view root = params[0]["item"]["root"] | "";
        const std::string_view path = params[0]["item"]["path"] | "";
        if (action != "delete_file" && root == "gcodes" && path == state_.filename && has_active_job(state_)) {
            fetch_metadata();
        }
        fetch_recent_files();
        if (browsing_) fetch_folder();
        if (following_history_) fetch_history();
    } else if (method == "notify_announcement_update") {
        announcements_ = parse_announcements(params[0]["entries"]);
        collect_notices();
        changed();
    } else if (method == "notify_announcement_dismissed" || method == "notify_announcement_wake") {
        fetch_announcements();
    } else if (method == "notify_active_spool_set") {
        JsonVariantConst id = params[0]["spool_id"];
        fetch_active_spool(id.is<int>() ? std::optional<int>(id.as<int>()) : std::nullopt);
    } else if (method == "notify_spoolman_status_changed") {
        fetch_spoolman();
    } else if (method == "notify_webcams_changed") {
        camera_ = parse_webcam(params[0]["webcams"]);
        changed();
    } else if (method == "notify_update_refreshed") {
        apply_updates(params[0]);
    } else if (method == "notify_update_response") {
        const bool complete = params[0]["complete"] | false;
        updates_.output = params[0]["message"] | "";
        if (!update_in_flight_) {
            updates_.installing = !complete;
            updates_.installing_id = complete ? "" : params[0]["application"] | "";
            if (complete) fetch_updates(false);
        }
        changed();
    } else if (method == "notify_power_changed") {
        apply_power_device(params[0]);
        changed();
    } else if (method == "notify_gcode_response") {
        const std::string reply = params[0] | "";
        for (std::size_t start = 0; start < reply.size();) {
            const std::size_t end = std::min(reply.find('\n', start), reply.size());
            apply_shaper_reply(state_.shaper, std::string_view(reply).substr(start, end - start));
            start = end + 1;
        }
        if (state_.screw_round) apply_screw_reply(*state_.screw_round, reply);
        if (following_console_) console_.add_reply(reply, static_cast<double>(std::time(nullptr)));
        if (following_console_ || shaper_asked_ || state_.screw_round) changed();
    } else if (method == "notify_klippy_disconnected") {
        set_availability(Availability::KlipperStarting);
    }
}

void Session::apply(JsonObjectConst status, bool resubscribed) {
    if (status.isNull()) return;
    const bool was_active = has_active_job(state_);
    apply_status(state_, status);
    collect_notices();
    const bool started = !was_active && has_active_job(state_);
    // Another file can have taken the name since the last print, or while the connection was down.
    if (state_.filename != state_.metadata_for || started || resubscribed) fetch_metadata();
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

void Session::fetch_metadata() {
    if (state_.filename.empty()) return;
    const std::string filename = state_.filename;
    if (filename != state_.metadata_for) state_.metadata.reset();
    state_.metadata_for = filename;

    JsonDocument params;
    params["filename"] = filename;
    rpc_.call("server.files.metadata", params.as<JsonVariantConst>(),
              [this, filename](JsonVariantConst result, const RpcError* error) {
                  if (state_.metadata_for != filename) return;
                  if (error == nullptr) {
                      state_.metadata = parse_metadata(result);
                  } else if (error->code == RpcClient::kConnectionLostCode || error->code == RpcClient::kNotSentCode) {
                      return;
                  } else {
                      state_.metadata.reset();
                  }
                  changed();
              });
}

void Session::command(const char* method, CommandResult done) {
    rpc_.call(method, [done = std::move(done)](JsonVariantConst, const RpcError* error) {
        if (done) done(error);
    });
}

void Session::command(const char* method, const JsonDocument& params, CommandResult done) {
    rpc_.call(method, params.as<JsonVariantConst>(), [done = std::move(done)](JsonVariantConst, const RpcError* error) {
        if (done) done(error);
    });
}

void Session::gcode(const std::string& script, CommandResult done) {
    JsonDocument params;
    params["script"] = script;
    command("printer.gcode.script", params, std::move(done));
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
    command("printer.print.start", params, std::move(done));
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

void Session::home(const std::string& axes, CommandResult done) {
    std::string script = "G28";
    for (char axis : axes) script += std::string(" ") + axis;
    // Klipper answers once the script has run, when the last moves are only queued.
    gcode(script + "\nM400", std::move(done));
}

void Session::jog(Axis axis, double step, bool forward, CommandResult done) {
    const double distance = jog_distance(state_, axis, step, forward);
    if (!can_jog(state_, axis) || distance == 0) {
        if (done) done(nullptr);
        return;
    }
    const char letter = "XYZ"[static_cast<std::size_t>(axis)];
    const int feedrate = axis == Axis::Z ? 600 : 6000;
    gcode("SAVE_GCODE_STATE NAME=_alabaster_screen_move\nG91\nG1 " + std::string(1, letter) + number(distance) + " F" +
              std::to_string(feedrate) + "\nRESTORE_GCODE_STATE NAME=_alabaster_screen_move",
          [this, connection = connection_, done = std::move(done)](const RpcError* error) {
              if (error != nullptr || connection != connection_) {
                  if (done) done(error);
                  return;
              }
              // The next press is cut short from here, so it must not see the old position.
              reread("gcode_move", done);
          });
}

void Session::reread(const char* object, CommandResult done) {
    JsonDocument params;
    params["objects"][object] = nullptr;
    rpc_.call("printer.objects.query", params.as<JsonVariantConst>(),
              [this, done = std::move(done)](JsonVariantConst result, const RpcError* error) {
                  if (error == nullptr) apply(result["status"]);
                  if (done) done(nullptr);
              });
}

void Session::motors_off(CommandResult done) { gcode("M84", std::move(done)); }

void Session::extrude(double length, CommandResult done) {
    gcode("SAVE_GCODE_STATE NAME=_alabaster_screen_extrude\nM83\nG1 E" + number(length) +
              " F300\nRESTORE_GCODE_STATE NAME=_alabaster_screen_extrude",
          std::move(done));
}

void Session::set_speed_factor(int percent, CommandResult done) {
    gcode("M220 S" + std::to_string(percent), std::move(done));
}

void Session::set_flow_factor(int percent, CommandResult done) {
    gcode("M221 S" + std::to_string(percent), std::move(done));
}

void Session::set_z_offset(double offset, CommandResult done) {
    gcode("SET_GCODE_OFFSET Z=" + number(offset) + " MOVE=1", std::move(done));
}

void Session::keep_z_offset(CommandResult done) {
    if (state_.z_offset_home == ZOffsetHome::None) {
        if (done) done(nullptr);
        return;
    }
    gcode(state_.z_offset_home == ZOffsetHome::Probe ? "Z_OFFSET_APPLY_PROBE" : "Z_OFFSET_APPLY_ENDSTOP", std::move(done));
}

void Session::set_output(const Output& output, double value, CommandResult done) {
    const std::string name = output.object.substr(output.object.find(' ') + 1);
    switch (output.kind) {
    case OutputKind::PartFan: gcode("M106 S" + std::to_string(std::lround(value * 255)), std::move(done)); break;
    case OutputKind::Fan: gcode("SET_FAN_SPEED FAN=" + name + " SPEED=" + number(value), std::move(done)); break;
    case OutputKind::Dimmer:
        gcode("SET_PIN PIN=" + name + " VALUE=" + number(value * output.scale), std::move(done));
        break;
    case OutputKind::Switch: gcode("SET_PIN PIN=" + name + " VALUE=" + (value > 0 ? "1" : "0"), std::move(done)); break;
    case OutputKind::Light: {
        const bool on = value > 0;
        const bool has_white = output.channels.find('W') != std::string::npos;
        const std::string color = on && !has_white ? "1" : "0";
        std::string script = "SET_LED LED=\"" + name + "\" RED=" + color + " GREEN=" + color + " BLUE=" + color;
        if (has_white) script += std::string(" WHITE=") + (on ? "1" : "0");
        gcode(script + " SYNC=0", std::move(done));
        break;
    }
    case OutputKind::Automatic:
        if (done) done(nullptr);
        break;
    }
}

void Session::run_macro(const std::string& name, CommandResult done) { gcode(name, std::move(done)); }

void Session::calibrate_mesh(CommandResult done) {
    gcode("BED_MESH_CALIBRATE", std::move(done));
}

void Session::load_mesh(const std::string& profile, CommandResult done) {
    gcode("BED_MESH_PROFILE LOAD=\"" + profile + "\"", std::move(done));
}

void Session::clear_mesh(CommandResult done) { gcode("BED_MESH_CLEAR", std::move(done)); }

void Session::start_z_calibration(CommandResult done) {
    constexpr double kTravelHeight = 10;
    const ZCalibration& calibration = state_.z_calibration;
    const Motion& motion = state_.motion;
    std::array<double, 2> over_bed{};
    for (std::size_t i = 0; i < 2; ++i) {
        over_bed[i] = calibration.over_bed ? (*calibration.over_bed)[i]
                                           : (motion.minimum[i].value_or(0) + motion.maximum[i].value_or(0)) / 2;
    }
    std::string script = "SAVE_GCODE_STATE NAME=_alabaster_screen_move\nG90\n";
    if (motion.position[2] < kTravelHeight) script += "G1 Z" + number(kTravelHeight) + " F600\n";
    script += "G1 X" + number(over_bed[0]) + " Y" + number(over_bed[1]) +
              " F6000\nRESTORE_GCODE_STATE NAME=_alabaster_screen_move\n";
    gcode(script + calibration.command, [this, connection = connection_, done = std::move(done)](const RpcError* error) {
        if (error != nullptr || connection != connection_) {
            if (done) done(error);
            return;
        }
        reread("manual_probe", done);
    });
}

void Session::move_paper_test(double step, bool closer, CommandResult done) {
    gcode("TESTZ Z=" + number(paper_distance(state_, step, closer)) + "\nM400",
          [this, connection = connection_, done = std::move(done)](const RpcError* error) {
              if (error != nullptr || connection != connection_) {
                  if (done) done(error);
                  return;
              }
              reread("manual_probe", done);
          });
}

void Session::end_z_calibration(bool accept, CommandResult done) {
    constexpr double kLift = 10;
    gcode(accept ? "ACCEPT" : "ABORT", [this, connection = connection_, done = std::move(done)](const RpcError* error) {
        if (error != nullptr || connection != connection_) {
            if (done) done(error);
            return;
        }
        // A manual mesh goes on to its next point, and is still active then. `jog` leaves that alone.
        reread("manual_probe", [this, done](const RpcError*) { jog(Axis::Z, kLift, true, done); });
    });
}

void Session::run_then_reread(const std::string& script, const char* object, CommandResult done) {
    gcode(script,
          [this, object, connection = connection_, done = std::move(done)](const RpcError* error) {
              if (error != nullptr || connection != connection_) {
                  if (done) done(error);
                  return;
              }
              reread(object, done);
          });
}

void Session::measure_screws(CommandResult done) {
    run_then_reread("SCREWS_TILT_CALCULATE", "screws_tilt_adjust", std::move(done));
}

void Session::start_screw_round(CommandResult done) {
    run_then_reread("BED_SCREWS_ADJUST\nM400", "bed_screws", std::move(done));
}

void Session::accept_screw(bool adjusted, CommandResult done) {
    gcode(adjusted ? "ADJUSTED\nM400" : "ACCEPT\nM400",
          [this, connection = connection_, done = std::move(done)](const RpcError* error) {
              if (error != nullptr || connection != connection_) {
                  if (done) done(error);
                  return;
              }
              reread("bed_screws", done);
          });
}

void Session::abort_screw_round(CommandResult done) {
    constexpr double kLift = 10;
    gcode("ABORT", [this, connection = connection_, done = std::move(done)](const RpcError* error) {
        if (error != nullptr || connection != connection_) {
            if (done) done(error);
            return;
        }
        // `jog` needs to know that the round is over.
        reread("bed_screws", [this, done](const RpcError*) { jog(Axis::Z, kLift, true, done); });
    });
}

void Session::fetch_shaper() {
    shaper_asked_ = true;
    if (state_.shaper.present) gcode("SET_INPUT_SHAPER", nullptr);
}

void Session::measure_shaper(ShaperAxes axes, CommandResult done) {
    shaper_asked_ = true;
    begin_measuring(state_.shaper, axes);
    changed();
    const char* axis = axes == ShaperAxes::X ? " AXIS=X" : axes == ShaperAxes::Y ? " AXIS=Y" : "";
    gcode(std::string("SHAPER_CALIBRATE") + axis,
          [this, done = std::move(done)](const RpcError* error) {
              end_measuring(state_.shaper);
              if (done) done(error);
          });
}

void Session::set_shaper(Axis axis, const std::string& setting, const std::string& value, CommandResult done) {
    gcode("SET_INPUT_SHAPER " + setting + (axis == Axis::X ? "_X=" : "_Y=") + value, std::move(done));
}

void Session::set_shaper_type(Axis axis, const std::string& type, CommandResult done) {
    set_shaper(axis, "SHAPER_TYPE", type, std::move(done));
}

void Session::set_shaper_frequency(Axis axis, double frequency, CommandResult done) {
    set_shaper(axis, "SHAPER_FREQ", number(frequency), std::move(done));
}

void Session::set_limit(Limit limit, double value, CommandResult done) {
    constexpr const char* kNames[] = {"VELOCITY", "ACCEL", "SQUARE_CORNER_VELOCITY", "MINIMUM_CRUISE_RATIO"};
    gcode(std::string("SET_VELOCITY_LIMIT ") + kNames[static_cast<std::size_t>(limit)] + "=" + number(value),
          std::move(done));
}

void Session::save_config(CommandResult done) { gcode("SAVE_CONFIG", std::move(done)); }

void Session::browse(const std::string& path) {
    if (!browsing_ || folder_.path != path) folder_ = Folder{path, false, {}, {}};
    browsing_ = true;
    fetch_folder();
}

void Session::fetch_folder() {
    JsonDocument params;
    params["path"] = folder_.path.empty() ? "gcodes" : "gcodes/" + folder_.path;
    params["extended"] = true;
    rpc_.call("server.files.get_directory", params.as<JsonVariantConst>(),
              [this, path = folder_.path](JsonVariantConst result, const RpcError* error) {
                  if (path != folder_.path) return;
                  if (error == nullptr) {
                      folder_ = parse_folder(path, result);
                      changed();
                  } else if (error->code != RpcClient::kConnectionLostCode && error->code != RpcClient::kNotSentCode &&
                             !path.empty()) {
                      browse(parent_folder(path)); // the folder is gone
                  }
              });
}

void Session::fetch_recent_files() {
    const std::uint32_t connection = connection_;
    JsonDocument params;
    params["root"] = "gcodes";
    rpc_.call("server.files.list", params.as<JsonVariantConst>(),
              [this, connection](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr || connection != connection_) return;
                  std::vector<GcodeFile> newest = newest_files(result, kRecentFiles);
                  for (GcodeFile& file : newest) {
                      for (const GcodeFile& known : recent_files_.value_or(std::vector<GcodeFile>{})) {
                          if (known.path == file.path && known.modified == file.modified) file.metadata = known.metadata;
                      }
                      fetch_recent_metadata(file);
                  }
                  recent_files_ = std::move(newest);
                  changed();
              });
}

void Session::fetch_recent_metadata(const GcodeFile& file) {
    JsonDocument params;
    params["filename"] = file.path;
    rpc_.call("server.files.metadata", params.as<JsonVariantConst>(),
              [this, path = file.path, modified = file.modified](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr || !recent_files_) return;
                  for (GcodeFile& known : *recent_files_) {
                      if (known.path == path && known.modified == modified) known.metadata = parse_metadata(result);
                  }
                  changed();
              });
}

void Session::delete_file(const std::string& path, CommandResult done) {
    JsonDocument params;
    params["path"] = "gcodes/" + path;
    command("server.files.delete_file", params, std::move(done));
}

void Session::collect_notices() {
    notices_ = state_.warnings;
    notices_.insert(notices_.end(), moonraker_warnings_.begin(), moonraker_warnings_.end());
    if (auto notice = update_notice(updates_)) notices_.push_back(std::move(*notice));
    notices_.insert(notices_.end(), announcements_.begin(), announcements_.end());
}

void Session::fetch_notices() {
    rpc_.call("server.info", [this](JsonVariantConst result, const RpcError* error) {
        if (error != nullptr) return;
        moonraker_warnings_ = parse_moonraker_warnings(result);
        collect_notices();
        changed();
    });
    fetch_announcements();
}

void Session::fetch_announcements() {
    JsonDocument params;
    params["include_dismissed"] = false;
    rpc_.call("server.announcements.list", params.as<JsonVariantConst>(),
              [this](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr) return;
                  announcements_ = parse_announcements(result["entries"]);
                  collect_notices();
                  changed();
              });
}

void Session::dismiss_notice(const std::string& id, CommandResult done) {
    JsonDocument params;
    params["entry_id"] = id;
    command("server.announcements.dismiss", params, [this, done = std::move(done)](const RpcError* error) {
        if (error == nullptr) fetch_announcements();
        if (done) done(error);
    });
}

void Session::follow_history(bool follow) {
    following_history_ = follow;
    history_rows_ = 0;
    if (follow) fetch_more_history();
}

void Session::fetch_more_history() {
    constexpr int kRows = 50;
    history_rows_ += kRows;
    fetch_history();
}

void Session::fetch_history() {
    const int asked = ++history_asked_;
    JsonDocument params;
    params["limit"] = history_rows_;
    params["order"] = "desc";
    rpc_.call("server.history.list", params.as<JsonVariantConst>(),
              [this, asked, rows = history_rows_](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr || asked != history_asked_) return;
                  JsonArrayConst jobs = result["jobs"];
                  history_.loaded = true;
                  history_.prints = parse_history(jobs);
                  history_.more = jobs.size() >= static_cast<std::size_t>(rows);
                  changed();
              });
    rpc_.call("server.history.totals", [this](JsonVariantConst result, const RpcError* error) {
        if (error != nullptr) return;
        JsonVariantConst totals = result["job_totals"];
        history_.total_prints = totals["total_jobs"] | 0;
        history_.total_time = totals["total_print_time"] | 0.0;
        history_.total_filament = totals["total_filament_used"] | 0.0;
        changed();
    });
}

void Session::remove_past_print(const std::string& id, CommandResult done) {
    JsonDocument params;
    params["uid"] = id;
    command("server.history.delete_job", params, [this, id, done = std::move(done)](const RpcError* error) {
        if (error == nullptr) {
            if (has_open_result() && finished_job(state_)->id == id) close_result();
            if (following_history_) fetch_history();
        }
        if (done) done(error);
    });
}

void Session::fetch_spoolman() {
    // A Moonraker without Spoolman answers with an error.
    rpc_.call("server.spoolman.status", [this](JsonVariantConst result, const RpcError* error) {
        state_.spoolman = error == nullptr && (result["spoolman_connected"] | false);
        JsonVariantConst id = result["spool_id"];
        fetch_active_spool(state_.spoolman && id.is<int>() ? std::optional<int>(id.as<int>()) : std::nullopt);
    });
}

void Session::fetch_active_spool(std::optional<int> id) {
    if (!id) {
        state_.spool.reset();
        changed();
        return;
    }
    JsonDocument params;
    params["request_method"] = "GET";
    params["path"] = "/v1/spool/" + std::to_string(*id);
    params["use_v2_response"] = true;
    rpc_.call("server.spoolman.proxy", params.as<JsonVariantConst>(),
              [this](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr) return;
                  state_.spool = parse_spool(result["response"]);
                  changed();
              });
}

void Session::fetch_spools() {
    JsonDocument params;
    params["request_method"] = "GET";
    params["path"] = "/v1/spool";
    params["query"] = "archived=false";
    params["use_v2_response"] = true;
    rpc_.call("server.spoolman.proxy", params.as<JsonVariantConst>(),
              [this](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr) return;
                  spools_.clear();
                  for (JsonObjectConst entry : result["response"].as<JsonArrayConst>()) {
                      if (auto spool = parse_spool(entry)) spools_.push_back(std::move(*spool));
                  }
                  changed();
              });
}

void Session::set_spool(std::optional<int> id, CommandResult done) {
    JsonDocument params;
    params.to<JsonObject>();
    if (id) params["spool_id"] = *id;
    command("server.spoolman.post_spool_id", params, std::move(done));
}

void Session::apply_updates(JsonVariantConst status) {
    if (!status["version_info"].is<JsonObjectConst>()) return;
    updates_.sources = parse_update_sources(status["version_info"]);
    updates_.loaded = true;
    collect_notices();
    // An update of its own may still wait for its turn, when Moonraker is not busy yet.
    if (!update_in_flight_) {
        updates_.installing = status["busy"] | false;
        if (!updates_.installing) updates_.installing_id.clear();
    }
    changed();
}

void Session::fetch_updates(bool check_mountainvue) {
    read_updates([this, check_mountainvue] {
        if (check_mountainvue) check_updates(true);
    });
}

void Session::check_screen_update(double now) {
    screen_check_ = ScreenCheck{now, false};
    save_screen_check();
    read_updates([this] {
        if (!can_check_updates(state_) || updates_.installing || updates_.checking == kScreenSource ||
            updates_.find(kScreenSource) == nullptr) {
            return;
        }
        std::vector<std::string>& queue = updates_.queue;
        queue.erase(std::remove(queue.begin(), queue.end(), kScreenSource), queue.end());
        queue.insert(queue.begin(), kScreenSource);
        changed();
        check_next_source();
    });
}

void Session::read_updates(std::function<void()> then) {
    rpc_.call("machine.update.status", [this, then = std::move(then)](JsonVariantConst result, const RpcError* error) {
        if (error != nullptr) {
            // A Moonraker without the update manager does not know the method.
            updates_.loaded |= error->code != RpcClient::kConnectionLostCode && error->code != RpcClient::kNotSentCode;
            return changed();
        }
        apply_updates(result);
        then();
    });
}

void Session::check_updates(bool mountainvue) {
    if (!can_check_updates(state_) || updates_.installing) return;
    std::vector<std::string> wanted;
    std::vector<std::string> last;
    for (const UpdateSource& source : updates_.sources) {
        if (source.mountainvue != mountainvue || source.id == updates_.checking || updates_.is_waiting(source.id)) continue;
        // The packages take the longest.
        (source.system ? last : wanted).push_back(source.id);
    }
    wanted.insert(wanted.end(), last.begin(), last.end());
    updates_.queue.insert(mountainvue ? updates_.queue.begin() : updates_.queue.end(), wanted.begin(), wanted.end());
    changed();
    check_next_source();
}

void Session::check_next_source() {
    if (!updates_.checking.empty() || updates_.queue.empty()) return;
    const std::string id = updates_.queue.front();
    updates_.queue.erase(updates_.queue.begin());
    updates_.checking = id;
    JsonDocument params;
    params["name"] = id;
    rpc_.call("machine.update.refresh", params.as<JsonVariantConst>(),
              [this, id](JsonVariantConst result, const RpcError* error) {
                  // Printing or updating: every other source would be refused as well.
                  constexpr int kBusy = 503;
                  updates_.checking.clear();
                  updates_.checked[id] = error == nullptr;
                  if (id == kScreenSource && error == nullptr && screen_check_ && !screen_check_->succeeded) {
                      screen_check_->succeeded = true;
                      save_screen_check();
                  }
                  if (error == nullptr) {
                      apply_updates(result);
                  } else if (error->code == kBusy || error->code == RpcClient::kConnectionLostCode ||
                             error->code == RpcClient::kNotSentCode) {
                      updates_.queue.clear();
                  }
                  changed();
                  check_next_source();
              });
}

void Session::install_update(const std::string& id, CommandResult done) {
    if (!can_install_updates(state_) || updates_.installing) {
        if (done) done(nullptr);
        return;
    }
    updates_.queue.clear();
    updates_.installing = update_in_flight_ = true;
    updates_.installing_id = id;
    updates_.output.clear();
    const auto finished = [this, id, done = std::move(done)](const RpcError* error) {
        update_in_flight_ = false;
        updates_.installing = false;
        updates_.installing_id.clear();
        // Moonraker restarts at the end of its own update.
        const bool restarted = id == "moonraker" && error != nullptr && error->code == RpcClient::kConnectionLostCode;
        if (!restarted) fetch_updates(false);
        if (done) done(restarted ? nullptr : error);
    };
    JsonDocument params;
    params["name"] = id;
    command("machine.update.upgrade", params, [this, id, params, finished](const RpcError* error) {
        constexpr int kMethodNotFound = -32601;
        if (error == nullptr || error->code != kMethodNotFound) return finished(error);
        // An older Moonraker, which is likely to be what needs the update.
        if (id == "system" || id == "klipper" || id == "moonraker") {
            command(("machine.update." + id).c_str(), finished);
        } else {
            command("machine.update.client", params, finished);
        }
    });
}

void Session::fetch_host() {
    rpc_.call("machine.system_info", [this](JsonVariantConst result, const RpcError* error) {
        if (error != nullptr) return;
        apply_system_info(host_, result["system_info"]);
        changed();
    });
    JsonDocument params;
    params["path"] = "gcodes";
    rpc_.call("server.files.get_directory", params.as<JsonVariantConst>(),
              [this](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr) return;
                  host_.disk_free = result["disk_usage"]["free"] | 0.0;
                  host_.disk_total = result["disk_usage"]["total"] | 0.0;
                  changed();
              });
    fetch_host_stats();
}

void Session::fetch_host_stats() {
    if (host_asked_) return;
    host_asked_ = true;
    rpc_.call("machine.proc_stats", [this](JsonVariantConst result, const RpcError* error) {
        host_asked_ = false;
        if (error != nullptr) return;
        apply_host_stats(host_, result);
        changed();
    });
}

void Session::fetch_power_devices() {
    const std::uint32_t connection = connection_;
    // A Moonraker without any answers with an error.
    rpc_.call("machine.device_power.devices", [this, connection](JsonVariantConst result, const RpcError*) {
        if (connection != connection_) return;
        power_devices_.clear();
        for (JsonVariantConst device : result["devices"].as<JsonArrayConst>()) apply_power_device(device);
        changed();
    });
}

void Session::apply_power_device(JsonVariantConst device) {
    auto parsed = parse_power_device(device);
    if (!parsed) return;
    const auto known = std::find_if(power_devices_.begin(), power_devices_.end(),
                                    [&](const PowerDevice& d) { return d.id == parsed->id; });
    if (known == power_devices_.end()) {
        power_devices_.push_back(std::move(*parsed));
    } else {
        *known = std::move(*parsed);
    }
}

void Session::set_power(const std::string& id, bool on, CommandResult done) {
    const auto device = std::find_if(power_devices_.begin(), power_devices_.end(),
                                     [&](const PowerDevice& d) { return d.id == id; });
    if (device == power_devices_.end() || !can_switch(state_, availability_ == Availability::Ready, *device)) {
        if (done) done(nullptr);
        return;
    }
    JsonDocument params;
    params["device"] = id;
    params["action"] = on ? "on" : "off";
    command("machine.device_power.post_device", params, std::move(done));
}

void Session::follow_console(bool follow) {
    following_console_ = follow;
    if (follow) fetch_console();
}

void Session::fetch_console() {
    const std::uint32_t connection = connection_;
    JsonDocument params;
    params["count"] = ConsoleLog::kLines;
    rpc_.call("server.gcode_store", params.as<JsonVariantConst>(),
              [this, connection](JsonVariantConst result, const RpcError* error) {
                  if (error != nullptr || connection != connection_) return;
                  console_.load(result["gcode_store"]);
                  changed();
              });
}

void Session::send_gcode(const std::string& line, CommandResult done) {
    if (!can_send_gcode(state_) || updates_.installing) {
        if (done) done(nullptr);
        return;
    }
    console_.add_command(line, static_cast<double>(std::time(nullptr)));
    JsonDocument params;
    params["script"] = line;
    command("printer.gcode.script", params, std::move(done));
}

void Session::restart(Restart restart, CommandResult done) {
    if (!can_restart(state_, restart) || updates_.installing) {
        if (done) done(nullptr);
        return;
    }
    const auto service = [&](const std::string& name) {
        JsonDocument params;
        params["service"] = name;
        command("machine.services.restart", params, std::move(done));
    };
    switch (restart) {
    case Restart::Klipper: return restart_klipper(std::move(done));
    case Restart::Firmware: return firmware_restart(std::move(done));
    case Restart::Moonraker: return service("moonraker");
    case Restart::Screen: return service(ClientIdentity{}.name);
    case Restart::Host: return command("machine.reboot", std::move(done));
    case Restart::ShutDown: return command("machine.shutdown", std::move(done));
    }
}

} // namespace alabaster_screen
