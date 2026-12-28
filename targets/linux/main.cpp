// AlabasterScreen for a touchscreen on a Linux host.
//
//   alabaster-screen [--config .AlabasterScreen.conf]
//   alabaster-screen --config ... --screenshot out.png [--size 800x480] [--seconds 5]
//
//   alabaster-screen --config ... --build-log /dev/fd/3
//
// The second form needs no screen: it connects, waits, and saves what the
// screen would show. The third shows the output of a running build, read from
// that file, until it ends; launch.sh uses it to compile an update.

#include "controller.hpp"
#include "hardware.hpp"
#include "http.hpp"
#include "network.hpp"
#include "websocket.hpp"

#include "../common/png.hpp"

#include "alabaster_screen/build_log.hpp"
#include "alabaster_screen/config.hpp"
#include "alabaster_screen/session.hpp"
#include "alabaster_screen/text.hpp"
#include "alabaster_screen/ui/profile.hpp"

#include <fcntl.h>
#include <lvgl.h>
#include <poll.h>
#include <unistd.h>

#include <sys/stat.h>

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace alabaster_screen;

namespace {

struct Options {
    std::string config;
    std::string screenshot;
    std::string build_log;
    int width = 800;
    int height = 480;
    int seconds = 5;
};

volatile std::sig_atomic_t g_quit = 0;

bool parse_args(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (i + 1 >= argc) return false;
        const char* value = argv[++i];
        if (arg == "--config") {
            options.config = value;
        } else if (arg == "--screenshot") {
            options.screenshot = value;
        } else if (arg == "--build-log") {
            options.build_log = value;
        } else if (arg == "--size") {
            if (std::sscanf(value, "%dx%d", &options.width, &options.height) != 2) return false;
        } else if (arg == "--seconds") {
            options.seconds = std::atoi(value);
        } else {
            return false;
        }
    }
    return true;
}

Config read_config(const std::string& path) {
    std::stringstream text;
    if (!path.empty()) {
        std::ifstream file(path);
        if (file) {
            text << file.rdbuf();
        } else {
            std::cerr << path << ": not readable, using the defaults\n";
        }
    }
    Config config = parse_config(text.str());
    for (const std::string& warning : config.warnings) std::cerr << path << ": " << warning << "\n";
    return config;
}

/** Without this a power cut can undo a rename that has already succeeded. */
void sync_folder_of(const std::string& path) {
    const std::string folder = path.substr(0, path.rfind('/') + 1);
    const int descriptor = open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (descriptor < 0 || fsync(descriptor) != 0) std::cerr << folder << ": " << std::strerror(errno) << "\n";
    if (descriptor >= 0) close(descriptor);
}

/** Replaces the file in one step, so a power cut leaves the old one or the new one. */
bool save_config(const std::string& path, const app::Settings::Edit& edit) {
    char* resolved = path.empty() ? nullptr : realpath(path.c_str(), nullptr);
    if (resolved == nullptr) return false;
    const std::string target = resolved;
    std::free(resolved);
    std::ifstream file(target);
    std::stringstream before;
    before << file.rdbuf();
    struct stat info{};
    if (!file || stat(target.c_str(), &info) != 0) return false;
    const auto text = edit(before.str());
    if (!text) return false;

    const std::string next = target + ".new";
    unlink(next.c_str());
    const int output = open(next.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, info.st_mode & 0777);
    if (output < 0) return false;
    const bool written = write(output, text->data(), text->size()) == static_cast<ssize_t>(text->size()) &&
                         fsync(output) == 0;
    close(output);
    if (written && rename(next.c_str(), target.c_str()) == 0) {
        sync_folder_of(target);
        return true;
    }
    unlink(next.c_str());
    return false;
}

std::string system_language() {
    for (const char* name : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
        const char* value = std::getenv(name);
        if (value != nullptr && *value != '\0') return value;
    }
    return "en";
}

/** The size of a display after turning it. */
ui::DisplayInfo turned(const ui::DisplayInfo& display, int rotation) {
    const bool sideways = rotation == 90 || rotation == 270;
    return sideways ? ui::DisplayInfo{display.height, display.width} : display;
}

struct Screen {
    lv_display_t* display = nullptr;
    /** Its size before rotation. */
    ui::DisplayInfo panel{};
    const ui::ProfileInfo* profile = nullptr;
    std::unique_ptr<app::Touch> touch;
    std::vector<std::uint32_t> pixels; // screenshots only
};

bool open_memory_screen(const Options& options, const Config& config, Screen& screen) {
    const ui::ProfileChoice choice = ui::choose_profile({options.width, options.height}, config.screen);
    if (choice.profile == nullptr) {
        std::cerr << choice.reason << "\n";
        return false;
    }
    lv_tick_set_cb([] {
        timespec now{};
        clock_gettime(CLOCK_MONOTONIC, &now);
        return static_cast<std::uint32_t>(now.tv_sec * 1000 + now.tv_nsec / 1000000);
    });
    screen.profile = choice.profile;
    screen.panel = turned({options.width, options.height}, config.rotation);
    screen.pixels.resize(static_cast<std::size_t>(options.width) * options.height);
    screen.display = lv_display_create(options.width, options.height);
    lv_display_set_color_format(screen.display, LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_buffers(screen.display, screen.pixels.data(), nullptr,
                           static_cast<std::uint32_t>(screen.pixels.size() * 4), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(screen.display,
                            [](lv_display_t* display, const lv_area_t*, std::uint8_t*) { lv_display_flush_ready(display); });
    return true;
}

bool open_real_screen(const Config& config, Screen& screen) {
    const auto framebuffers = app::find_framebuffers();
    if (framebuffers.empty()) {
        std::cerr << "no usable screen: no framebuffer in /dev. Is the display connected and switched on?\n";
        return false;
    }
    std::string reason;
    for (const app::Framebuffer& framebuffer : framebuffers) {
        const ui::DisplayInfo panel{framebuffer.width, framebuffer.height};
        const ui::ProfileChoice choice = ui::choose_profile(turned(panel, config.rotation), config.screen);
        reason = framebuffer.path + ": " + choice.reason;
        if (choice.profile == nullptr) continue;
        if (framebuffer.bits_per_pixel != 16 && framebuffer.bits_per_pixel != 24 && framebuffer.bits_per_pixel != 32) {
            reason = framebuffer.path + ": unsupported colour depth " + std::to_string(framebuffer.bits_per_pixel);
            continue;
        }
        std::cerr << reason << ", layout " << choice.profile->id << "\n";
        screen.profile = choice.profile;
        screen.panel = panel;
        screen.display = app::open_framebuffer(framebuffer, config.rotation);
        screen.touch = std::make_unique<app::Touch>(screen.display, framebuffer.width, framebuffer.height);
        return true;
    }
    std::cerr << reason << "\n";
    return false;
}

std::shared_ptr<const ui::Thumbnail> fetch_snapshot(const PrinterEntry& printer, const Webcam& camera,
                                                    ui::DisplayInfo room) {
    const auto target = app::camera_target(printer, camera.snapshot_url);
    const auto jpeg = target ? app::http_get(*target) : std::nullopt;
    if (!jpeg) return nullptr;
    auto picture = ui::decode_jpeg(reinterpret_cast<const std::uint8_t*>(jpeg->data()), jpeg->size(), room.width,
                                   room.height, camera.orientation);
    return picture.empty() ? nullptr : std::make_shared<const ui::Thumbnail>(std::move(picture));
}

/** False when the output cannot be read. */
bool show_build(const std::string& path, ui::Profile& profile) {
    const int output = open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (output < 0) {
        std::cerr << path << ": " << std::strerror(errno) << "\n";
        return false;
    }
    BuildLog log;
    bool ended = false;
    while (!g_quit && !ended) {
        profile.show_build(log);
        lv_timer_handler();
        pollfd wait{output, POLLIN, 0};
        poll(&wait, 1, 100);
        char buffer[4096];
        const ssize_t size = read(output, buffer, sizeof buffer);
        if (size > 0) log.add({buffer, static_cast<std::size_t>(size)});
        ended = size == 0 || (size < 0 && errno != EAGAIN && errno != EINTR);
    }
    close(output);
    profile.show_build(log);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parse_args(argc, argv, options)) {
        std::cerr << "usage: alabaster-screen [--config file] [--screenshot out.png [--size WxH] [--seconds n]]"
                     " [--build-log file]\n";
        return 2;
    }
    const Config config = read_config(options.config);
    const PrinterEntry printer = config.printers.empty() ? PrinterEntry{} : config.printers.front();
    Strings strings(config.language.empty() ? system_language() : config.language);

    lv_init();
    Screen screen;
    const bool live = options.screenshot.empty();
    if (!(live ? open_real_screen(config, screen) : open_memory_screen(options, config, screen))) return 1;
    std::unique_ptr<app::Console> console;
    if (live) console = std::make_unique<app::Console>();

    struct sigaction action {};
    action.sa_handler = [](int) { g_quit = 1; };
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);

    const auto save_screenshot = [&] {
        lv_refr_now(screen.display);
        if (write_png(options.screenshot, options.width, options.height, screen.pixels)) return true;
        std::cerr << "could not write " << options.screenshot << "\n";
        return false;
    };

    const auto profile = screen.profile->create();
    if (!options.build_log.empty()) {
        profile->attach(lv_display_get_screen_active(screen.display), strings, [](ui::Action, int) {});
        return show_build(options.build_log, *profile) && (live || save_screenshot()) ? 0 : 1;
    }

    app::WebSocket socket(printer.moonraker_host, printer.moonraker_port);
    ClientIdentity identity;
    identity.version = ALABASTER_SCREEN_VERSION;
    identity.api_key = printer.moonraker_api_key;
    Session session(socket, identity);

    app::Settings settings;
    settings.rotation = config.rotation;
    settings.invert_z = config.invert_z;
    settings.startup_animation = config.startup_animation;
    settings.confirm_temperature = config.confirm_temperature;
    settings.home_view = config.home_view;
    settings.quick_controls = config.quick_controls;
    settings.clock_minutes = config.clock_minutes;
    settings.update_check_days = config.update_check_days;
    settings.update_install_minutes = config.update_install_minutes;
    settings.graph = config.graph;
    settings.mesh_3d = config.mesh_3d;
    settings.save = [&](const app::Settings::Edit& edit) {
        const bool saved = save_config(options.config, edit);
        if (!saved) std::cerr << "could not save " << options.config << "\n";
        return saved;
    };
    settings.use_language = [&](const std::string& code) { strings = Strings(code); };
    settings.rotate = [&](int degrees) { app::rotate(screen.display, degrees); };
    settings.can_rotate = [&](int degrees) {
        return ui::choose_profile(turned(screen.panel, degrees), config.screen).profile != nullptr;
    };
    app::Controller controller(
        session, printer, config.presets, strings, *profile,
        [&](const std::string& path) {
            return std::async(std::launch::async, app::http_get, app::moonraker_target(printer, app::gcode_url(path)));
        },
        [&](const Webcam& camera, ui::DisplayInfo room) {
            return std::async(std::launch::async, fetch_snapshot, printer, camera, room);
        },
        std::move(settings), app::computer_network());
    profile->attach(lv_display_get_screen_active(screen.display), strings,
                    [&](ui::Action tapped, int argument) { controller.on_action(tapped, argument); });

    if (live && config.startup_animation) profile->show_startup();
    const std::time_t started = std::time(nullptr);
    while (!g_quit && (live || std::time(nullptr) - started < options.seconds)) {
        socket.service();
        if (lv_display_get_inactive_time(screen.display) < 1000) controller.touched();
        controller.tick(std::time(nullptr));
        const std::uint32_t idle = std::min<std::uint32_t>(lv_timer_handler(), 100);
        // A negative descriptor is skipped, which leaves a plain sleep.
        pollfd wait{socket.fd(), socket.events(), 0};
        poll(&wait, 1, static_cast<int>(idle));
    }

    return live || save_screenshot() ? 0 : 1;
}
