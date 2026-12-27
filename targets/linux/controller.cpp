#include "controller.hpp"

#include <chrono>
#include <cmath>
#include <iostream>
#include <utility>

namespace alabaster_screen::app {

namespace {

constexpr std::time_t kNoticeSeconds = 8;
constexpr std::time_t kRefreshSeconds = 3;

std::string local_time(std::time_t time, const char* pattern) {
    std::tm parts{};
    localtime_r(&time, &parts);
    char text[32];
    return std::string(text, std::strftime(text, sizeof text, pattern, &parts));
}

bool same_day(std::time_t a, std::time_t b) { return local_time(a, "%F") == local_time(b, "%F"); }

} // namespace

Controller::Controller(Session& session, const PrinterEntry& printer, std::vector<Preset> presets,
                       const Strings& strings, ui::Profile& profile, Fetch fetch)
    : session_(session), printer_(printer), presets_(std::move(presets)), strings_(strings), profile_(profile),
      fetch_(std::move(fetch)) {
    session_.set_change_handler([this] { dirty_ = true; });
}

void Controller::on_action(ui::Action action, int argument) {
    dirty_ = true;
    if (!ui::navigate(navigation_, action, argument)) command(action, argument);
}

CommandResult Controller::track(ui::Action action) {
    pending_ = action;
    const unsigned id = ++command_id_;
    return [this, action, id](const RpcError* error) {
        if (id == command_id_) pending_.reset();
        dirty_ = true;
        if (error == nullptr) return;
        // A restart or an emergency stop takes the connection down with it.
        const bool lost = error->code == RpcClient::kConnectionLostCode || error->code == RpcClient::kNotSentCode;
        const bool expected = action == ui::Action::ConfirmEmergencyStop || action == ui::Action::FirmwareRestart ||
                              action == ui::Action::RestartKlipper;
        std::cerr << "command failed: " << error->message << "\n";
        if (lost && expected && error->code == RpcClient::kConnectionLostCode) return;
        notice_ = lost ? strings_(Text::CommandLost) : error->message.substr(0, error->message.find('\n'));
        notice_until_ = now_ + kNoticeSeconds;
    };
}

void Controller::command(ui::Action action, int argument) {
    using ui::Action;
    switch (action) {
    case Action::Pause: session_.pause(track(action)); break;
    case Action::Resume: session_.resume(track(action)); break;
    case Action::ConfirmCancel: session_.cancel(track(action)); break;
    case Action::ConfirmStart:
        if (const auto job = finished_job(session_.state()); job && !has_active_job(session_.state())) {
            session_.start(job->filename, track(action));
        }
        break;
    case Action::Preset:
        if (argument >= 0 && static_cast<std::size_t>(argument) < presets_.size()) {
            const Preset& preset = presets_[static_cast<std::size_t>(argument)];
            session_.set_targets(preset.extruder, preset.bed, track(action));
        }
        break;
    case Action::Cooldown: session_.cooldown(track(action)); break;
    case Action::SetExtruderTarget: session_.set_targets(argument, std::nullopt, track(action)); break;
    case Action::SetBedTarget: session_.set_targets(std::nullopt, argument, track(action)); break;
    case Action::FirmwareRestart: session_.firmware_restart(track(action)); break;
    case Action::RestartKlipper: session_.restart_klipper(track(action)); break;
    case Action::ConfirmEmergencyStop: session_.emergency_stop(track(action)); break;
    default: break;
    }
}

/** A question nobody answered in time must not come back later about something else. */
void Controller::drop_stale_dialogs() {
    const bool active = has_active_job(session_.state());
    if (session_.availability() != Availability::Ready ||
        (navigation_.overlay == ui::Overlay::ConfirmCancel && !active) ||
        (navigation_.overlay == ui::Overlay::ConfirmStart && active)) {
        navigation_.overlay = ui::Overlay::None;
    }
}

void Controller::update_thumbnail() {
    const PrinterState& state = session_.state();
    std::string path;
    if (has_active_job(state)) {
        if (state.metadata && !state.metadata->thumbnail.empty()) {
            path = state.filename.substr(0, state.filename.rfind('/') + 1) + state.metadata->thumbnail;
        }
    } else if (const auto job = finished_job(state); job && !job->metadata.thumbnail.empty()) {
        path = job->filename.substr(0, job->filename.rfind('/') + 1) + job->metadata.thumbnail;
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
        if (now >= notice_until_) notice_.clear();
        dirty_ = true;
    }
    update_thumbnail();
    if (!dirty_) return;
    dirty_ = false;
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
    view.clock = local_time(now, "%H:%M");
    if (const auto left = remaining_seconds(state); left && state.job == JobState::Printing) {
        view.finish_clock = local_time(now + static_cast<std::time_t>(*left), "%H:%M");
    }
    if (state.last_job && state.last_job->end_time) {
        const auto ended = static_cast<std::time_t>(*state.last_job->end_time);
        view.last_job_today = same_day(ended, now);
        const char* date = std::string(strings_.code()) == "nb" ? "%d.%m.%Y" : "%Y-%m-%d";
        view.last_job_time = local_time(ended, view.last_job_today ? "%H:%M" : date);
    }
    view.temperatures = &session_.temperatures();
    view.thumbnail = thumbnail_.empty() ? nullptr : &thumbnail_;
    view.pending = pending_;
    view.notice = notice_;
    profile_.show(view);
}

} // namespace alabaster_screen::app
