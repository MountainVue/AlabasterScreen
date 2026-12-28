#include "controller.hpp"

#include "alabaster_screen/quick_controls.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <iterator>
#include <utility>

namespace alabaster_screen::app {

namespace {

constexpr std::time_t kNoticeSeconds = 8;
constexpr std::time_t kRefreshSeconds = 3;
constexpr std::time_t kSettleSeconds = 3;
/** GitHub limits how often it answers an address. */
constexpr std::time_t kUpdateCheckSeconds = 300;
constexpr int kDaySeconds = 24 * 60 * 60;
/** Right after the computer has started there may be no network yet. */
constexpr int kFirstCheckSeconds = 300;
constexpr std::time_t kInstallPollSeconds = 30;
constexpr std::time_t kHostPollSeconds = 2;
constexpr std::time_t kNetworkPollSeconds = 5;

template <typename T>
bool is_ready(const std::future<T>& answer) {
    return answer.valid() && answer.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

std::string local_time(std::time_t time, const char* pattern) {
    std::tm parts{};
    localtime_r(&time, &parts);
    char text[32];
    return std::string(text, std::strftime(text, sizeof text, pattern, &parts));
}

std::string dial_key(ui::Dial dial) { return "dial " + std::to_string(static_cast<int>(dial)); }

const char* date_format(const Strings& strings) { return std::string(strings.code()) == "nb" ? "%d.%m.%Y" : "%Y-%m-%d"; }

/** The `place`th of the names in `list`, which commas separate. */
std::string name_at(const std::string& list, int place) {
    std::size_t start = 0;
    while (place-- > 0) start = list.find(',', start) + 1;
    return list.substr(start, list.find(',', start) - start);
}

std::string long_date(const Strings& strings, std::time_t time) {
    std::tm parts{};
    localtime_r(&time, &parts);
    return format(strings(Text::LongDate), {{"weekday", name_at(strings(Text::Weekdays), parts.tm_wday)},
                                            {"day", std::to_string(parts.tm_mday)},
                                            {"month", name_at(strings(Text::Months), parts.tm_mon)}});
}

bool same_day(std::time_t a, std::time_t b) { return local_time(a, "%F") == local_time(b, "%F"); }

/** What must not begin while an update may restart Klipper. */
bool waits_for_update(ui::Action action) {
    using ui::Action;
    switch (action) {
    case Action::ConfirmStart:
    case Action::ConfirmRepeatPastPrint:
    case Action::PrintFile:
    case Action::MeasureScrews:
    case Action::StartScrews:
    case Action::ConfirmMeasureShaper:
    case Action::ChooseShaper:
    case Action::TurnShaperFrequency:
    case Action::Jog:
    case Action::HomeAxes:
    case Action::MotorsOff:
    case Action::LoadFilament:
    case Action::UnloadFilament:
    case Action::Extrude:
    case Action::Retract:
    case Action::ConfirmRunMacro:
    case Action::CalibrateMesh:
    case Action::LoadMesh:
    case Action::StartZCalibration:
    case Action::ConfirmRestart:
    case Action::ConfirmPowerOff:
    case Action::SendGcode:
    case Action::SaveConfig: return true;
    default: return false;
    }
}

} // namespace

Controller::Controller(Session& session, const PrinterEntry& printer, std::vector<Preset> presets,
                       const Strings& strings, ui::Profile& profile, Fetch fetch, Snapshot snapshot,
                       Settings settings, NetworkAccess network)
    : session_(session), printer_(printer), presets_(std::move(presets)), strings_(strings), profile_(profile),
      fetch_(std::move(fetch)), snapshot_(std::move(snapshot)), settings_(std::move(settings)),
      network_access_(std::move(network)) {
    session_.set_change_handler([this] { dirty_ = true; });
}

void Controller::on_action(ui::Action action, int argument) {
    dirty_ = true;
    touched();
    const ui::Page from = ui::page_under_clock(navigation_);
    if (!change_setting(action, argument) && !open(action, argument) && !ui::navigate(navigation_, action, argument)) {
        command(action, argument);
    }
    entered(from);
}

bool Controller::open(ui::Action action, int argument) {
    const auto place = static_cast<std::size_t>(argument);
    switch (action) {
    case ui::Action::OpenFile: {
        const auto files = sorted_files(session_.folder(), navigation_.choices.file_order);
        if (place < files.size()) {
            navigation_.choices.file = files[place]->path;
            navigation_.choices.file_from_home = false;
            ui::open_page(navigation_, ui::Page::FileDetails);
        }
        return true;
    }
    case ui::Action::OpenRecentFile: {
        const auto& files = session_.recent_files();
        if (!files || place >= files->size()) return true;
        navigation_.choices.file = (*files)[place].path;
        navigation_.choices.file_from_home = true;
        ui::open_page(navigation_, ui::Page::FileDetails);
        // Its folder says when the file is gone; a newer file only pushes it off Home.
        session_.browse(parent_folder(navigation_.choices.file));
        return true;
    }
    case ui::Action::OpenFolder: {
        const Folder& folder = session_.folder();
        if (argument < 0) {
            session_.browse(parent_folder(folder.path));
        } else if (place < folder.folders.size()) {
            session_.browse((folder.path.empty() ? "" : folder.path + "/") + folder.folders[place]);
        }
        navigation_.choices.file_rows = ui::kFileRows;
        if (navigation_.page == ui::Page::Folders) ui::go_back(navigation_);
        return true;
    }
    case ui::Action::RunMacro:
        if (place < session_.state().macros.size()) {
            navigation_.choices.macro = session_.state().macros[place].name;
            navigation_.overlay = ui::Overlay::ConfirmRunMacro;
        }
        return true;
    case ui::Action::AskUpdate:
        if (place < session_.updates().sources.size()) {
            navigation_.choices.update = session_.updates().sources[place].id;
            navigation_.overlay = ui::Overlay::ConfirmUpdate;
        }
        return true;
    case ui::Action::TogglePower: {
        const auto& devices = session_.power_devices();
        if (place >= devices.size() || devices[place].status != PowerStatus::On) return false;
        navigation_.choices.power_device = devices[place].id;
        navigation_.overlay = ui::Overlay::ConfirmPowerOff;
        return true;
    }
    case ui::Action::OpenNotice:
        if (place < session_.notices().size()) {
            if (session_.notices()[place].kind == Notice::Kind::Update) {
                ui::open_page(navigation_, ui::Page::Updates);
                return true;
            }
            navigation_.choices.notice = session_.notices()[place].id;
            ui::open_page(navigation_, ui::Page::NoticeDetails);
        }
        return true;
    case ui::Action::OpenPastPrint:
        if (place < session_.history().prints.size()) {
            navigation_.choices.past_print = session_.history().prints[place].id;
            ui::open_page(navigation_, ui::Page::PastPrint);
        }
        return true;
    case ui::Action::ShowMoreHistory: session_.fetch_more_history(); return true;
    case ui::Action::ReuseGcode:
        if (const ConsoleLine* line = session_.console().find(argument)) {
            navigation_.typing = ui::Typing{ui::Typing::Purpose::Gcode, line->text};
        }
        return true;
    case ui::Action::SearchNetworks: read_network(true); return true;
    case ui::Action::ChooseNetwork: {
        const auto& wifi = network_.network.wifi;
        if (place >= wifi.size() || wifi[place].security == WifiSecurity::Unsupported || joining_.valid()) return true;
        navigation_.choices.network = wifi[place].ssid;
        if (!wifi[place].saved.empty()) {
            navigation_.overlay = ui::Overlay::SavedNetwork;
        } else if (wifi[place].security == WifiSecurity::Password) {
            navigation_.typing = ui::Typing{ui::Typing::Purpose::WifiPassword, {}, ui::KeySet::Lower};
        } else {
            navigation_.overlay = ui::Overlay::ConfirmJoin;
        }
        return true;
    }
    case ui::Action::JoinNetwork: join_network(); return true;
    case ui::Action::ForgetNetwork:
        navigation_.overlay = ui::Overlay::None;
        forget_network();
        return true;
    default: return false;
    }
}

bool Controller::change_setting(ui::Action action, int argument) {
    bool saved = true;
    const auto place = static_cast<std::size_t>(argument);
    const auto save_graph = [&](const char* key, const std::string& value, const GraphOptions& changed) {
        saved = settings_.save([&](const std::string& text) { return with_graph_option(text, key, value); });
        if (saved) settings_.graph = changed;
    };
    GraphOptions graph = settings_.graph;
    switch (action) {
    case ui::Action::ChooseLanguage: {
        const auto all = languages();
        navigation_.overlay = ui::Overlay::None;
        if (static_cast<std::size_t>(argument) >= all.size()) return true;
        const std::string code = all[static_cast<std::size_t>(argument)].code();
        saved = settings_.save([&](const std::string& text) { return with_main_option(text, "language", code); });
        if (saved) settings_.use_language(code);
        break;
    }
    case ui::Action::ChooseRotation: {
        if (place >= ui::kRotations.size() || !settings_.can_rotate(ui::kRotations[place])) return true;
        const int rotation = ui::kRotations[place];
        saved = settings_.save(
            [&](const std::string& text) { return with_main_option(text, "rotation", std::to_string(rotation)); });
        if (!saved) break;
        settings_.rotation = rotation;
        settings_.rotate(rotation);
        break;
    }
    case ui::Action::ToggleStartupAnimation: {
        const bool enabled = !settings_.startup_animation;
        saved = settings_.save([&](const std::string& text) {
            return with_main_option(text, "startup_animation", enabled ? "true" : "false");
        });
        if (saved) settings_.startup_animation = enabled;
        break;
    }
    case ui::Action::ChooseHomeView: {
        navigation_.overlay = ui::Overlay::None;
        if (place > static_cast<std::size_t>(HomeView::RecentFiles)) return true;
        const auto view = static_cast<HomeView>(argument);
        saved = settings_.save([&](const std::string& text) {
            return with_main_option(text, "home_view", home_view_name(view));
        });
        if (saved) settings_.home_view = view;
        break;
    }
    case ui::Action::ToggleQuickControl: {
        const std::vector<QuickControl> all =
            quick_controls(session_.state(), session_.power_devices(), session_.camera().has_value());
        const std::vector<QuickControl> shown = shown_quick_controls(all, settings_.quick_controls);
        if (place >= all.size()) return true;
        std::vector<std::string> ids;
        if (settings_.quick_controls) {
            ids = *settings_.quick_controls;
        } else {
            for (const QuickControl& control : shown) ids.push_back(control.id);
        }
        const auto chosen = std::find(ids.begin(), ids.end(), all[place].id);
        if (chosen != ids.end()) {
            ids.erase(chosen);
        } else if (shown.size() < kMaxQuickControls) {
            ids.push_back(all[place].id);
        } else {
            return true;
        }
        saved = settings_.save([&](const std::string& text) {
            return with_main_option(text, "quick_controls", join_names(ids));
        });
        if (saved) settings_.quick_controls = ids;
        break;
    }
    case ui::Action::ToggleConfirmTemperature: {
        const bool enabled = !settings_.confirm_temperature;
        saved = settings_.save([&](const std::string& text) {
            return with_main_option(text, "confirm_temperature", enabled ? "true" : "false");
        });
        if (saved) settings_.confirm_temperature = enabled;
        break;
    }
    case ui::Action::ChooseClockMinutes: {
        if (place >= ui::kClockMinutes.size()) return true;
        const int minutes = ui::kClockMinutes[place];
        saved = settings_.save([&](const std::string& text) {
            return with_main_option(text, "clock_after", std::to_string(minutes));
        });
        if (saved) settings_.clock_minutes = minutes;
        break;
    }
    case ui::Action::ChooseUpdateCheckDays: {
        if (place >= ui::kUpdateCheckDays.size()) return true;
        const int hours = ui::kUpdateCheckDays[place];
        saved = settings_.save([&](const std::string& text) {
            return with_main_option(text, "update_check_days", std::to_string(hours));
        });
        if (saved) settings_.update_check_days = hours;
        break;
    }
    case ui::Action::ChooseUpdateInstallMinutes: {
        if (place >= ui::kUpdateInstallMinutes.size()) return true;
        const int minutes = ui::kUpdateInstallMinutes[place];
        saved = settings_.save([&](const std::string& text) {
            return with_main_option(text, "update_install_after", std::to_string(minutes));
        });
        if (saved) settings_.update_install_minutes = minutes;
        break;
    }
    case ui::Action::ToggleInvertZ: {
        const bool invert = !settings_.invert_z;
        saved = settings_.save(
            [&](const std::string& text) { return with_main_option(text, "invert_z", invert ? "true" : "false"); });
        if (saved) settings_.invert_z = invert;
        break;
    }
    case ui::Action::ChooseMeshView: {
        const bool in_3d = argument == 1;
        if (in_3d == settings_.mesh_3d) return true;
        // Unlike the others it changes even when it cannot be saved: it is also how the mesh is looked at.
        settings_.mesh_3d = in_3d;
        saved = settings_.save(
            [&](const std::string& text) { return with_main_option(text, "mesh_view", in_3d ? "3d" : "2d"); });
        break;
    }
    case ui::Action::SetPresetTarget: {
        const auto keypad = std::exchange(navigation_.keypad, std::nullopt);
        if (!keypad || !keypad->preset || *keypad->preset >= presets_.size()) return true;
        std::vector<Preset> changed = presets_;
        Preset& preset = changed[*keypad->preset];
        (keypad->heater == ui::HeaterId::Bed ? preset.bed : preset.extruder) =
            argument < 0 ? std::nullopt : std::optional(argument);
        saved = settings_.save([&](const std::string& text) { return with_preset(text, changed, *keypad->preset); });
        if (saved) presets_ = std::move(changed);
        if (saved && keypad->adding && keypad->heater == ui::HeaterId::Extruder) {
            navigation_.keypad = ui::Keypad{ui::HeaterId::Bed, {}, keypad->preset, true};
        }
        break;
    }
    case ui::Action::SavePreset: {
        if (!navigation_.preset_name || !can_name_preset(presets_, *navigation_.preset_name)) return true;
        std::vector<Preset> changed;
        saved = settings_.save([&](const std::string& text) {
            const std::string next = with_new_preset(text, *navigation_.preset_name);
            changed = parse_config(next).presets;
            return next;
        });
        if (!saved) break;
        presets_ = std::move(changed);
        navigation_.preset_name.reset();
        navigation_.keypad = ui::Keypad{ui::HeaterId::Extruder, {}, presets_.size() - 1, true};
        break;
    }
    case ui::Action::ConfirmDeletePreset: {
        const std::size_t deleted = navigation_.choices.preset;
        navigation_.overlay = ui::Overlay::None;
        if (deleted >= presets_.size() || !can_delete_preset(presets_)) return true;
        saved = settings_.save([&](const std::string& text) { return without_preset(text, presets_, deleted); });
        if (saved) presets_.erase(presets_.begin() + static_cast<std::ptrdiff_t>(deleted));
        break;
    }
    case ui::Action::ChooseGraphMinutes:
        if (place >= kGraphMinutes.size()) return true;
        graph.minutes = kGraphMinutes[place];
        save_graph("minutes", std::to_string(graph.minutes), graph);
        break;
    case ui::Action::ChooseGraphMaximum:
        if (place >= kGraphMaximums.size()) return true;
        graph.maximum = kGraphMaximums[place];
        save_graph("maximum", graph.maximum == 0 ? "auto" : std::to_string(graph.maximum), graph);
        break;
    case ui::Action::ToggleGraphPower:
        graph.power = !graph.power;
        save_graph("power", graph.power ? "true" : "false", graph);
        break;
    case ui::Action::ToggleGraphLine: {
        const PrinterState& state = session_.state();
        const std::vector<std::string> objects = temperature_objects(state);
        if (place >= objects.size()) return true;
        if (!graph.show) {
            graph.show.emplace();
            for (const std::string& object : objects) {
                if (is_drawn(state, std::nullopt, object)) graph.show->push_back(object);
            }
        }
        const auto drawn = std::find(graph.show->begin(), graph.show->end(), objects[place]);
        if (drawn == graph.show->end()) {
            graph.show->push_back(objects[place]);
        } else {
            graph.show->erase(drawn);
        }
        save_graph("show", join_names(*graph.show), graph);
        break;
    }
    default: return false;
    }
    if (!saved) show_notice(strings_(Text::CouldNotSave));
    return true;
}

void Controller::entered(ui::Page from) {
    const ui::Page page = ui::page_under_clock(navigation_);
    if (page == from) return;
    if (page == ui::Page::Files && ui::parent(from) != ui::Page::Files) {
        // The folder of a file opened from Home is not one the user went to.
        session_.browse(navigation_.choices.file_from_home ? "" : session_.folder().path);
        navigation_.choices.file_from_home = false;
    }
    if (page == ui::Page::Filament || page == ui::Page::FileDetails) session_.fetch_spoolman();
    if (page == ui::Page::Spools) session_.fetch_spools();
    if (page == ui::Page::Updates) {
        const bool due = can_check_updates(session_.state()) &&
                         (!updates_checked_ || now_ - *updates_checked_ >= kUpdateCheckSeconds);
        if (due) updates_checked_ = now_;
        session_.fetch_updates(due);
    }
    if (page == ui::Page::System) session_.fetch_host();
    if (page == ui::Page::Console || from == ui::Page::Console) session_.follow_console(page == ui::Page::Console);
    if (page == ui::Page::InputShaper && from != ui::Page::ShaperAxis) session_.fetch_shaper();
    if (page == ui::Page::Notices && from != ui::Page::NoticeDetails) session_.fetch_notices();
    const auto shows_history = [](ui::Page p) { return p == ui::Page::History || p == ui::Page::PastPrint; };
    if (shows_history(page) != shows_history(from)) session_.follow_history(shows_history(page));
    if (page == ui::Page::Network) {
        read_network(false);
        search_next_ = true;
    }
}

void Controller::show_page(ui::Page page) {
    const ui::Page from = ui::page_under_clock(navigation_);
    ui::navigate(navigation_, ui::Action::ShowPage, static_cast<int>(page));
    entered(from);
    dirty_ = true;
}

bool Controller::may_show_clock() const {
    const PrinterState& state = session_.state();
    return session_.availability() == Availability::Ready && state.job != JobState::Unknown && !has_active_job(state) &&
           !is_calibrating(state) && !session_.updates().installing && pending_.empty();
}

void Controller::keep_up_to_date() {
    const PrinterState& state = session_.state();
    unused_seconds_ = may_show_clock() && can_install_unattended(state) ? unused_seconds_ + 1 : 0;
    ++seconds_running_;
    if (seconds_since_check_) ++*seconds_since_check_;
    if (seconds_since_install_) ++*seconds_since_install_;

    const Availability availability = session_.availability();
    const bool reached =
        availability != Availability::MoonrakerConnecting && availability != Availability::MoonrakerReconnecting;
    if (settings_.update_check_days == 0 || !reached || session_.updates().installing) return;

    if (can_check_updates(state) && update_check_is_due()) {
        seconds_since_check_ = 0;
        session_.check_screen_update(static_cast<double>(now_));
        return;
    }

    const int unused = settings_.update_install_minutes * 60;
    if (unused == 0 || unused_seconds_ < unused || seconds_since_install_.value_or(kDaySeconds) < kDaySeconds ||
        screen_update(session_.updates()) == nullptr) {
        return;
    }
    seconds_since_install_ = 0;
    session_.install_update(kScreenSource, track(ui::Action::ConfirmUpdate));
}

/** Never twice in a day, whatever fails or restarts. */
bool Controller::update_check_is_due() const {
    const std::optional<ScreenCheck>& last = session_.screen_check();
    if (!last || seconds_running_ < kFirstCheckSeconds) return false;
    const int wait = last->succeeded ? settings_.update_check_days * kDaySeconds : kDaySeconds;
    // The wall clock may be wrong until the computer gets the time, so it only counts across a restart.
    if (seconds_since_check_) return *seconds_since_check_ >= wait;
    return static_cast<double>(now_) - last->time >= wait || seconds_running_ >= wait;
}

bool Controller::is_pending(ui::Action action) const {
    return std::any_of(pending_.begin(), pending_.end(), [&](const ui::Command& c) { return c.action == action; });
}

void Controller::show_notice(std::string text) {
    notice_ = std::move(text);
    notice_until_ = now_ + kNoticeSeconds;
}

void Controller::report(ui::Action action, const RpcError& error) {
    // A restart or an emergency stop takes the connection down with it.
    const bool lost = error.code == RpcClient::kConnectionLostCode || error.code == RpcClient::kNotSentCode;
    const bool expected = action == ui::Action::ConfirmEmergencyStop || action == ui::Action::FirmwareRestart ||
                          action == ui::Action::RestartKlipper || action == ui::Action::SaveConfig ||
                          action == ui::Action::ConfirmRestart;
    std::cerr << "command failed: " << error.message << "\n";
    // Moonraker's answer to a script whose own last line restarted Klipper.
    constexpr int kKlippyDisconnected = 503;
    if (action == ui::Action::SaveConfig && error.code == kKlippyDisconnected) return;
    if (expected && error.code == RpcClient::kConnectionLostCode) return;
    // The console shows Klipper's own answer.
    if (action == ui::Action::SendGcode && !lost && navigation_.page == ui::Page::Console) return;
    show_notice(lost ? strings_(Text::CommandLost) : error.message.substr(0, error.message.find('\n')));
}

CommandResult Controller::track(ui::Action action, int argument) {
    const ui::Command tracked{action, argument};
    pending_.push_back(tracked);
    return [this, tracked](const RpcError* error) {
        const auto found = std::find(pending_.begin(), pending_.end(), tracked);
        if (found != pending_.end()) pending_.erase(found);
        dirty_ = true;
        if (error != nullptr) {
            report(tracked.action, *error);
        } else if (tracked.action == ui::Action::KeepZOffset) {
            show_notice(strings_(Text::ZOffsetKept));
        }
    };
}

void Controller::turn(const std::string& key, Turn next) {
    Turn& turn = turns_[key];
    next.in_flight = turn.in_flight;
    turn = std::move(next);
    if (!turn.in_flight) send_turn(key);
}

void Controller::send_turn(const std::string& key) {
    Turn& turn = turns_[key];
    turn.in_flight = true;
    const double sent = turn.wanted;
    const auto send = turn.send;
    send(sent, [this, key, sent](const RpcError* error) {
        const auto found = turns_.find(key);
        if (found == turns_.end()) return;
        dirty_ = true;
        if (error != nullptr) {
            turns_.erase(found);
            report(ui::Action::TurnDial, *error);
        } else if (found->second.wanted != sent) {
            send_turn(key);
        } else {
            found->second.in_flight = false;
            found->second.settled_by = now_ + kSettleSeconds;
        }
    });
}

/** Klipper reports a fan or a pin once the move it belongs to has run, a little after its answer. */
void Controller::drop_settled_turns() {
    for (auto it = turns_.begin(); it != turns_.end();) {
        const Turn& turn = it->second;
        const double tolerance = it->first == dial_key(ui::Dial::ZOffset) ? 0.0004 : 0.004;
        const bool settled = !turn.in_flight && (now_ >= turn.settled_by ||
                                                 std::abs(turn.reported() - turn.wanted) < tolerance);
        it = settled ? turns_.erase(it) : std::next(it);
        dirty_ |= settled;
    }
}

const GcodeFile* Controller::chosen_file() const {
    const GcodeFile* file = find_file(session_.folder(), navigation_.choices.file);
    if (file != nullptr || !session_.recent_files() || session_.folder().loaded) return file;
    return find_file(*session_.recent_files(), navigation_.choices.file);
}

void Controller::command(ui::Action action, int argument) {
    using ui::Action;
    const PrinterState& state = session_.state();
    const bool active = has_active_job(state);
    const auto place = static_cast<std::size_t>(argument);
    const bool testing = state.z_calibration.active;
    const bool in_round = state.screw_round && state.screw_round->active;
    const bool calibrating = is_calibrating(state) || is_pending(Action::StartZCalibration) ||
                             is_pending(Action::MeasureScrews) || is_pending(Action::StartScrews) ||
                             is_pending(Action::ConfirmMeasureShaper);
    const bool ending = is_pending(Action::AcceptZ) || is_pending(Action::AbortZ);
    const bool moving = std::any_of(pending_.begin(), pending_.end(), [](const ui::Command& c) {
        return c.action == Action::Jog || c.action == Action::HomeAxes || c.action == Action::MotorsOff ||
               c.action == Action::CalibrateMesh || c.action == Action::RunMacro || c.action == Action::SendGcode ||
               c.action == Action::LoadFilament || c.action == Action::UnloadFilament || c.action == Action::AcceptZ ||
               c.action == Action::AbortZ || c.action == Action::SaveConfig || c.action == Action::AcceptScrew ||
               c.action == Action::AdjustedScrew || c.action == Action::AbortScrews;
    });
    const bool starting = is_pending(Action::ConfirmStart) || is_pending(Action::ConfirmRepeatPastPrint) ||
                          is_pending(Action::PrintFile) ||
                          is_pending(Action::Extrude) || is_pending(Action::Retract);
    const bool idle = !active && !calibrating && !moving && !starting;
    // The screen draws these rules too. They are checked again here because a tap must never outrun them.
    if (session_.updates().installing && waits_for_update(action)) {
        show_notice(strings_(Text::WaitForUpdate));
        return;
    }
    switch (action) {
    case Action::Pause: session_.pause(track(action)); break;
    case Action::Resume:
        if (!calibrating) session_.resume(track(action));
        break;
    case Action::ConfirmStart:
        if (const auto job = finished_job(state); job && !active && !calibrating) session_.start(job->filename, track(action));
        break;
    case Action::CloseResult: session_.close_result(); break;
    case Action::ConfirmCancel: session_.cancel(track(action)); break;
    case Action::ConfirmRepeatPastPrint: {
        const PastPrint* print = session_.history().find(navigation_.choices.past_print);
        if (print != nullptr && print->file_exists && !active && !calibrating) {
            session_.start(print->filename, track(action));
        }
        break;
    }
    case Action::ConfirmRemovePastPrint:
        session_.remove_past_print(navigation_.choices.past_print, track(action));
        break;
    case Action::DismissNotice: session_.dismiss_notice(navigation_.choices.notice, track(action)); break;
    case Action::Preset:
    case Action::Cooldown:
    case Action::SetExtruderTarget:
    case Action::SetBedTarget: change_targets({action, argument}, false); break;
    case Action::ConfirmTargets: change_targets(navigation_.choices.heating, true); break;
    case Action::FirmwareRestart: session_.firmware_restart(track(action)); break;
    case Action::RestartKlipper: session_.restart_klipper(track(action)); break;
    case Action::ConfirmEmergencyStop: session_.emergency_stop(track(action)); break;

    case Action::Jog: {
        const auto axis = static_cast<Axis>(argument / 2);
        if (is_pending(Action::Jog) || calibrating || !can_jog(state, axis)) break;
        session_.jog(axis, ui::kJogSteps[navigation_.choices.jog_step], argument % 2 == 1, track(action));
        break;
    }
    case Action::HomeAxes: {
        if (active || calibrating) break;
        const auto axes = static_cast<ui::HomeAxes>(argument);
        session_.home(axes == ui::HomeAxes::XY ? "XY" : axes == ui::HomeAxes::Z ? "Z" : "", track(action, argument));
        break;
    }
    case Action::MotorsOff:
        if (!active && !calibrating) session_.motors_off(track(action));
        break;

    case Action::LoadFilament:
        if (!calibrating && can_extrude(state) && !state.load_macro.empty()) session_.run_macro(state.load_macro, track(action));
        break;
    case Action::UnloadFilament:
        if (!calibrating && can_extrude(state) && !state.unload_macro.empty()) session_.run_macro(state.unload_macro, track(action));
        break;
    case Action::Extrude:
    case Action::Retract: {
        if (is_pending(Action::Extrude) || is_pending(Action::Retract) || calibrating || !can_extrude(state)) break;
        const int length = ui::kExtrudeLengths[navigation_.choices.extrude_length];
        session_.extrude(action == Action::Extrude ? length : -length, track(action));
        break;
    }
    case Action::ChooseSpool:
        if (argument < 0) {
            session_.set_spool(std::nullopt, track(action, argument));
        } else if (place < session_.spools().size()) {
            session_.set_spool(session_.spools()[place].id, track(action, argument));
        }
        break;

    case Action::TurnDial: {
        const auto dial = static_cast<ui::Dial>(argument / 2);
        if (dial == ui::Dial::ZOffset && (!state.motion.homed[2] || calibrating)) break;
        const std::string key = dial_key(dial);
        const auto turned = turns_.find(key);
        const double value = turned != turns_.end() ? turned->second.wanted : dial_value(state, dial);
        Turn next;
        next.wanted = ui::turn_dial(dial, value, argument % 2 == 1);
        next.reported = [this, dial] { return ui::dial_value(session_.state(), dial); };
        next.send = [this, dial](double wanted, CommandResult done) {
            const int percent = static_cast<int>(std::lround(wanted * 100));
            switch (dial) {
            case ui::Dial::Speed: session_.set_speed_factor(percent, std::move(done)); break;
            case ui::Dial::Flow: session_.set_flow_factor(percent, std::move(done)); break;
            case ui::Dial::ZOffset: session_.set_z_offset(wanted, std::move(done)); break;
            case ui::Dial::PartFan:
                session_.set_output({"fan", "", OutputKind::PartFan, 0, 1, "", true}, wanted, std::move(done));
                break;
            }
        };
        turn(key, std::move(next));
        break;
    }
    case Action::KeepZOffset: session_.keep_z_offset(track(action)); break;
    case Action::TurnOutput:
    case Action::ToggleOutput: {
        const bool toggle = action == Action::ToggleOutput;
        const std::size_t which = toggle ? place : place / 2;
        if (which >= state.outputs.size() || !state.outputs[which].known) break;
        const Output output = state.outputs[which];
        const auto turned = turns_.find(output.object);
        const double value = turned != turns_.end() ? turned->second.wanted : output.value;
        Turn next;
        next.wanted = toggle ? (value > 0 ? 0 : 1)
                             : std::clamp(std::round((value + (argument % 2 == 1 ? 0.1 : -0.1)) * 100) / 100, 0.0, 1.0);
        next.reported = [this, object = output.object] {
            for (const Output& o : session_.state().outputs) {
                if (o.object == object) return o.value;
            }
            return 0.0;
        };
        next.send = [this, output](double wanted, CommandResult done) {
            session_.set_output(output, wanted, std::move(done));
        };
        turn(output.object, std::move(next));
        break;
    }

    case Action::PrintFile:
        if (chosen_file() != nullptr && !active && !calibrating) session_.start(navigation_.choices.file, track(action));
        break;
    case Action::ConfirmDeleteFile:
        if (chosen_file() != nullptr && !(active && state.filename == navigation_.choices.file)) {
            session_.delete_file(navigation_.choices.file, track(action));
        }
        break;

    case Action::ConfirmRunMacro:
        if (calibrating) break;
        for (std::size_t i = 0; i < state.macros.size(); ++i) {
            if (state.macros[i].name != navigation_.choices.macro) continue;
            session_.run_macro(state.macros[i].name, track(Action::RunMacro, static_cast<int>(i)));
            break;
        }
        break;

    case Action::CalibrateMesh:
        if (idle && can_calibrate(state)) session_.calibrate_mesh(track(action));
        break;
    case Action::LoadMesh:
        if (active || calibrating || !state.mesh) break;
        if (argument < 0) {
            session_.clear_mesh(track(action, argument));
        } else if (place < state.mesh->profiles.size()) {
            session_.load_mesh(state.mesh->profiles[place], track(action, argument));
        }
        break;

    case Action::StartZCalibration:
        if (!idle || !can_calibrate(state) || state.z_calibration.command.empty()) break;
        session_.start_z_calibration(track(action));
        break;
    case Action::MovePaperTest:
        if (!testing || ending || is_pending(Action::MovePaperTest)) break;
        session_.move_paper_test(ui::kPaperSteps[navigation_.choices.paper_step], argument == 1, track(action, argument));
        break;
    case Action::AcceptZ:
        if (testing && !ending && !is_pending(Action::MovePaperTest)) session_.end_z_calibration(true, track(action));
        break;
    case Action::AbortZ:
        if (testing && !ending) session_.end_z_calibration(false, track(action));
        break;
    case Action::SaveConfig:
        if (!active && !calibrating && !ending && state.config_pending && !is_pending(action)) {
            session_.save_config(track(action));
        }
        break;

    case Action::MeasureScrews:
        if (idle && can_calibrate(state) && state.screw_tilt) session_.measure_screws(track(action));
        break;
    case Action::StartScrews:
        if (idle && can_calibrate(state) && state.screw_round) session_.start_screw_round(track(action));
        break;
    case Action::AcceptScrew:
    case Action::AdjustedScrew:
        if (in_round && !moving) session_.accept_screw(action == Action::AdjustedScrew, track(action));
        break;
    case Action::AbortScrews:
        if (in_round && !is_pending(action)) session_.abort_screw_round(track(action));
        break;

    case Action::ConfirmMeasureShaper:
        if (idle && can_calibrate(state) && state.shaper.can_measure) session_.measure_shaper(navigation_.choices.measure_axes, track(action));
        break;
    case Action::ChooseShaper: {
        if (!idle || !state.shaper.present || is_pending(action) || place >= kShaperTypes.size()) break;
        const Axis axis = navigation_.choices.shaper_axis == 0 ? Axis::X : Axis::Y;
        session_.set_shaper_type(axis, kShaperTypes[place], track(action, argument));
        break;
    }
    case Action::TurnShaperFrequency: {
        if (!idle || !state.shaper.present) break;
        const std::size_t axis = navigation_.choices.shaper_axis;
        const std::string key = ui::shaper_key(axis);
        const auto turned = turns_.find(key);
        const double value = turned != turns_.end() ? turned->second.wanted : state.shaper.axes[axis].frequency;
        Turn next;
        next.wanted = turn_shaper_frequency(value, ui::kShaperSteps[navigation_.choices.shaper_step], argument == 1);
        next.reported = [this, axis] { return session_.state().shaper.axes[axis].frequency; };
        next.send = [this, axis](double wanted, CommandResult done) {
            session_.set_shaper_frequency(axis == 0 ? Axis::X : Axis::Y, wanted, std::move(done));
        };
        turn(key, std::move(next));
        break;
    }

    case Action::TurnLimit: {
        const auto limit = static_cast<Limit>(argument / 2);
        const auto& now = state.limits.now[place / 2];
        if (calibrating || !now) break;
        const auto turned = turns_.find(ui::limit_key(limit));
        const double value = turned != turns_.end() ? turned->second.wanted : *now;
        set_limit(limit, turn_limit(state.limits, limit, value, argument % 2 == 1));
        break;
    }
    case Action::ResetLimits:
        if (calibrating) break;
        for (Limit limit : kLimits) {
            const auto& configured = state.limits.configured[static_cast<std::size_t>(limit)];
            if (configured && (state.limits.changed(limit) || turns_.count(ui::limit_key(limit)))) {
                set_limit(limit, *configured);
            }
        }
        break;

    case Action::CheckUpdates: session_.check_updates(argument == 1); break;
    case Action::ConfirmUpdate: {
        const UpdateSource* source = session_.updates().find(navigation_.choices.update);
        if (source == nullptr || source->state != UpdateState::Available || session_.updates().installing ||
            !can_install_updates(state) || calibrating || moving || starting) {
            break;
        }
        session_.install_update(source->id, track(action));
        break;
    }
    case Action::ConfirmRestart: {
        const Restart restart = navigation_.choices.restart;
        const bool busy = calibrating || moving || starting;
        if (is_pending(action) || !can_restart(state, restart) || (busy && restart != Restart::Screen)) break;
        session_.restart(restart, track(action));
        break;
    }
    case Action::TogglePower:
        if (place < session_.power_devices().size() && session_.power_devices()[place].status == PowerStatus::Off) {
            session_.set_power(session_.power_devices()[place].id, true, track(action, argument));
        }
        break;
    case Action::ConfirmPowerOff: {
        const auto& devices = session_.power_devices();
        for (std::size_t i = 0; i < devices.size(); ++i) {
            if (devices[i].id != navigation_.choices.power_device) continue;
            session_.set_power(devices[i].id, false, track(action, static_cast<int>(i)));
            break;
        }
        break;
    }
    case Action::SendGcode: {
        if (!navigation_.typing || navigation_.typing->purpose != ui::Typing::Purpose::Gcode) break;
        const std::string& text = navigation_.typing->text;
        const auto first = text.find_first_not_of(' ');
        if (first == std::string::npos || !can_send_gcode(state) || calibrating || starting) break;
        const std::string line = text.substr(first, text.find_last_not_of(' ') + 1 - first);
        navigation_.typing.reset();
        ++navigation_.choices.newest;
        session_.send_gcode(line, track(action));
        break;
    }
    default: break;
    }
}

void Controller::set_limit(Limit limit, double value) {
    Turn next;
    next.wanted = value;
    next.reported = [this, limit] {
        return session_.state().limits.now[static_cast<std::size_t>(limit)].value_or(0);
    };
    next.send = [this, limit](double wanted, CommandResult done) { session_.set_limit(limit, wanted, std::move(done)); };
    turn(ui::limit_key(limit), std::move(next));
}

bool Controller::may_change_targets(const ui::Command& change) const {
    const PrinterState& state = session_.state();
    const bool typed = change.action == ui::Action::SetExtruderTarget || change.action == ui::Action::SetBedTarget;
    return (typed || state.job != JobState::Printing) && can_set_targets(state, ui::targets_of(change, presets_));
}

void Controller::change_targets(const ui::Command& change, bool confirmed) {
    if (!may_change_targets(change)) return;
    const Targets targets = ui::targets_of(change, presets_);
    if (!confirmed && settings_.confirm_temperature && should_confirm_targets(session_.state(), targets)) {
        navigation_.choices.heating = change;
        navigation_.overlay = ui::Overlay::ConfirmTargets;
        return;
    }
    if (change.action == ui::Action::Cooldown) {
        session_.cooldown(track(change.action));
    } else {
        session_.set_targets(targets.extruder, targets.bed, track(change.action, change.argument));
    }
}

/** A question nobody answered in time must not come back later about something else. */
void Controller::drop_stale_dialogs() {
    const bool active = has_active_job(session_.state());
    if ((session_.availability() != Availability::Ready && !ui::works_without_klipper(navigation_.page)) ||
        (navigation_.overlay == ui::Overlay::ConfirmEmergencyStop && session_.availability() != Availability::Ready) ||
        (navigation_.overlay == ui::Overlay::ConfirmCancel && !active) ||
        (navigation_.overlay == ui::Overlay::ConfirmTargets &&
         (!active || !may_change_targets(navigation_.choices.heating))) ||
        (navigation_.overlay == ui::Overlay::Presets && session_.state().job == JobState::Printing) ||
        (navigation_.overlay == ui::Overlay::ConfirmUpdate && !can_install_updates(session_.state())) ||
        (navigation_.overlay == ui::Overlay::ConfirmRestart &&
         !can_restart(session_.state(), navigation_.choices.restart)) ||
        ((navigation_.overlay == ui::Overlay::ConfirmStart || navigation_.overlay == ui::Overlay::ConfirmRepeatPastPrint) &&
         !is_free(session_.state())) ||
        (navigation_.overlay == ui::Overlay::ConfirmMeasureShaper && !can_calibrate(session_.state()))) {
        navigation_.overlay = ui::Overlay::None;
    }
    if (navigation_.page == ui::Page::Tune && session_.availability() == Availability::Ready && !active) {
        ui::go_back(navigation_);
    }
    if (navigation_.page == ui::Page::Camera && !session_.camera()) ui::go_back(navigation_);
    if (navigation_.page == ui::Page::FileDetails && session_.folder().loaded && chosen_file() == nullptr) {
        ui::go_back(navigation_);
        navigation_.overlay = ui::Overlay::None;
    }
    leave_missing_page();
}

/** What the page is about may be gone from the printer or from its configuration. */
void Controller::leave_missing_page() {
    if (session_.availability() != Availability::Ready) return;
    const PrinterState& state = session_.state();
    const auto& notices = session_.notices();
    bool missing = false;
    switch (navigation_.page) {
    case ui::Page::BedScrews: missing = !state.screw_tilt && !state.screw_round; break;
    case ui::Page::BedScrewsPaper: missing = !state.screw_round; break;
    case ui::Page::InputShaper: missing = !state.shaper.present && !state.shaper.can_measure; break;
    case ui::Page::ShaperAxis: missing = !state.shaper.present; break;
    case ui::Page::NoticeDetails:
        missing = std::none_of(notices.begin(), notices.end(),
                               [&](const Notice& n) { return n.id == navigation_.choices.notice; });
        break;
    case ui::Page::PastPrint: missing = session_.history().find(navigation_.choices.past_print) == nullptr; break;
    default: break;
    }
    if (!missing) return;
    navigation_.overlay = ui::Overlay::None;
    ui::go_back(navigation_);
}

void Controller::update_file_pictures() {
    if (file_picture_download_.valid()) {
        if (!is_ready(file_picture_download_)) return;
        ui::Thumbnail& picture = (for_card_ ? card_pictures_ : row_pictures_)[file_picture_key_];
        if (const auto png = file_picture_download_.get()) {
            picture = ui::Thumbnail::decode_png(reinterpret_cast<const std::uint8_t*>(png->data()), png->size());
            if (!for_card_) picture = picture.scaled(profile_.row_picture_size(), profile_.row_picture_size());
        }
        dirty_ = true;
    }
    if (session_.availability() == Availability::MoonrakerReconnecting) return;
    const auto fetch = [&](const GcodeFile& file, const std::string& thumbnail, std::string key, bool card) {
        file_picture_key_ = std::move(key);
        for_card_ = card;
        file_picture_download_ = fetch_(beside(file.path, thumbnail));
    };
    if (navigation_.page == ui::Page::Home && settings_.home_view == HomeView::RecentFiles && session_.recent_files() && !has_active_job(session_.state())) {
        const std::vector<GcodeFile>& files = *session_.recent_files();
        for (auto it = card_pictures_.begin(); it != card_pictures_.end();) {
            const bool shown = std::any_of(files.begin(), files.end(), [&](const GcodeFile& file) {
                return ui::card_picture_key(file) == it->first;
            });
            it = shown ? std::next(it) : card_pictures_.erase(it);
        }
        for (const GcodeFile& file : files) {
            const std::string key = ui::card_picture_key(file);
            if (file.metadata.thumbnail.empty() || card_pictures_.count(key)) continue;
            return fetch(file, file.metadata.thumbnail, key, true);
        }
    }
    if (navigation_.page == ui::Page::History) {
        for (const PastPrint& print : session_.history().prints) {
            const std::string key = ui::row_picture_key(print.file());
            if (!print.file_exists || print.metadata.small_thumbnail.empty() || row_pictures_.count(key)) continue;
            return fetch(print.file(), print.metadata.small_thumbnail, key, false);
        }
    }
    if (navigation_.page != ui::Page::Files) return;
    int rows = navigation_.choices.file_rows;
    for (const GcodeFile* file : sorted_files(session_.folder(), navigation_.choices.file_order)) {
        if (rows-- <= 0) return;
        const std::string key = ui::row_picture_key(*file);
        if (file->metadata.small_thumbnail.empty() || row_pictures_.count(key)) continue;
        return fetch(*file, file->metadata.small_thumbnail, key, false);
    }
}

void Controller::update_camera() {
    const bool open = navigation_.page == ui::Page::Camera;
    if (!open) camera_ = {};
    if (camera_download_.valid()) {
        if (camera_download_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        auto picture = camera_download_.get();
        if (open) {
            // An old picture must not pass for what the camera sees now.
            camera_ = {picture, picture == nullptr};
            dirty_ = true;
        }
    }
    if (!open || !session_.camera() || camera_asked_ == now_) return;
    camera_asked_ = now_;
    camera_download_ = snapshot_(*session_.camera(), profile_.camera_size());
}

void Controller::read_network(bool search) {
    if (!network_access_.read) return;
    if (network_reading_.valid()) {
        search_next_ |= search;
        return;
    }
    network_asked_ = now_;
    network_.searching = search;
    if (search) search_next_ = false;
    network_reading_ = network_access_.read(search);
}

void Controller::join_network() {
    const WifiNetwork* network = network_.network.find(navigation_.choices.network);
    navigation_.overlay = ui::Overlay::None;
    if (joining_.valid() || !network_access_.join) return;
    if (network == nullptr) {
        navigation_.typing.reset();
        show_notice(format(strings_(Text::JoinFailed), {{"name", navigation_.choices.network}}));
        return;
    }
    password_.clear();
    if (network->saved.empty() && network->security == WifiSecurity::Password) {
        const auto& typing = navigation_.typing;
        if (!typing || typing->purpose != ui::Typing::Purpose::WifiPassword || typing->refused ||
            typing->text.size() < kShortestWifiPassword) {
            return;
        }
        password_ = typing->text;
    }
    navigation_.typing.reset();
    network_.joining = network->ssid;
    joining_ = network_access_.join(*network, password_);
}

void Controller::forget_network() {
    const WifiNetwork* network = network_.network.find(navigation_.choices.network);
    if (network == nullptr || network->saved.empty() || joining_.valid() || forgetting_.valid()) return;
    if (network_access_.forget) forgetting_ = network_access_.forget(*network);
}

void Controller::report_join(JoinResult result) {
    const std::string ssid = std::exchange(network_.joining, {});
    const std::string password = std::exchange(password_, {});
    const auto say = [&](Text text) { show_notice(format(strings_(text), {{"name", ssid}})); };
    switch (result) {
    case JoinResult::Joined: break;
    case JoinResult::NotAllowed: say(Text::NetworkNotAllowed); break;
    case JoinResult::Failed: say(Text::JoinFailed); break;
    case JoinResult::WrongPassword:
        if (password.empty() || navigation_.page != ui::Page::Network || navigation_.typing ||
            navigation_.overlay != ui::Overlay::None) {
            say(Text::WrongPasswordFor);
            break;
        }
        navigation_.choices.network = ssid;
        navigation_.typing = ui::Typing{ui::Typing::Purpose::WifiPassword, password, ui::KeySet::Lower, true};
        break;
    }
}

void Controller::update_network() {
    if (is_ready(network_reading_)) {
        network_.network = network_reading_.get();
        network_.searching = false;
        dirty_ = true;
    }
    if (is_ready(joining_)) {
        report_join(joining_.get());
        dirty_ = true;
        read_network(false);
    }
    if (is_ready(forgetting_)) {
        const JoinResult result = forgetting_.get();
        if (result != JoinResult::Joined) {
            show_notice(format(strings_(result == JoinResult::NotAllowed ? Text::NetworkNotAllowed : Text::ForgetFailed),
                               {{"name", navigation_.choices.network}}));
        }
        dirty_ = true;
        read_network(false);
    }
    const bool answering = navigation_.typing || navigation_.overlay != ui::Overlay::None;
    if (navigation_.page != ui::Page::Network || network_reading_.valid() || joining_.valid() || answering) return;
    if (search_next_) {
        if (network_.network.has_wifi) {
            read_network(true);
            dirty_ = true;
        }
        search_next_ = false;
    } else if (now_ - network_asked_ >= kNetworkPollSeconds) {
        read_network(false);
    }
}

std::string Controller::describe_time(double time) const {
    const auto at = static_cast<std::time_t>(time);
    if (same_day(at, now_)) return std::string(strings_(Text::Today)) + " " + local_time(at, "%H:%M");
    // Noon today, less a day, is yesterday whatever the clocks did in between.
    std::tm noon{};
    localtime_r(&now_, &noon);
    noon.tm_hour = 12;
    noon.tm_mday -= 1;
    noon.tm_isdst = -1;
    if (same_day(at, std::mktime(&noon))) return strings_(Text::Yesterday);
    return local_time(at, date_format(strings_));
}

void Controller::update_thumbnail() {
    const PrinterState& state = session_.state();
    std::string path;
    if (navigation_.page == ui::Page::FileDetails) {
        const GcodeFile* file = chosen_file();
        if (file != nullptr && !file->metadata.thumbnail.empty()) path = beside(file->path, file->metadata.thumbnail);
    } else if (navigation_.page == ui::Page::PastPrint) {
        const PastPrint* print = session_.history().find(navigation_.choices.past_print);
        if (print != nullptr && print->file_exists && !print->metadata.thumbnail.empty()) {
            path = beside(print->filename, print->metadata.thumbnail);
        }
    } else if (has_active_job(state)) {
        if (state.metadata && !state.metadata->thumbnail.empty()) {
            path = beside(state.filename, state.metadata->thumbnail);
        }
    } else if (session_.has_open_result() && !state.last_job->metadata.thumbnail.empty()) {
        path = beside(state.last_job->filename, state.last_job->metadata.thumbnail);
    }

    if (thumbnail_download_.valid()) {
        if (thumbnail_download_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        const auto png = thumbnail_download_.get();
        if (png && path == thumbnail_path_) {
            thumbnail_ = ui::Thumbnail::decode_png(reinterpret_cast<const std::uint8_t*>(png->data()), png->size());
            dirty_ = true;
        }
    }
    if (path == thumbnail_path_) return;
    thumbnail_path_ = path;
    thumbnail_ = {};
    dirty_ = true;
    if (!path.empty()) thumbnail_download_ = fetch_(path);
}

std::optional<int> Controller::active_preset() const {
    const PrinterState& state = session_.state();
    for (std::size_t i = 0; i < presets_.size(); ++i) {
        const Preset& preset = presets_[i];
        const bool any = preset.extruder.value_or(0) > 0 || preset.bed.value_or(0) > 0;
        if (any && preset.extruder.value_or(0) == std::lround(state.extruder.target) &&
            preset.bed.value_or(0) == std::lround(state.bed.target)) {
            return static_cast<int>(i);
        }
    }
    return std::nullopt;
}

void Controller::tick(std::time_t now) {
    if (now != now_) {
        now_ = now;
        session_.sample_temperatures();
        const Availability availability = session_.availability();
        if (now % kRefreshSeconds == 0 &&
            (availability == Availability::KlipperStarting || availability == Availability::KlipperError)) {
            session_.refresh();
        }
        // Moonraker's last word on another client's update can be missed.
        if (now % kInstallPollSeconds == 0 && session_.updates().installing) session_.fetch_updates(false);
        if (now % kHostPollSeconds == 0 && navigation_.page == ui::Page::System) session_.fetch_host_stats();
        if (now >= notice_until_) notice_.clear();
        keep_up_to_date();
        if (navigation_.page != ui::Page::Clock) {
            quiet_seconds_ = may_show_clock() ? quiet_seconds_ + 1 : 0;
            const int wait = settings_.clock_minutes * 60;
            if (wait > 0 && quiet_seconds_ >= wait) ui::navigate(navigation_, ui::Action::OpenClock, 0);
        }
        dirty_ = true;
    }
    update_thumbnail();
    update_file_pictures();
    update_camera();
    update_network();
    drop_settled_turns();
    if (!dirty_) return;
    dirty_ = false;
    if (navigation_.page == ui::Page::Clock && !may_show_clock()) {
        quiet_seconds_ = 0;
        if (has_active_job(session_.state())) {
            show_page(ui::Page::Home);
            dirty_ = false;
        } else {
            ui::navigate(navigation_, ui::Action::CloseClock, 0);
        }
    }
    drop_stale_dialogs();
    show(now);
}

void Controller::show(std::time_t now) {
    const PrinterState& state = session_.state();
    ui::ScreenView view;
    view.state = &state;
    view.availability = session_.availability();
    view.printer_name = printer_.name.empty() ? session_.hostname() : printer_.name;
    view.moonraker_address = printer_.moonraker_host + ":" + std::to_string(printer_.moonraker_port);
    view.presets = &presets_;
    view.active_preset = active_preset();
    view.overlay = navigation_.overlay;
    view.page = navigation_.page;
    view.keypad = navigation_.keypad;
    view.preset_name = navigation_.preset_name;
    view.typing = navigation_.typing;
    view.clock = local_time(now, "%H:%M");
    if (const auto left = remaining_seconds(state); left && state.job == JobState::Printing) {
        view.finish_clock = local_time(now + static_cast<std::time_t>(*left), "%H:%M");
    }
    view.date = long_date(strings_, now);
    view.open_result = session_.has_open_result();
    if (state.last_job && state.last_job->end_time) {
        const auto ended = static_cast<std::time_t>(*state.last_job->end_time);
        view.last_job_today = same_day(ended, now);
        view.last_job_time = local_time(ended, view.last_job_today ? "%H:%M" : date_format(strings_));
    }
    view.temperatures = &session_.temperatures();
    view.thumbnail = thumbnail_.empty() ? nullptr : &thumbnail_;
    if (session_.camera()) view.camera = camera_;
    view.pending = pending_;
    view.choices = navigation_.choices;
    view.rotation = settings_.rotation;
    std::transform(ui::kRotations.begin(), ui::kRotations.end(), view.rotation_fits.begin(), settings_.can_rotate);
    view.invert_z = settings_.invert_z;
    view.startup_animation = settings_.startup_animation;
    view.confirm_temperature = settings_.confirm_temperature;
    view.home_view = settings_.home_view;
    view.quick_controls = settings_.quick_controls;
    view.clock_minutes = settings_.clock_minutes;
    view.update_check_days = settings_.update_check_days;
    view.update_install_minutes = settings_.update_install_minutes;
    view.graph = settings_.graph;
    view.mesh_3d = settings_.mesh_3d;
    view.folder = &session_.folder();
    if (session_.recent_files()) view.recent_files = &*session_.recent_files();
    view.card_pictures = &card_pictures_;
    view.spools = &session_.spools();
    view.updates = &session_.updates();
    view.host = &session_.host();
    view.power_devices = &session_.power_devices();
    view.console = &session_.console();
    view.network = &network_;
    view.notices = &session_.notices();
    view.history = &session_.history();
    view.row_pictures = &row_pictures_;
    view.describe_time = [this](double time) { return describe_time(time); };
    view.clock_time = [](double time) { return local_time(static_cast<std::time_t>(time), "%H:%M"); };
    for (ui::Dial dial : {ui::Dial::Speed, ui::Dial::Flow, ui::Dial::PartFan, ui::Dial::ZOffset}) {
        if (const auto found = turns_.find(dial_key(dial)); found != turns_.end()) {
            view.wanted_dials[dial] = found->second.wanted;
        }
    }
    for (const auto& [key, turn] : turns_) view.wanted_values[key] = turn.wanted;
    view.notice = notice_;
    profile_.show(view);
}

} // namespace alabaster_screen::app
