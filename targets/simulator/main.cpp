// Renders a profile to PNG from fixture files, without hardware or a printer.
//
//   alabaster-screen-sim [--screen auto|<profile>] [--size 296x128] [--depth mono|grey|color]
//                        [--lang nb] [--scale 3] [--out out] fixtures/*.json
//
// The touchscreen states are in fixtures/touch: --size 800x480 --depth color --scale 1.

#include "png.hpp"

#include "alabaster_screen/printer_state.hpp"
#include "alabaster_screen/text.hpp"
#include "alabaster_screen/ui/profile.hpp"

#include <ArduinoJson.h>
#include <lvgl.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace alabaster_screen;

namespace {

struct Options {
    std::string screen = "auto";
    ui::DisplayInfo display{296, 128, ui::ColorDepth::Mono, true};
    std::string language = "en";
    int scale = 3;
    std::filesystem::path out = "out";
    std::vector<std::filesystem::path> fixtures;
};

std::vector<std::uint32_t> g_frame;
int g_width = 0;

void flush(lv_display_t* display, const lv_area_t* area, std::uint8_t* pixels) {
    const int w = lv_area_get_width(area);
    for (int y = area->y1; y <= area->y2; ++y) {
        for (int x = area->x1; x <= area->x2; ++x) {
            std::uint32_t value;
            std::memcpy(&value, pixels + ((y - area->y1) * w + (x - area->x1)) * 4, 4);
            g_frame[static_cast<std::size_t>(y) * g_width + x] = value;
        }
    }
    lv_display_flush_ready(display);
}

Availability parse_availability(const char* value) {
    const std::string v = value ? value : "ready";
    if (v == "connecting") return Availability::MoonrakerConnecting;
    if (v == "reconnecting") return Availability::MoonrakerReconnecting;
    if (v == "klipper_starting") return Availability::KlipperStarting;
    if (v == "shutdown") return Availability::KlipperShutdown;
    if (v == "error") return Availability::KlipperError;
    return Availability::Ready;
}

std::optional<ui::Action> parse_action(const char* value) {
    if (value == nullptr) return std::nullopt;
    const std::string v = value;
    if (v == "pause") return ui::Action::Pause;
    if (v == "resume") return ui::Action::Resume;
    if (v == "confirm_cancel") return ui::Action::ConfirmCancel;
    if (v == "firmware_restart") return ui::Action::FirmwareRestart;
    if (v == "cooldown") return ui::Action::Cooldown;
    return std::nullopt;
}

ui::Page parse_page(const std::string& value) { return value == "heat" ? ui::Page::Heat : ui::Page::Home; }

/**
 * Expands a fixture's `temperature_history`, `{"extruder": [[seconds, degrees], ...]}`,
 * into the reading a second Moonraker's temperature store would hold.
 */
TemperatureHistory parse_history(JsonObjectConst keyframes) {
    JsonDocument store;
    for (JsonPairConst entry : keyframes) {
        const std::string object = entry.key().c_str();
        JsonArray values = store[object]["temperatures"].to<JsonArray>();
        const auto frames = entry.value().as<JsonArrayConst>();
        for (std::size_t i = 1; i < frames.size(); ++i) {
            const int from = frames[i - 1][0], to = frames[i][0];
            const double a = frames[i - 1][1], b = frames[i][1];
            for (int second = from; second < to; ++second) values.add(a + (b - a) * (second - from) / (to - from));
        }
    }
    TemperatureHistory history;
    history.load(store.as<JsonObjectConst>());
    return history;
}

ui::Thumbnail read_thumbnail(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return ui::Thumbnail::decode_png(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
}

bool parse_args(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : std::string(); };
        if (arg == "--screen") {
            options.screen = next();
        } else if (arg == "--size") {
            if (std::sscanf(next().c_str(), "%dx%d", &options.display.width, &options.display.height) != 2) return false;
        } else if (arg == "--depth") {
            const std::string depth = next();
            options.display.depth = depth == "mono"   ? ui::ColorDepth::Mono
                                    : depth == "grey" ? ui::ColorDepth::Grey
                                                      : ui::ColorDepth::Color;
            options.display.slow_refresh = depth != "color";
        } else if (arg == "--lang") {
            options.language = next();
        } else if (arg == "--scale") {
            options.scale = std::max(1, std::atoi(next().c_str()));
        } else if (arg == "--out") {
            options.out = next();
        } else if (!arg.empty() && arg[0] == '-') {
            return false;
        } else {
            options.fixtures.emplace_back(arg);
        }
    }
    return !options.fixtures.empty();
}

} // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parse_args(argc, argv, options)) {
        std::cerr << "usage: alabaster-screen-sim [--screen auto|<profile>] [--size WxH] [--depth mono|grey|color]\n"
                     "                            [--lang code] [--scale n] [--out dir] fixture.json...\n";
        return 2;
    }

    const ui::ProfileChoice choice = ui::choose_profile(options.display, options.screen);
    if (choice.profile == nullptr) {
        std::cerr << choice.reason << "\n";
        return 1;
    }
    std::cout << "profile " << choice.profile->id << " (" << choice.reason << ")\n";

    lv_init();
    const int w = options.display.width;
    const int h = options.display.height;
    g_width = w;
    g_frame.assign(static_cast<std::size_t>(w) * h, 0);
    std::vector<std::uint8_t> buffer(static_cast<std::size_t>(w) * h * 4);
    lv_display_t* display = lv_display_create(w, h);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_buffers(display, buffer.data(), nullptr, static_cast<std::uint32_t>(buffer.size()),
                           LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, flush);
    if (options.display.depth != ui::ColorDepth::Color) lv_display_set_antialiasing(display, false);

    const Strings strings(options.language);
    auto profile = choice.profile->create();
    profile->attach(lv_display_get_screen_active(display), strings, [](ui::Action, int) {});

    std::filesystem::create_directories(options.out);
    const auto presets = default_presets();

    for (const auto& path : options.fixtures) {
        std::ifstream file(path);
        std::stringstream content;
        content << file.rdbuf();
        JsonDocument fixture;
        if (deserializeJson(fixture, content.str())) {
            std::cerr << path << ": not valid JSON\n";
            return 1;
        }

        PrinterState state;
        apply_status(state, fixture["status"]);
        if (fixture["metadata"].is<JsonObjectConst>()) {
            state.metadata = parse_metadata(fixture["metadata"]);
            state.metadata_for = state.filename;
        }

        if (fixture["settings"].is<JsonObjectConst>()) apply_settings(state, fixture["settings"]);
        state.last_job = parse_last_job(fixture["last_job"]);
        const TemperatureHistory history = parse_history(fixture["temperature_history"]);
        ui::Thumbnail thumbnail;
        if (fixture["thumbnail"].is<const char*>()) {
            thumbnail = read_thumbnail(path.parent_path() / fixture["thumbnail"].as<const char*>());
            if (thumbnail.empty()) {
                std::cerr << path << ": could not read the thumbnail\n";
                return 1;
            }
        }

        ui::ScreenView view;
        view.temperatures = &history;
        view.thumbnail = thumbnail.empty() ? nullptr : &thumbnail;
        view.clock = fixture["clock"] | "";
        view.last_job_time = fixture["last_job_time"] | "";
        view.last_job_today = fixture["last_job_today"] | false;
        view.page = parse_page(fixture["page"] | "home");
        if (fixture["keypad"].is<JsonObjectConst>()) {
            const std::string heater = fixture["keypad"]["heater"] | "extruder";
            view.keypad = ui::Keypad{heater == "bed" ? ui::HeaterId::Bed : ui::HeaterId::Extruder,
                                     fixture["keypad"]["digits"] | ""};
        }
        view.state = &state;
        view.availability = parse_availability(fixture["availability"]);
        view.printer_name = fixture["printer_name"] | "frankenforge";
        view.moonraker_address = fixture["moonraker_address"] | "frankenforge.local:7125";
        view.device_address = fixture["device_address"] | "";
        view.finish_clock = fixture["finish_clock"] | "";
        view.presets = &presets;
        if (fixture["active_preset"].is<int>()) view.active_preset = fixture["active_preset"].as<int>();
        const std::string overlay = fixture["overlay"] | "none";
        view.overlay = overlay == "confirm_cancel"  ? ui::Overlay::ConfirmCancel
                       : overlay == "confirm_start" ? ui::Overlay::ConfirmStart
                       : overlay == "confirm_stop"  ? ui::Overlay::ConfirmEmergencyStop
                                                    : ui::Overlay::None;
        view.pending = parse_action(fixture["pending"]);

        profile->show(view);
        lv_obj_invalidate(lv_display_get_screen_active(display));
        lv_refr_now(display);

        const int s = options.scale;
        std::vector<std::uint8_t> rgb(static_cast<std::size_t>(w) * s * h * s * 3);
        for (int y = 0; y < h * s; ++y) {
            for (int x = 0; x < w * s; ++x) {
                const std::uint32_t p = g_frame[static_cast<std::size_t>(y / s) * w + x / s];
                std::uint8_t r = (p >> 16) & 0xFF, g = (p >> 8) & 0xFF, b = p & 0xFF;
                if (options.display.depth == ui::ColorDepth::Mono) {
                    // What the panel shows: every pixel is ink or paper.
                    const int luminance = (r * 299 + g * 587 + b * 114) / 1000;
                    r = g = b = luminance < 128 ? 0 : 255;
                }
                std::uint8_t* out = &rgb[(static_cast<std::size_t>(y) * w * s + x) * 3];
                out[0] = r;
                out[1] = g;
                out[2] = b;
            }
        }
        const auto target = options.out / (path.stem().string() + "-" + std::to_string(w) + "x" +
                                           std::to_string(h) + "-" + strings.code() + ".png");
        if (!simulator::write_png(target.string(), w * s, h * s, rgb)) {
            std::cerr << "could not write " << target << "\n";
            return 1;
        }
        std::cout << target.string() << "\n";
    }
    return 0;
}
