// Renders a profile to PNG from fixture files, without hardware or a printer.
//
//   alabaster-screen-sim [--screen auto|<profile>] [--size 800x480] [--lang nb]
//                        [--out out] fixtures/*.json

#include "../common/png.hpp"

#include "alabaster_screen/printer_state.hpp"
#include "alabaster_screen/text.hpp"
#include "alabaster_screen/ui/profile.hpp"

#include <ArduinoJson.h>
#include <lvgl.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace alabaster_screen;

namespace {

struct Options {
    std::string screen = "auto";
    ui::DisplayInfo display{800, 480};
    std::string language = "en";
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
    if (v == "start_z") return ui::Action::StartZCalibration;
    if (v == "power_on") return ui::Action::TogglePower;
    if (v == "cooldown") return ui::Action::Cooldown;
    if (v == "measure_screws") return ui::Action::MeasureScrews;
    if (v == "start_screws") return ui::Action::StartScrews;
    return std::nullopt;
}

ui::Page parse_page(const std::string& value) {
    const std::pair<const char*, ui::Page> pages[] = {
        {"heat", ui::Page::Heat}, {"graph_fullscreen", ui::Page::GraphFullscreen},         {"move", ui::Page::Move},       {"filament", ui::Page::Filament},
        {"files", ui::Page::Files},       {"camera", ui::Page::Camera},       {"more", ui::Page::More},       {"tune", ui::Page::Tune},
        {"spools", ui::Page::Spools},     {"file", ui::Page::FileDetails}, {"folders", ui::Page::Folders},
        {"outputs", ui::Page::Outputs},   {"macros", ui::Page::Macros},   {"mesh", ui::Page::BedMesh},
        {"mesh_profiles", ui::Page::MeshProfiles}, {"mesh_fullscreen", ui::Page::MeshFullscreen}, {"settings", ui::Page::Settings}, {"z_offset", ui::Page::ZOffset},
        {"updates", ui::Page::Updates},   {"system", ui::Page::System},
        {"power", ui::Page::Power},       {"console", ui::Page::Console},   {"network", ui::Page::Network},
        {"clock", ui::Page::Clock},
        {"bed_screws", ui::Page::BedScrews}, {"bed_screws_paper", ui::Page::BedScrewsPaper},
        {"input_shaper", ui::Page::InputShaper}, {"shaper_axis", ui::Page::ShaperAxis},
        {"limits", ui::Page::Limits},
        {"notices", ui::Page::Notices}, {"notice", ui::Page::NoticeDetails},
        {"history", ui::Page::History}, {"past_print", ui::Page::PastPrint},
    };
    for (const auto& [name, page] : pages) {
        if (value == name) return page;
    }
    return ui::Page::Home;
}

/**
 * Expands a fixture's `temperature_history`, `{"extruder": [[seconds, degrees], ...]}`,
 * into the reading a second Moonraker's temperature store would hold.
 */
TemperatureHistory parse_history(JsonObjectConst temperatures, JsonObjectConst powers) {
    JsonDocument store;
    const auto expand = [&](JsonPairConst entry, const char* name) {
        const std::string object = entry.key().c_str();
        JsonArray values = store[object][name].to<JsonArray>();
        const auto frames = entry.value().as<JsonArrayConst>();
        for (std::size_t i = 1; i < frames.size(); ++i) {
            const int from = frames[i - 1][0], to = frames[i][0];
            const double a = frames[i - 1][1], b = frames[i][1];
            for (int second = from; second < to; ++second) values.add(a + (b - a) * (second - from) / (to - from));
        }
    };
    for (JsonPairConst entry : temperatures) expand(entry, "temperatures");
    for (JsonPairConst entry : powers) expand(entry, "powers");
    TemperatureHistory history;
    history.load(store.as<JsonObjectConst>());
    return history;
}

std::vector<char> read_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

ui::Thumbnail read_thumbnail(const std::filesystem::path& path) {
    const std::vector<char> bytes = read_file(path);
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
        } else if (arg == "--lang") {
            options.language = next();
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
        std::cerr << "usage: alabaster-screen-sim [--screen auto|<profile>] [--size WxH] [--lang code]\n"
                     "                            [--out dir] fixture.json...\n";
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

    const Strings strings(options.language);
    auto profile = choice.profile->create();
    profile->attach(lv_display_get_screen_active(display), strings, [](ui::Action, int) {});

    std::filesystem::create_directories(options.out);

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
        std::vector<std::string> objects;
        for (JsonPairConst entry : fixture["status"].as<JsonObjectConst>()) {
            objects.emplace_back(entry.key().c_str());
        }
        apply_objects(state, objects);
        apply_status(state, fixture["status"]);
        if (fixture["metadata"].is<JsonObjectConst>()) {
            state.metadata = parse_metadata(fixture["metadata"]);
            state.metadata_for = state.filename;
        }

        if (fixture["settings"].is<JsonObjectConst>()) apply_settings(state, fixture["settings"]);
        state.last_job = parse_last_job(fixture["last_job"]);
        if (fixture["measuring"].is<int>()) {
            begin_measuring(state.shaper, static_cast<ShaperAxes>(fixture["measuring"].as<int>()));
        }
        for (JsonVariantConst reply : fixture["replies"].as<JsonArrayConst>()) {
            const std::string line = reply | "";
            apply_shaper_reply(state.shaper, line);
            if (state.screw_round) apply_screw_reply(*state.screw_round, line);
        }
        std::vector<Notice> notices = state.warnings;
        for (const Notice& notice : parse_moonraker_warnings(fixture["server_info"])) notices.push_back(notice);
        PrintHistory past;
        past.loaded = fixture["history"].is<JsonObjectConst>();
        past.prints = parse_history(fixture["history"]["jobs"]);
        past.total_prints = fixture["history"]["job_totals"]["total_jobs"] | 0;
        past.total_time = fixture["history"]["job_totals"]["total_print_time"] | 0.0;
        past.total_filament = fixture["history"]["job_totals"]["total_filament_used"] | 0.0;
        state.spoolman = fixture["spools"].is<JsonArrayConst>();
        std::vector<Spool> spools;
        for (JsonObjectConst entry : fixture["spools"].as<JsonArrayConst>()) {
            if (auto spool = parse_spool(entry)) spools.push_back(*spool);
        }
        if (fixture["spool"].is<int>()) state.spool = spools.at(fixture["spool"].as<std::size_t>());
        const Folder folder = parse_folder(fixture["folder"]["path"] | "", fixture["folder"]);
        const Folder recent = parse_folder("", fixture["recent"]);
        const TemperatureHistory history = parse_history(fixture["temperature_history"], fixture["power_history"]);
        ui::Thumbnail thumbnail;
        if (fixture["thumbnail"].is<const char*>()) {
            thumbnail = read_thumbnail(path.parent_path() / fixture["thumbnail"].as<const char*>());
            if (thumbnail.empty()) {
                std::cerr << path << ": could not read the thumbnail\n";
                return 1;
            }
        }

        std::map<std::string, ui::Thumbnail> card_pictures;
        for (const GcodeFile& file : recent.files) {
            if (file.metadata.thumbnail.empty()) continue;
            const auto own = path.parent_path() / file.metadata.thumbnail;
            card_pictures[ui::card_picture_key(file)] = std::filesystem::exists(own) ? read_thumbnail(own) : thumbnail;
        }

        std::vector<Preset> presets = default_presets();
        for (JsonObjectConst entry : fixture["more_presets"].as<JsonArrayConst>()) {
            Preset preset;
            preset.name = entry["name"] | "";
            if (entry["extruder"].is<int>()) preset.extruder = entry["extruder"].as<int>();
            if (entry["heater_bed"].is<int>()) preset.bed = entry["heater_bed"].as<int>();
            presets.push_back(std::move(preset));
        }

        Updates updates;
        if (const auto entry = fixture["updates"].as<JsonObjectConst>()) {
            updates.loaded = true;
            updates.sources = parse_update_sources(entry["version_info"]);
            updates.checking = entry["checking"] | "";
            for (JsonVariantConst id : entry["queue"].as<JsonArrayConst>()) updates.queue.push_back(id.as<std::string>());
            for (JsonPairConst check : entry["checked"].as<JsonObjectConst>()) {
                updates.checked[check.key().c_str()] = check.value().as<bool>();
            }
            updates.installing_id = entry["installing"] | "";
            updates.installing = !updates.installing_id.empty();
            updates.output = entry["output"] | "";
        }
        if (const auto notice = update_notice(updates)) notices.push_back(*notice);
        for (const Notice& notice : parse_announcements(fixture["announcements"])) notices.push_back(notice);

        Host host;
        if (const auto entry = fixture["host"].as<JsonObjectConst>()) {
            apply_host_stats(host, entry["proc_stats"]);
            apply_system_info(host, entry["system_info"]);
            host.disk_free = entry["disk_usage"]["free"] | 0.0;
            host.disk_total = entry["disk_usage"]["total"] | 0.0;
        }

        std::vector<PowerDevice> power_devices;
        for (JsonVariantConst entry : fixture["power_devices"].as<JsonArrayConst>()) {
            if (auto device = parse_power_device(entry)) power_devices.push_back(*device);
        }
        ConsoleLog console;
        console.load(fixture["gcode_store"]);

        ui::NetworkView network;
        if (const auto entry = fixture["network"].as<JsonObjectConst>()) {
            network.network.loaded = true;
            network.network.hostname = "frankenforge";
            network.network.address = entry["address"] | "";
            network.network.wireless = entry["wireless"] | false;
            network.network.managed = entry["wifi_list"].is<const char*>();
            network.network.has_wifi = network.network.managed;
            network.network.wifi = parse_wifi_list(entry["wifi_list"] | "");
            for (WifiNetwork& wifi : network.network.wifi) wifi.saved = entry["saved"][wifi.ssid] | "";
            network.searching = entry["searching"] | false;
            network.joining = entry["joining"] | "";
        }

        ui::ScreenView view;
        view.power_devices = &power_devices;
        view.console = &console;
        view.network = &network;
        view.notices = &notices;
        view.history = &past;
        const auto open_notice = fixture["notice_place"] | std::size_t{0};
        if (open_notice < notices.size()) view.choices.notice = notices[open_notice].id;
        view.choices.past_print = fixture["past_print"] | "";
        view.choices.shaper_axis = fixture["shaper_axis"] | std::size_t{0};
        view.clock_time = [](double time) {
            const int minutes = static_cast<int>(time / 60) % (24 * 60);
            char text[8];
            std::snprintf(text, sizeof text, "%02d:%02d", minutes / 60, minutes % 60);
            return std::string(text);
        };
        view.choices.power_device = fixture["power_device"] | "";
        view.choices.network = fixture["chosen_network"] | "";
        if (const auto typing = fixture["typing"].as<JsonObjectConst>()) {
            view.typing.emplace();
            view.typing->text = typing["text"] | "";
            view.typing->refused = typing["refused"] | false;
            if (typing["password"] | false) view.typing->purpose = ui::Typing::Purpose::WifiPassword;
            const std::string keys = typing["keys"] | "upper";
            view.typing->keys = keys == "lower"     ? ui::KeySet::Lower
                                : keys == "symbols" ? ui::KeySet::Symbols
                                                    : ui::KeySet::Upper;
        }
        view.temperatures = &history;
        view.thumbnail = thumbnail.empty() ? nullptr : &thumbnail;
        view.clock = fixture["clock"] | "";
        view.date = fixture["date"] | "";
        view.open_result = fixture["open_result"] | false;
        view.last_job_time = fixture["last_job_time"] | "";
        view.last_job_today = fixture["last_job_today"] | false;
        view.page = parse_page(fixture["page"] | "home");
        if (fixture["keypad"].is<JsonObjectConst>()) {
            const std::string heater = fixture["keypad"]["heater"] | "extruder";
            view.keypad = ui::Keypad{heater == "bed" ? ui::HeaterId::Bed : ui::HeaterId::Extruder,
                                     fixture["keypad"]["digits"] | "", {}};
            if (fixture["keypad"]["preset"].is<int>()) view.keypad->preset = fixture["keypad"]["preset"].as<std::size_t>();
        }
        if (fixture["preset_name"].is<const char*>()) view.preset_name = fixture["preset_name"].as<std::string>();
        view.state = &state;
        view.folder = &folder;
        if (fixture["recent"].is<JsonObjectConst>()) view.recent_files = &recent.files;
        view.card_pictures = &card_pictures;
        view.spools = &spools;
        view.updates = &updates;
        view.host = &host;
        view.choices.restart = static_cast<Restart>(fixture["restart"] | 0);
        view.choices.update = fixture["update"] | "";
        view.graph.minutes = fixture["graph"]["minutes"] | view.graph.minutes;
        view.graph.maximum = fixture["graph"]["maximum"] | 0;
        view.graph.power = fixture["graph"]["power"] | false;
        if (fixture["graph"]["show"].is<JsonArrayConst>()) {
            view.graph.show.emplace();
            for (JsonVariantConst name : fixture["graph"]["show"].as<JsonArrayConst>()) {
                view.graph.show->push_back(name.as<std::string>());
            }
        }
        view.startup_animation = fixture["startup_animation"] | true;
        view.confirm_temperature = fixture["confirm_temperature"] | true;
        if (fixture["hotend_target"].is<int>()) {
            view.choices.heating = {ui::Action::SetExtruderTarget, fixture["hotend_target"].as<int>()};
        }
        view.clock_minutes = fixture["clock_minutes"] | 10;
        const std::string home_view = fixture["home_view"] | "ready_check";
        for (HomeView choice : {HomeView::QuickControls, HomeView::RecentFiles}) {
            if (home_view == home_view_name(choice)) view.home_view = choice;
        }
        view.update_check_days = fixture["update_check_days"] | 1;
        view.update_install_minutes = fixture["update_install_minutes"] | 0;
        view.choices.file_from_home = fixture["file_from_home"] | false;
        view.rotation = fixture["rotation"] | 0;
        view.rotation_fits = {true, false, true, false};
        view.invert_z = fixture["invert_z"] | false;
        view.choices.file = fixture["file"] | "";
        view.choices.macro = fixture["macro"] | "";
        view.mesh_3d = fixture["mesh_3d"] | false;
        view.describe_time = [&](double time) {
            for (JsonObjectConst file : fixture["folder"]["files"].as<JsonArrayConst>()) {
                if (file["modified"] == time) return std::string(file["when"] | "");
            }
            for (JsonObjectConst job : fixture["history"]["jobs"].as<JsonArrayConst>()) {
                if (job["start_time"] == time) return std::string(job["when"] | "");
            }
            for (JsonObjectConst entry : fixture["announcements"].as<JsonArrayConst>()) {
                if (entry["date"] == time) return std::string(entry["when"] | "");
            }
            return std::string();
        };
        std::map<std::string, ui::Thumbnail> row_pictures;
        const int row_picture_size = profile->row_picture_size();
        for (const GcodeFile& file : folder.files) {
            if (!file.metadata.small_thumbnail.empty()) {
                row_pictures[ui::row_picture_key(file)] = thumbnail.scaled(row_picture_size, row_picture_size);
            }
        }
        for (const PastPrint& print : past.prints) {
            if (print.file_exists && !print.metadata.small_thumbnail.empty()) {
                row_pictures[ui::row_picture_key(print.file())] = thumbnail.scaled(row_picture_size, row_picture_size);
            }
        }
        view.row_pictures = &row_pictures;
        view.availability = parse_availability(fixture["availability"]);
        view.printer_name = fixture["printer_name"] | "frankenforge";
        if (fixture["camera"].is<JsonObjectConst>()) {
            view.camera.emplace();
            view.camera->failed = fixture["camera"]["failed"] | false;
            if (fixture["camera"]["picture"].is<const char*>()) {
                const auto bytes = read_file(path.parent_path() / fixture["camera"]["picture"].as<const char*>());
                const ui::DisplayInfo room = profile->camera_size();
                view.camera->picture = std::make_shared<const ui::Thumbnail>(
                    ui::decode_jpeg(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size(), room.width,
                                    room.height, {}));
                if (view.camera->picture->empty()) {
                    std::cerr << path << ": could not read the camera's picture\n";
                    return 1;
                }
            }
        }
        view.moonraker_address = fixture["moonraker_address"] | "frankenforge.local:7125";
        view.device_address = fixture["device_address"] | "";
        view.finish_clock = fixture["finish_clock"] | "";
        view.presets = &presets;
        if (fixture["active_preset"].is<int>()) view.active_preset = fixture["active_preset"].as<int>();
        const std::string overlay = fixture["overlay"] | "none";
        view.overlay = overlay == "confirm_cancel"  ? ui::Overlay::ConfirmCancel
                       : overlay == "confirm_start" ? ui::Overlay::ConfirmStart
                       : overlay == "print_again"   ? ui::Overlay::ConfirmRepeatPastPrint
                       : overlay == "remove_past_print" ? ui::Overlay::ConfirmRemovePastPrint
                       : overlay == "measure_shaper" ? ui::Overlay::ConfirmMeasureShaper
                       : overlay == "confirm_stop"  ? ui::Overlay::ConfirmEmergencyStop
                       : overlay == "confirm_delete" ? ui::Overlay::ConfirmDeleteFile
                       : overlay == "delete_preset"  ? ui::Overlay::ConfirmDeletePreset
                       : overlay == "presets"        ? ui::Overlay::Presets
                       : overlay == "languages"      ? ui::Overlay::Languages
                       : overlay == "home_views"     ? ui::Overlay::HomeViews
                       : overlay == "confirm_update" ? ui::Overlay::ConfirmUpdate
                       : overlay == "confirm_restart" ? ui::Overlay::ConfirmRestart
                       : overlay == "confirm_power_off" ? ui::Overlay::ConfirmPowerOff
                       : overlay == "confirm_targets" ? ui::Overlay::ConfirmTargets
                       : overlay == "confirm_join"  ? ui::Overlay::ConfirmJoin
                       : overlay == "saved_network" ? ui::Overlay::SavedNetwork
                       : overlay == "confirm_macro"  ? ui::Overlay::ConfirmRunMacro
                                                    : ui::Overlay::None;
        view.notice = fixture["notice"] | "";
        if (const auto action = parse_action(fixture["pending"])) view.pending.push_back({*action, fixture["pending_argument"] | 0});

        profile->show(view);
        lv_obj_invalidate(lv_display_get_screen_active(display));
        lv_refr_now(display);

        const auto target = options.out / (path.stem().string() + "-" + std::to_string(w) + "x" +
                                           std::to_string(h) + "-" + strings.code() + ".png");
        if (!write_png(target.string(), w, h, g_frame)) {
            std::cerr << "could not write " << target << "\n";
            return 1;
        }
        std::cout << target.string() << "\n";
    }
    return 0;
}
