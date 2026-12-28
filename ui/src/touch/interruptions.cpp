#include "touch/screen.hpp"

#include <algorithm>
#include <cmath>

namespace alabaster_screen::ui {

void Screen::dialog() {
    std::string title;
    std::string detail;
    ButtonSpec keep;
    ButtonSpec confirm;
    std::optional<ButtonSpec> between;
    std::vector<double> shares{1, 1};
    int button_height = 56;
    switch (view_.overlay) {
    case Overlay::None:
    case Overlay::Languages:
    case Overlay::HomeViews:
    case Overlay::Presets: return; // drawn by their pages
    case Overlay::ConfirmCancel:
        if (!has_active_job(s_)) return;
        title = t_(Text::ConfirmCancelTitle);
        detail = format(t_(Text::CancelDetail), {{"file", display_name(s_.filename)}, {"percent", percent()}});
        keep = {t_(Text::KeepPrinting), {Action::Back}};
        confirm = {t_(Text::CancelPrint), {Action::ConfirmCancel}, nullptr, ButtonKind::Critical};
        break;
    case Overlay::ConfirmStart: {
        const std::optional<LastJob> last = finished_job(s_);
        if (!is_idle() || !last) return;
        title = t_(Text::ConfirmStartTitle);
        detail = display_name(last->filename);
        keep = {t_(Text::Back), {Action::Back}};
        confirm = {t_(Text::PrintAgain), {Action::ConfirmStart}, &icon_play_24, ButtonKind::Primary};
        break;
    }
    case Overlay::ConfirmRepeatPastPrint:
    case Overlay::ConfirmRemovePastPrint: {
        const PastPrint* print = view_.history ? view_.history->find(view_.choices.past_print) : nullptr;
        if (print == nullptr) return;
        keep = {t_(Text::Back), {Action::Back}};
        if (view_.overlay == Overlay::ConfirmRemovePastPrint) {
            title = t_(Text::RemovePrintTitle);
            detail = format(t_(Text::RemovePrintDetail), {{"name", display_name(print->filename)}});
            confirm = {t_(Text::Remove), {Action::ConfirmRemovePastPrint}, &icon_trash_24, ButtonKind::Critical};
            break;
        }
        if (!print->file_exists || !is_idle()) return;
        title = t_(Text::ConfirmStartTitle);
        detail = display_name(print->filename);
        confirm = {t_(Text::PrintAgain), {Action::ConfirmRepeatPastPrint}, &icon_play_24, ButtonKind::Primary};
        break;
    }
    case Overlay::ConfirmMeasureShaper: {
        const ShaperAxes axes = view_.choices.measure_axes;
        if (!s_.shaper.can_measure || !may_calibrate()) return;
        title = axes == ShaperAxes::Both ? std::string(t_(Text::MeasureBothTitle))
                                         : format(t_(Text::MeasureAxisTitle), {{"axis", axes == ShaperAxes::X ? "X" : "Y"}});
        detail = t_(Text::MeasureDetail);
        keep = {t_(Text::Back), {Action::Back}};
        confirm = {t_(Text::Measure), {Action::ConfirmMeasureShaper}, &icon_chart_bars_24, ButtonKind::Primary};
        break;
    }
    case Overlay::ConfirmDeleteFile:
        title = t_(Text::ConfirmDeleteTitle);
        detail = display_name(view_.choices.file);
        keep = {t_(Text::Back), {Action::Back}};
        confirm = {t_(Text::DeleteFile), {Action::ConfirmDeleteFile}, &icon_trash_24, ButtonKind::Critical};
        break;
    case Overlay::ConfirmDeletePreset: {
        if (view_.choices.preset >= view_.presets->size()) return;
        const Preset& preset = (*view_.presets)[view_.choices.preset];
        title = format(t_(Text::DeletePresetTitle), {{"name", preset.name}});
        detail = std::string(t_(Text::Hotend)) + " / " + t_(Text::Bed) + ": " + preset_temperatures(preset);
        keep = {t_(Text::Back), {Action::Back}};
        confirm = {t_(Text::DeleteFile), {Action::ConfirmDeletePreset}, &icon_trash_24, ButtonKind::Critical};
        break;
    }
    case Overlay::ConfirmRunMacro: {
        const auto macro = std::find_if(s_.macros.begin(), s_.macros.end(),
                                        [&](const Macro& m) { return m.name == view_.choices.macro; });
        if (macro == s_.macros.end()) return;
        title = format(t_(Text::RunMacroTitle), {{"macro", macro->label}});
        if (has_active_job(s_)) detail = std::string(t_(Text::MacroWhilePrinting)) + " ";
        detail += macro->description.empty() ? macro->name : macro->description;
        keep = {t_(Text::Back), {Action::Back}};
        confirm = {t_(Text::RunMacro), {Action::ConfirmRunMacro}, &icon_play_24, ButtonKind::Primary};
        break;
    }
    case Overlay::ConfirmUpdate: {
        const UpdateSource* source = view_.updates ? view_.updates->find(view_.choices.update) : nullptr;
        if (source == nullptr || !can_install()) return;
        title = format(t_(Text::UpdateTitle), {{"name", update_name(source->id)}});
        detail = t_(source->id == ClientIdentity{}.name ? Text::UpdateScreenDetail : Text::UpdateDetail);
        keep = {t_(Text::Back), {Action::Back}};
        confirm = {t_(Text::Update), {Action::ConfirmUpdate}, &icon_system_update_24, ButtonKind::Primary};
        break;
    }
    case Overlay::ConfirmRestart: {
        const Restart restart = view_.choices.restart;
        if (!may_restart(restart)) return;
        const bool off = restart == Restart::ShutDown;
        title = std::string(restart_label(restart)) + "?";
        detail = restart_detail(restart);
        keep = {t_(Text::Back), {Action::Back}};
        confirm = {t_(off ? Text::ShutDown : Text::Restart), {Action::ConfirmRestart},
                   off ? &icon_power_24 : &icon_refresh_24, off ? ButtonKind::Critical : ButtonKind::Primary};
        break;
    }
    case Overlay::ConfirmPowerOff: {
        const PowerDevice* device = power_device(view_.choices.power_device);
        if (device == nullptr || device->status != PowerStatus::On || !can_toggle(*device)) return;
        const bool heating = s_.extruder.target > 0 || s_.bed.target > 0;
        title = format(t_(Text::TurnOffTitle), {{"name", device->name}});
        detail = t_(live_ && has_active_job(s_) ? Text::PowerOffPrinting
                    : live_ && heating          ? Text::PowerOffHot
                                                : Text::PowerOffDetail);
        keep = {t_(Text::Back), {Action::Back}};
        confirm = {t_(Text::TurnOff), {Action::ConfirmPowerOff}, &icon_power_24, ButtonKind::Critical};
        break;
    }
    case Overlay::ConfirmTargets: {
        if (!live_ || !has_active_job(s_)) return;
        const Targets targets = targets_of(view_.choices.heating, *view_.presets);
        const auto describe = [&](const Heater& heater, Text name, const std::optional<int>& target) {
            if (!heater.present || !target) return;
            if (!detail.empty()) detail += " ";
            detail += format(t_(Text::ChangeTargetDetail), {{"heater", t_(name)},
                                                            {"from", std::to_string(std::lround(heater.target))},
                                                            {"to", std::to_string(*target)}});
        };
        describe(s_.extruder, Text::Hotend, targets.extruder);
        describe(s_.bed, Text::Bed, targets.bed);
        if (targets.extruder && *targets.extruder < extrude_floor(s_)) {
            detail += " " + format(t_(Text::TargetTooCold), {{"limit", std::to_string(std::lround(extrude_floor(s_)))}});
        }
        title = t_(Text::ChangeTargetTitle);
        keep = {t_(Text::Back), {Action::Back}};
        confirm = {t_(Text::ChangeTarget), {Action::ConfirmTargets}, nullptr, ButtonKind::Critical};
        break;
    }
    case Overlay::ConfirmJoin:
        title = format(t_(Text::JoinTitle), {{"name", view_.choices.network}});
        detail = t_(Text::JoinDetail);
        keep = {t_(Text::Back), {Action::Back}};
        confirm = {t_(Text::Connect), {Action::JoinNetwork}, nullptr, ButtonKind::Primary};
        break;
    case Overlay::SavedNetwork: {
        const WifiNetwork* network = view_.network ? view_.network->network.find(view_.choices.network) : nullptr;
        if (network == nullptr || network->saved.empty()) return;
        title = network->ssid;
        keep = {t_(Text::Back), {Action::Back}};
        const ButtonSpec forget{t_(Text::Forget), {Action::ForgetNetwork}, &icon_trash_24, ButtonKind::Danger};
        if (network->connected) {
            detail = t_(view_.network->network.wireless ? Text::ForgetConnected : Text::ForgetBesideCable);
            confirm = forget;
        } else {
            detail = t_(Text::JoinDetail);
            between = forget;
            confirm = {t_(Text::Connect), {Action::JoinNetwork}, nullptr, ButtonKind::Primary};
            shares = {1, 1, 1};
        }
        break;
    }
    case Overlay::ConfirmEmergencyStop:
        if (!live_) return;
        title = t_(Text::EmergencyStopTitle);
        detail = t_(has_active_job(s_) ? Text::EmergencyStopPrinting : Text::EmergencyStopDetail);
        keep = {t_(Text::Back), {Action::Back}};
        confirm = {t_(Text::StopNow), {Action::ConfirmEmergencyStop}, &icon_emergency_24, ButtonKind::Critical,
                   true, &kHeading};
        shares = {1, 1.6};
        button_height = 84;
        break;
    }
    constexpr int kWidth = 520;
    constexpr int kFrame = 23;
    constexpr int kRoom = kWidth - 2 * kFrame;
    const int lines = std::min(4, Painter::count_lines(detail, kBody, kRoom));
    const int height = 2 * kFrame + 28 + 14 + lines * kBodyLine + 14 + button_height;
    const Rect box{(width_ - kWidth) / 2, (height_ - height) / 2, kWidth, height};

    Painter::BoxStyle scrim{kBlack, opacity(72)};
    scrim.modal = true;
    p_.box({0, 0, width_, height_}, scrim);
    card(box);
    p_.text(box.x + kFrame, box.y + 36, title, kValue, at_most(kRoom));
    p_.paragraph(box.x + kFrame, box.y + 76, kRoom, kBodyLine, lines, detail, kBody, muted());
    // CSS grid tracks, not flex: here the shares cover the whole button.
    const std::vector<Rect> actions =
        cells(box.x + kFrame, box.bottom() - kFrame - button_height, kRoom, button_height, shares);
    button(actions[0], keep);
    if (between) button(actions[1], *between);
    button(actions.back(), confirm);
}

void Screen::notice() {
    if (view_.notice.empty()) return;
    const Rect box{body_.x, body_.y, body_.w, 56};
    p_.box(box, {kSurfaceSoft, LV_OPA_COVER, kCautionText, LV_OPA_COVER, 1, 8});
    p_.icon(box.x + kInset, box.y + 16, icon_warning_24, kCautionText);
    p_.text(box.x + kInset + 34, box.y + 28, view_.notice, kBody, at_most(box.w - 2 * kInset - 34));
}

void Screen::fault() {
    const int actions_y = body_.bottom() - 60;
    const Rect box{body_.x, body_.y, body_.w, actions_y - kGap - body_.y};
    p_.box(box, {kSurfaceRaised, LV_OPA_COVER, kDangerBorder, LV_OPA_COVER, 1, 8});
    const int x = box.x + 23;
    const int room = box.w - 46;
    const bool error = view_.availability == Availability::KlipperError;
    p_.icon(x, box.y + 27, icon_warning_24, kDangerText);
    p_.text(x + 34, box.y + 39, t_(error ? Text::KlipperError : Text::KlipperShutdown), kValue,
            colored(kDangerText, room - 34));

    // Klipper's message: its first line is the cause, the rest is advice.
    const std::string& message = s_.klippy_message;
    const auto split = message.find('\n');
    const std::string cause = message.substr(0, split);
    const std::string advice = split == std::string::npos ? std::string() : message.substr(split + 1);
    const int cause_lines = std::min(3, Painter::count_lines(cause, kTitle, room));
    p_.paragraph(x, box.y + 80, room, 26, cause_lines, cause, kTitle, {});

    const bool interrupted = !s_.filename.empty() && (has_active_job(s_) || s_.job == JobState::Error);
    const int advice_middle = box.y + 80 + cause_lines * 26 + 10;
    const int advice_end = box.bottom() - 23 - (interrupted ? 30 : 0);
    const int advice_lines = (advice_end - advice_middle + kBodyLine / 2) / kBodyLine;
    if (!advice.empty()) p_.paragraph(x, advice_middle, room, kBodyLine, advice_lines, advice, kBody, muted());
    if (interrupted) {
        p_.text(x, box.bottom() - 33,
                format(t_(Text::StoppedDuring), {{"file", display_name(s_.filename)}, {"percent", percent()}}),
                kSmall, muted(room));
    }

    const std::vector<Rect> actions = buttons(body_.x, actions_y, body_.w, 60, {1, 1, 1.3});
    if (view_.power_devices && !view_.power_devices->empty()) {
        button(actions[0], {t_(Text::Power), {Action::ShowPage, static_cast<int>(Page::Power)}, &icon_power_24});
    } else {
        button(actions[0], {t_(Text::OpenLog), {Action::ShowPage, static_cast<int>(Page::More)}, &icon_console_24,
                            ButtonKind::Neutral, false});
    }
    button(actions[1], {t_(Text::RestartKlipper), {Action::RestartKlipper}});
    button(actions[2], {t_(Text::FirmwareRestart), {Action::FirmwareRestart}, &icon_refresh_24, ButtonKind::Primary});
}

void Screen::connecting() {
    card(body_);
    const int center = body_.x + body_.w / 2;
    const int middle = body_.y + body_.h / 2;
    p_.icon(center - kIcon / 2, middle - 60, icon_refresh_24, kWhite, kMutedText);
    const Painter::TextStyle title{kWhite, LV_OPA_COVER, Align::Center, body_.w - 40};
    const Painter::TextStyle line{kWhite, kMutedText, Align::Center, body_.w - 40};
    p_.text(center, middle - 5, status(false).label, kHeading, title);
    p_.text(center, middle + 31, view_.moonraker_address, kBody, line);
    if (!view_.device_address.empty()) {
        p_.text(center, middle + 57, format(t_(Text::DeviceAddress), {{"address", view_.device_address}}), kSmall,
                line);
    }
    const bool has_power = view_.power_devices && !view_.power_devices->empty();
    if (reached() && !has_power) return;
    const ButtonSpec way_out =
        reached() ? ButtonSpec{t_(Text::Power), {Action::ShowPage, static_cast<int>(Page::Power)}, &icon_power_24}
                  : ButtonSpec{t_(Text::Network), {Action::ShowPage, static_cast<int>(Page::Network)}, &icon_lan_24};
    const int width = natural_width(way_out) + 28;
    button({center - width / 2, middle + 78, width, 56}, way_out);
}

} // namespace alabaster_screen::ui
