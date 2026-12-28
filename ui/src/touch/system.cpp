#include "touch/screen.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace alabaster_screen::ui {

namespace {

std::string gigabytes(double bytes) {
    char text[32];
    std::snprintf(text, sizeof text, "%.1f", bytes / (1024.0 * 1024 * 1024));
    return text;
}

} // namespace

const char* Screen::restart_label(Restart restart) const {
    switch (restart) {
    case Restart::Klipper: return t_(Text::RestartKlipper);
    case Restart::Firmware: return t_(Text::FirmwareRestart);
    case Restart::Moonraker: return t_(Text::RestartMoonraker);
    case Restart::Screen: return t_(Text::RestartScreen);
    case Restart::Host: return t_(Text::RebootHost);
    case Restart::ShutDown: return t_(Text::ShutdownHost);
    }
    return "";
}

const char* Screen::restart_detail(Restart restart) const {
    switch (restart) {
    case Restart::Klipper: return t_(Text::RestartKlipperDetail);
    case Restart::Firmware: return t_(Text::FirmwareRestartDetail);
    case Restart::Moonraker: return t_(Text::RestartMoonrakerDetail);
    case Restart::Screen: return t_(Text::RestartScreenDetail);
    case Restart::Host: return t_(Text::RebootHostDetail);
    case Restart::ShutDown: return t_(Text::ShutdownHostDetail);
    }
    return "";
}

bool Screen::may_restart(Restart restart) const {
    if (!live_ || (view_.updates && view_.updates->installing) || view_.is_pending(Action::ConfirmRestart)) return false;
    return can_restart(s_, restart) && (restart == Restart::Screen || !moving());
}

std::vector<Screen::HostReading> Screen::host_readings(const Host& host) const {
    std::vector<HostReading> result;
    result.push_back({&icon_processor_24, t_(Text::Cpu), std::to_string(std::lround(host.cpu)) + "%",
                      host.cores > 0 ? format(t_(Text::CpuCores), {{"count", std::to_string(host.cores)}}) : ""});
    if (host.memory_total > 0) {
        result.push_back({&icon_chart_bars_24, t_(Text::Memory), gigabytes(host.memory_used) + " GB",
                          format(t_(Text::OfGigabytes), {{"total", gigabytes(host.memory_total)}})});
    }
    if (host.temperature) {
        result.push_back({&icon_thermometer_half_24, t_(Text::Temperature), degrees(*host.temperature), t_(Text::Cpu)});
    }
    const long hours = static_cast<long>(host.uptime / 3600);
    result.push_back({&icon_history_24, t_(Text::Uptime),
                      hours < 24 ? format_duration(t_, host.uptime)
                                 : format(t_(Text::DaysHours), {{"days", std::to_string(hours / 24)},
                                                                {"hours", std::to_string(hours % 24)}}),
                      ""});
    if (host.disk_total > 0) {
        result.push_back({&icon_save_24, t_(Text::FreeSpace), gigabytes(host.disk_free) + " GB",
                          format(t_(Text::OfGigabytes), {{"total", gigabytes(host.disk_total)}})});
    }
    if (host.power) {
        HostReading power{&icon_bolt_24, t_(Text::Power), t_(Text::PowerOk), t_(Text::PowerOkDetail)};
        switch (*host.power) {
        case HostPower::Good: break;
        case HostPower::WasLow: power.detail = t_(Text::PowerWasLow); break;
        case HostPower::Low:
            power = {power.icon, power.label, t_(Text::PowerLow), t_(Text::PowerLowDetail), kCautionText};
            break;
        case HostPower::Throttled:
            power = {power.icon, power.label, t_(Text::PowerThrottled), t_(Text::CpuSlowed), kCautionText};
            break;
        }
        result.push_back(std::move(power));
    }
    return result;
}

void Screen::host_tile(const Rect& r, const HostReading& reading) {
    card(r);
    const int middle = r.y + r.h / 2;
    const int room = r.w - 26;
    p_.icon(r.x + 13, middle - 27 - kIcon / 2, *reading.icon, reading.color);
    p_.text(r.x + 45, middle - 27, reading.label, kBody, at_most(room - 32));
    p_.text(r.x + 13, middle + 2, reading.value, kValue, colored(reading.color, room));
    if (!reading.detail.empty()) p_.text(r.x + 13, middle + 28, reading.detail, kBody, muted(room));
}

void Screen::system() {
    constexpr int kButton = 56;
    const Rect area = subpage(t_(Text::System));
    const Host none;
    const Host& host = view_.host ? *view_.host : none;

    const int back = natural_width({t_(Text::Back), {Action::Back}, &icon_back_24});
    const int room = body_.w - back - 16 - kTitle.width(t_(Text::System)) - 2 * kGap;
    p_.text(body_.right(), body_.y + 22, has_active_job(s_) ? t_(Text::UpdatesWait) : host.model, kBody,
            {kWhite, LV_OPA_COVER, Align::Right, room});

    const int buttons_y = area.bottom() - 2 * kButton - kGap;
    const Rect top{area.x, area.y, area.w, buttons_y - kGap - area.y};
    if (host.loaded) {
        const std::vector<HostReading> readings = host_readings(host);
        const std::size_t columns = readings.size() == 4 ? 2 : 3;
        const std::size_t lines = (readings.size() + columns - 1) / columns;
        const double step = (top.h + kGap) / static_cast<double>(lines);
        for (std::size_t line = 0; line < lines; ++line) {
            const std::size_t first = line * columns;
            const std::size_t count = std::min(columns, readings.size() - first);
            const int y = top.y + round(step * static_cast<double>(line));
            const int height = top.y + round(step * static_cast<double>(line + 1)) - kGap - y;
            const std::vector<Rect> places = cells(top.x, y, top.w, height, std::vector<double>(count, 1));
            for (std::size_t i = 0; i < count; ++i) host_tile(places[i], readings[first + i]);
        }
    } else {
        card(top);
        message(top, t_(Text::LoadingHost));
    }

    constexpr Restart kRestarts[] = {Restart::Klipper, Restart::Firmware, Restart::Moonraker,
                                     Restart::Screen,  Restart::Host,     Restart::ShutDown};
    for (int i = 0; i < 6; ++i) {
        const Rect r = cells(area.x, buttons_y + i / 3 * (kButton + kGap), area.w, kButton,
                             {1, 1, 1})[static_cast<std::size_t>(i % 3)];
        const Restart restart = kRestarts[i];
        button(r, {restart_label(restart), {Action::AskRestart, static_cast<int>(restart)}, nullptr,
                   restart == Restart::ShutDown ? ButtonKind::Danger : ButtonKind::Neutral, may_restart(restart),
                   &kChip});
    }
}

} // namespace alabaster_screen::ui
