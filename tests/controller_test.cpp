#include "alabaster_screen/quick_controls.hpp"
#include "controller.hpp"
#include "http.hpp"

#include "fake_transport.hpp"

#include <doctest/doctest.h>

#include <algorithm>

using namespace alabaster_screen;
using alabaster_screen::testing::FakeTransport;
using ui::Action;

namespace {

class RecordingProfile final : public ui::Profile {
public:
    void attach(lv_obj_t*, const Strings&, ui::ActionHandler) override {}
    void show(const ui::ScreenView& shown) override { view = shown; }
    void show_build(const BuildLog&) override {}
    ui::ScreenView view;
};

struct App {
    FakeTransport transport;
    Session session{transport, ClientIdentity{}};
    Strings strings{"en"};
    RecordingProfile profile;
    std::vector<std::string> fetched;
    int snapshots = 0;
    std::shared_ptr<const ui::Thumbnail> snapshot;
    std::string file = "[main]\nlanguage: en\n";
    bool writable = true;
    int rotation = 0;
    Network network;
    JoinResult join_result = JoinResult::Joined;
    std::vector<std::pair<std::string, std::string>> joined;
    int forgotten = 0;
    app::NetworkAccess network_access() {
        const auto answer = [](auto value) {
            std::promise<decltype(value)> promise;
            promise.set_value(std::move(value));
            return promise.get_future();
        };
        return {[this, answer](bool) { return answer(network); },
                [this, answer](const WifiNetwork& chosen, const std::string& password) {
                    joined.emplace_back(chosen.ssid, password);
                    return answer(join_result);
                },
                [this, answer](const WifiNetwork&) {
                    ++forgotten;
                    return answer(JoinResult::Joined);
                }};
    }
    app::Settings settings() {
        app::Settings result;
        result.save = [this](const app::Settings::Edit& edit) {
            const auto next = edit(file);
            if (writable && next) file = *next;
            return writable && next.has_value();
        };
        result.use_language = [this](const std::string& code) { strings = Strings(code); };
        result.rotate = [this](int degrees) { rotation = degrees; };
        result.can_rotate = [](int degrees) { return degrees % 180 == 0; };
        return result;
    }
    app::Controller controller{session, PrinterEntry{}, default_presets(), strings, profile,
                               [this](const std::string& path) {
                                   fetched.push_back(path);
                                   std::promise<std::optional<std::string>> none;
                                   none.set_value(std::nullopt);
                                   return none.get_future();
                               },
                               [this](const Webcam&, ui::DisplayInfo) {
                                   ++snapshots;
                                   std::promise<std::shared_ptr<const ui::Thumbnail>> answer;
                                   answer.set_value(snapshot);
                                   return answer.get_future();
                               },
                               settings(), network_access()};
    std::time_t now = 1000000;

    App() {
        transport.open();
        transport.respond("server.connection.identify", "{}");
        transport.respond("server.info", R"({"klippy_state":"ready"})");
        transport.respond("printer.objects.list", R"({"objects":[]})");
    }

    void subscribed(const std::string& print_stats) {
        transport.respond("printer.objects.subscribe",
                          R"({"status":{"webhooks":{"state":"ready"},"print_stats":)" + print_stats + "}}");
        controller.tick(++now);
    }

    /** Klipper with something of everything, homed and hot. */
    void equipped(const char* job, const char* homed = "xyz") {
        transport.receive(R"({"jsonrpc":"2.0","method":"notify_klippy_ready"})");
        transport.respond("printer.objects.list", R"({"objects":["fan","output_pin light","neopixel bar","bed_mesh",
            "gcode_macro LOAD_FILAMENT","gcode_macro PARK"]})");
        transport.respond("printer.objects.query",
                          R"({"status":{"configfile":{"settings":{"probe":{},"output_pin light":{},
                              "neopixel bar":{"color_order":["GRB"]}}}}})");
        transport.respond("printer.objects.subscribe", std::string(R"({"status":{"webhooks":{"state":"ready"},
            "print_stats":{"state":")") + job + R"(","filename":"a.gcode"},"fan":{"speed":0.4},
            "extruder":{"temperature":240,"target":240},"output_pin light":{"value":1},
            "toolhead":{"homed_axes":")" + homed + R"(","axis_minimum":[0,0,-2,0],"axis_maximum":[300,300,300,0]},
            "gcode_move":{"speed_factor":1,"extrude_factor":1,"homing_origin":[0,0,0,0],
                          "position":[100,100,5,0],"gcode_position":[100,100,5,0]},
            "bed_mesh":{"profile_name":"","probed_matrix":[[]],"profiles":{"cold":{}}}}})");
        controller.tick(++now);
        transport.sent.clear();
    }

    std::string script() { return transport.last("printer.gcode.script")["params"]["script"] | ""; }

    bool sent(const char* method) { return !transport.last(method).isNull(); }
};

constexpr int kUp = 1;
constexpr const char* kPrinting = R"({"state":"printing","filename":"dir/part.gcode"})";
constexpr const char* kStandby = R"({"state":"standby","filename":""})";

} // namespace

TEST_CASE("cancelling asks first, and only the answer reaches the printer") {
    App app;
    app.subscribed(kPrinting);
    app.controller.on_action(Action::Cancel, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::ConfirmCancel);
    CHECK_FALSE(app.sent("printer.print.cancel"));
    app.controller.on_action(Action::ConfirmCancel, 0);
    app.controller.tick(app.now);
    CHECK(app.sent("printer.print.cancel"));
    CHECK(app.profile.view.is_pending(Action::ConfirmCancel));
    app.transport.respond("printer.print.cancel", "\"ok\"");
    app.controller.tick(app.now);
    CHECK(app.profile.view.pending.empty());
}

TEST_CASE("a command goes out under its usual name, so a macro that replaced it runs") {
    App app;
    app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_klippy_ready"})");
    app.transport.respond("printer.objects.list", R"({"objects":["gcode_macro G28","gcode_macro PAUSE"]})");
    app.transport.respond("printer.objects.query", R"({"status":{"configfile":{"settings":{
        "gcode_macro g28":{"rename_existing":"G28.1"},"gcode_macro pause":{"rename_existing":"PAUSE_BASE"}}}}})");
    app.subscribed(kStandby);
    app.controller.on_action(Action::HomeAxes, static_cast<int>(ui::HomeAxes::All));
    CHECK(app.script() == "G28\nM400");
    app.controller.on_action(Action::Pause, 0);
    CHECK(app.sent("printer.print.pause"));
    app.controller.on_action(Action::Resume, 0);
    CHECK(app.sent("printer.print.resume"));
}

TEST_CASE("an unanswered question does not come back for another print") {
    App app;
    app.subscribed(kPrinting);
    app.controller.on_action(Action::Cancel, 0);
    app.transport.receive(
        R"({"jsonrpc":"2.0","method":"notify_status_update","params":[{"print_stats":{"state":"complete"}},1]})");
    app.controller.tick(app.now);
    app.transport.receive(
        R"({"jsonrpc":"2.0","method":"notify_status_update","params":[{"print_stats":{"state":"printing"}},2]})");
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::None);
}

TEST_CASE("printing again starts the job on screen") {
    App app;
    app.transport.respond("server.history.list",
                          R"({"jobs":[{"filename":"dir/last.gcode","status":"completed",
                              "metadata":{"thumbnails":[{"width":32,"relative_path":".thumbs/s.png"},
                                                        {"width":300,"relative_path":".thumbs/l.png"}]}}]})");
    app.subscribed(kStandby);
    app.controller.on_action(Action::PrintAgain, 0);
    app.controller.on_action(Action::ConfirmStart, 0);
    CHECK(app.transport.last("printer.print.start")["params"]["filename"] == "dir/last.gcode");
}

TEST_CASE("a refused command says why, and the message goes away") {
    App app;
    app.subscribed(kStandby);
    app.controller.on_action(Action::Preset, 0);
    const JsonDocument request = app.transport.last("printer.gcode.script");
    app.transport.receive(R"({"jsonrpc":"2.0","id":)" + std::to_string(request["id"].as<unsigned>()) +
                          R"(,"error":{"code":400,"message":"Heater not configured\nmore"}})");
    app.controller.tick(++app.now);
    CHECK(app.profile.view.notice == "Heater not configured");
    app.controller.tick(app.now + 20);
    CHECK(app.profile.view.notice.empty());
}

TEST_CASE("a command cut off by a lost connection is reported and not sent again") {
    App app;
    app.subscribed(kPrinting);
    app.controller.on_action(Action::Pause, 0);
    app.transport.close();
    app.controller.tick(app.now);
    CHECK(app.profile.view.pending.empty());
    CHECK(app.profile.view.notice == app.strings(Text::CommandLost));
    CHECK(app.profile.view.availability == Availability::MoonrakerReconnecting);
}

TEST_CASE("Klipper's reason is fetched when it had already failed") {
    FakeTransport transport;
    Session session(transport, ClientIdentity{});
    transport.open();
    transport.respond("server.connection.identify", "{}");
    transport.respond("server.info", R"({"klippy_state":"error"})");
    transport.respond("printer.info", R"({"hostname":"pi","state_message":"Option 'pin' is not valid"})");
    CHECK(session.availability() == Availability::KlipperError);
    CHECK(session.state().klippy_message == "Option 'pin' is not valid");
}

TEST_CASE("file names are escaped in URLs") {
    CHECK(app::gcode_url("a b/ø#1.png") == "/server/files/gcodes/a%20b/%C3%B8%231.png");
}

TEST_CASE("a camera's address is on the printer's web server unless it names another") {
    PrinterEntry printer;
    printer.moonraker_host = "printer";
    printer.moonraker_api_key = "secret";
    const auto check = [&](const char* url, const char* host, int port, const char* path) {
        const auto target = app::camera_target(printer, url);
        REQUIRE(target.has_value());
        CHECK(target->host == host);
        CHECK(target->port == port);
        CHECK(target->path == path);
        CHECK(target->api_key.empty());
    };
    check("/webcam/?action=snapshot", "printer", 80, "/webcam/?action=snapshot");
    check("webcam?from=http://x/", "printer", 80, "/webcam?from=http://x/");
    check("http://cam:8080/snapshot", "cam", 8080, "/snapshot");
    check("http://cam?action=snapshot", "cam", 80, "/?action=snapshot");
    for (const char* url : {"", "https://cam/snapshot", "http://", "http://cam:0/", "/a\r\nX: y"}) {
        CHECK_FALSE(app::camera_target(printer, url).has_value());
    }
}

TEST_CASE("the camera is asked once a second, and only while its page is open") {
    App app;
    app.subscribed(kStandby);
    CHECK_FALSE(app.profile.view.camera.has_value());
    app.transport.respond("server.webcams.list", R"({"webcams":[{"name":"bed","snapshot_url":"/s"}]})");
    app.controller.tick(++app.now);
    REQUIRE(app.profile.view.camera.has_value());
    CHECK(app.snapshots == 0);

    app.snapshot = std::make_shared<const ui::Thumbnail>(1, 1, std::vector<std::uint8_t>(4, 255));
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Camera));
    app.controller.tick(++app.now);
    app.controller.tick(app.now);
    CHECK(app.snapshots == 1);
    CHECK(app.profile.view.camera->picture == app.snapshot);

    app.snapshot = nullptr;
    app.controller.tick(++app.now);
    app.controller.tick(app.now);
    CHECK(app.profile.view.camera->picture == nullptr);
    CHECK(app.profile.view.camera->failed);

    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Home));
    app.controller.tick(++app.now);
    app.controller.tick(++app.now);
    CHECK(app.snapshots == 2);

    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Camera));
    app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_webcams_changed","params":[{"webcams":[]}]})");
    app.controller.tick(++app.now);
    CHECK(app.profile.view.page == ui::Page::Home);
}

TEST_CASE("the clock leads back to a past print, a half-typed command and an open keypad") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::ChooseClockMinutes, 1);
    const auto through_clock = [&] {
        for (int i = 0; i < 60; ++i) app.controller.tick(++app.now);
        REQUIRE(app.profile.view.page == ui::Page::Clock);
        app.transport.sent.clear();
        app.controller.on_action(Action::CloseClock, 0);
        app.controller.tick(app.now);
        CHECK(app.transport.sent.empty());
    };
    SUBCASE("a past print") {
        app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::History));
        app.transport.respond("server.history.list",
                              R"({"count":1,"jobs":[{"job_id":"7","filename":"a.gcode","status":"completed","exists":true}]})");
        app.controller.on_action(Action::OpenPastPrint, 0);
        through_clock();
        CHECK(app.profile.view.page == ui::Page::PastPrint);
        app.controller.on_action(Action::Back, 0);
        app.controller.tick(app.now);
        CHECK(app.profile.view.page == ui::Page::History);
    }
    SUBCASE("a command") {
        app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Console));
        app.controller.on_action(Action::TypeGcode, 0);
        app.controller.on_action(Action::TypeCharacter, 'G');
        through_clock();
        CHECK(app.profile.view.page == ui::Page::Console);
        REQUIRE(app.profile.view.typing.has_value());
        CHECK(app.profile.view.typing->text == "G");
    }
    SUBCASE("a keypad") {
        app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Filament));
        app.controller.on_action(Action::EditTarget, 0);
        through_clock();
        CHECK(app.profile.view.page == ui::Page::Filament);
        CHECK(app.profile.view.keypad.has_value());
    }
    SUBCASE("but not a question") {
        app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::System));
        app.controller.on_action(Action::AskRestart, 0);
        through_clock();
        CHECK(app.profile.view.page == ui::Page::System);
        CHECK(app.profile.view.overlay == ui::Overlay::None);
    }
}

TEST_CASE("one press moves once, and the next one waits for the new position") {
    App app;
    app.equipped("standby");
    const int z_down = 2 * static_cast<int>(Axis::Z);
    app.controller.on_action(Action::Jog, z_down);
    CHECK(app.script() == "SAVE_GCODE_STATE NAME=_alabaster_screen_move\nG91\nG1 Z-5 F600\n"
                          "RESTORE_GCODE_STATE NAME=_alabaster_screen_move");
    app.controller.on_action(Action::Jog, z_down);
    CHECK(app.transport.sent.size() == 1);
    app.transport.respond("printer.gcode.script", "\"ok\"");
    app.controller.on_action(Action::Jog, z_down);
    CHECK(app.transport.sent.size() == 2);
    app.transport.respond("printer.objects.query",
                          R"({"status":{"gcode_move":{"position":[100,100,0,0],"gcode_position":[100,100,0,0]}}})");
    app.controller.on_action(Action::Jog, z_down);
    CHECK(app.transport.sent.size() == 2);
    app.controller.on_action(Action::Jog, z_down + kUp);
    CHECK(app.script().find("G1 Z10 F600") != std::string::npos);
}

TEST_CASE("what a loaded print forbids is never sent, whatever the screen drew") {
    for (const char* job : {"paused", "printing"}) {
        App app;
        app.equipped(job);
        for (const auto& [action, argument] : std::initializer_list<std::pair<Action, int>>{
                 {Action::HomeAxes, 0}, {Action::HomeAxes, 2}, {Action::MotorsOff, 0}, {Action::CalibrateMesh, 0},
                 {Action::LoadMesh, 0}, {Action::LoadMesh, -1}}) {
            app.controller.on_action(action, argument);
        }
        CHECK(app.transport.sent.empty());
    }
    App app;
    app.equipped("printing");
    for (Action action : {Action::Jog, Action::Extrude, Action::Retract, Action::LoadFilament}) {
        app.controller.on_action(action, 0);
    }
    CHECK(app.transport.sent.empty());
}

TEST_CASE("homing, extruding and the mesh send Klipper's own commands") {
    App app;
    app.equipped("standby", "x");
    app.controller.on_action(Action::HomeAxes, static_cast<int>(ui::HomeAxes::XY));
    CHECK(app.script() == "G28 X Y\nM400");
    app.controller.on_action(Action::Jog, 2 * static_cast<int>(Axis::Y) + kUp);
    CHECK(app.script() == "G28 X Y\nM400");
    app.controller.on_action(Action::Retract, 0);
    CHECK(app.script().find("M83\nG1 E-25 F300\n") != std::string::npos);
    app.controller.on_action(Action::LoadMesh, 0);
    CHECK(app.script() == "BED_MESH_PROFILE LOAD=\"cold\"");
    App homed;
    homed.equipped("standby");
    homed.controller.on_action(Action::CalibrateMesh, 0);
    CHECK(homed.script() == "BED_MESH_CALIBRATE");
}

TEST_CASE("quick presses on a dial add up, and only the last value follows the first") {
    App app;
    app.equipped("printing");
    const int faster = 2 * static_cast<int>(ui::Dial::Speed) + kUp;
    for (int i = 0; i < 4; ++i) app.controller.on_action(Action::TurnDial, faster);
    CHECK(app.transport.sent.size() == 1);
    CHECK(app.script() == "M220 S105");
    app.controller.tick(app.now);
    CHECK(app.profile.view.wanted_dials[ui::Dial::Speed] == doctest::Approx(1.2));
    app.transport.respond("printer.gcode.script", "\"ok\"");
    CHECK(app.script() == "M220 S120");
    app.transport.respond("printer.gcode.script", "\"ok\"");
    CHECK(app.transport.sent.size() == 2);
    app.transport.receive(
        R"({"jsonrpc":"2.0","method":"notify_status_update","params":[{"gcode_move":{"speed_factor":1.2}},1]})");
    app.controller.tick(app.now);
    CHECK(app.profile.view.wanted_dials.empty());

    app.controller.on_action(Action::TurnDial, 2 * static_cast<int>(ui::Dial::ZOffset));
    CHECK(app.script() == "SET_GCODE_OFFSET Z=-0.005 MOVE=1");
}

TEST_CASE("outputs are switched the way each kind needs") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::ToggleOutput, 1);
    CHECK(app.script() == "SET_PIN PIN=light VALUE=0");
    app.controller.on_action(Action::ToggleOutput, 2);
    CHECK(app.script() == "SET_LED LED=\"bar\" RED=1 GREEN=1 BLUE=1 SYNC=0");
    app.controller.on_action(Action::TurnOutput, kUp);
    CHECK(app.script() == "M106 S128");
}

TEST_CASE("a macro runs only after it is confirmed") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::RunMacro, 1);
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::ConfirmRunMacro);
    CHECK(app.transport.sent.empty());
    app.controller.on_action(Action::ConfirmRunMacro, 0);
    CHECK(app.script() == "PARK");
}

TEST_CASE("files are listed, opened, printed and deleted by name") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Files));
    CHECK(app.transport.last("server.files.get_directory")["params"]["path"] == "gcodes");
    app.transport.respond("server.files.get_directory",
                          R"({"dirs":[{"dirname":"sub"}],"files":[{"filename":"old.gcode","modified":1},
                              {"filename":"new.gcode","modified":2},{"filename":"notes.txt","modified":3}]})");
    app.controller.on_action(Action::OpenFile, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.choices.file == "new.gcode");

    app.controller.on_action(Action::DeleteFile, 0);
    CHECK_FALSE(app.sent("server.files.delete_file"));
    app.controller.on_action(Action::ConfirmDeleteFile, 0);
    CHECK(app.transport.last("server.files.delete_file")["params"]["path"] == "gcodes/new.gcode");

    app.controller.on_action(Action::OpenFolder, 0);
    CHECK(app.transport.last("server.files.get_directory")["params"]["path"] == "gcodes/sub");
    app.transport.respond("server.files.get_directory", R"({"files":[{"filename":"in.gcode","modified":1}]})");
    app.controller.on_action(Action::OpenFile, 0);
    app.controller.on_action(Action::PrintFile, 0);
    CHECK(app.transport.last("printer.print.start")["params"]["filename"] == "sub/in.gcode");
}

TEST_CASE("the startup animation is on by default and only changes after a successful save") {
    App app;
    app.equipped("standby");
    CHECK(parse_config("").startup_animation);
    app.controller.on_action(Action::ToggleStartupAnimation, 0);
    app.controller.tick(app.now);
    CHECK_FALSE(app.profile.view.startup_animation);
    CHECK_FALSE(parse_config(app.file).startup_animation);
    app.writable = false;
    app.controller.on_action(Action::ToggleStartupAnimation, 0);
    app.controller.tick(app.now);
    CHECK_FALSE(app.profile.view.startup_animation);
    CHECK_FALSE(app.profile.view.notice.empty());
    app.writable = true;
    app.controller.on_action(Action::ToggleStartupAnimation, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.startup_animation);
    CHECK(parse_config(app.file).startup_animation);
}

TEST_CASE("settings take effect and are saved together") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::ChooseLanguage, 1);
    app.controller.on_action(Action::ChooseRotation, 2);
    app.controller.on_action(Action::ToggleInvertZ, 0);
    app.controller.on_action(Action::EditPreset, 2 * 1 + static_cast<int>(ui::HeaterId::Bed));
    app.controller.on_action(Action::Digit, 7);
    app.controller.on_action(Action::Digit, 5);
    app.controller.on_action(Action::SetPresetTarget, 75);
    app.controller.tick(app.now);
    CHECK(std::string(app.strings.code()) == "nb");
    CHECK(app.rotation == 180);
    CHECK(app.profile.view.invert_z);
    CHECK_FALSE(app.profile.view.keypad.has_value());
    CHECK((*app.profile.view.presets)[1].bed == 75);
    const Config saved = parse_config(app.file);
    CHECK(saved.warnings.empty());
    CHECK(saved.language == "nb");
    CHECK(saved.rotation == 180);
    CHECK(saved.invert_z);
    CHECK(saved.presets[1].bed == 75);
    CHECK(app.transport.sent.empty());

    app.writable = false;
    app.controller.on_action(Action::ToggleInvertZ, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.invert_z);
    CHECK_FALSE(app.profile.view.notice.empty());
}

TEST_CASE("the view of the mesh is saved") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::ChooseMeshView, 1);
    app.controller.tick(app.now);
    CHECK(app.profile.view.mesh_3d);
    CHECK(parse_config(app.file).mesh_3d);
    app.controller.on_action(Action::ChooseMeshView, 0);
    CHECK_FALSE(parse_config(app.file).mesh_3d);
    CHECK(app.transport.sent.empty());
}

TEST_CASE("a rotation no layout fits is refused") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::ChooseRotation, 2);
    app.controller.on_action(Action::ChooseRotation, 1);
    app.controller.on_action(Action::ChooseRotation, 4);
    app.controller.tick(app.now);
    CHECK(app.rotation == 180);
    CHECK(app.profile.view.rotation == 180);
    CHECK(app.profile.view.rotation_fits == std::array<bool, 4>{true, false, true, false});
    CHECK(parse_config(app.file).rotation == 180);
    app.controller.on_action(Action::ChooseRotation, 0);
    CHECK(app.rotation == 0);
    CHECK(parse_config(app.file).rotation == 0);
}

TEST_CASE("the graph's settings take effect and are saved") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::ChooseGraphMinutes, 3);
    app.controller.on_action(Action::ChooseGraphMaximum, 2);
    app.controller.on_action(Action::ToggleGraphPower, 0);
    app.controller.on_action(Action::ToggleGraphLine, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.graph.minutes == 20);
    CHECK(app.profile.view.graph.maximum == 200);
    CHECK(app.profile.view.graph.power);
    CHECK(app.profile.view.graph.show->empty());
    app.controller.on_action(Action::ToggleGraphLine, 0);
    const GraphOptions saved = parse_config(app.file).graph;
    CHECK(saved.minutes == 20);
    CHECK(saved.maximum == 200);
    CHECK(saved.power);
    CHECK(saved.show == std::vector<std::string>{"extruder"});
}

namespace {

void status(App& app, const std::string& json) {
    app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_status_update","params":[)" + json + ",1]}");
    app.controller.tick(app.now);
}

} // namespace

TEST_CASE("the paper test moves over the bed and starts Klipper's calibration") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::StartZCalibration, 0);
    CHECK(app.script() == "SAVE_GCODE_STATE NAME=_alabaster_screen_move\nG90\nG1 Z10 F600\nG1 X150 Y150 F6000\n"
                          "RESTORE_GCODE_STATE NAME=_alabaster_screen_move\nPROBE_CALIBRATE");
    app.controller.on_action(Action::StartZCalibration, 0);
    app.controller.on_action(Action::HomeAxes, 0);
    CHECK(app.transport.sent.size() == 1);
}

TEST_CASE("the paper test moves one step at a time, and slowly near the bed") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::MovePaperTest, 1);
    app.controller.on_action(Action::AcceptZ, 0);
    CHECK(app.transport.sent.empty());

    status(app, R"({"manual_probe":{"is_active":true,"z_position":1.4}})");
    app.controller.on_action(Action::MovePaperTest, 1);
    CHECK(app.script() == "TESTZ Z=-0.4\nM400");
    app.controller.on_action(Action::MovePaperTest, 1);
    app.controller.on_action(Action::AcceptZ, 0);
    app.transport.respond("printer.gcode.script", "\"ok\"");
    app.controller.on_action(Action::MovePaperTest, 1);
    CHECK(app.transport.sent.size() == 2);
    app.transport.respond("printer.objects.query", R"({"status":{"manual_probe":{"is_active":true,"z_position":1.0}}})");
    app.controller.on_action(Action::MovePaperTest, 1);
    CHECK(app.script() == "TESTZ Z=-0.1\nM400");
}

TEST_CASE("nothing else moves the printer during the paper test") {
    App app;
    app.equipped("standby");
    status(app, R"({"manual_probe":{"is_active":true,"z_position":0.2}})");
    app.controller.on_action(Action::RunMacro, 0);
    for (Action action : {Action::Jog, Action::HomeAxes, Action::MotorsOff, Action::Extrude, Action::Retract,
                          Action::LoadFilament, Action::ConfirmRunMacro, Action::CalibrateMesh, Action::LoadMesh,
                          Action::ConfirmStart, Action::ConfirmRepeatPastPrint, Action::StartZCalibration, Action::SaveConfig}) {
        app.controller.on_action(action, 0);
    }
    CHECK(app.transport.sent.empty());
}

TEST_CASE("accepting lifts the nozzle, and the result is saved when asked") {
    App app;
    app.equipped("standby");
    status(app, R"({"manual_probe":{"is_active":true,"z_position":0.1}})");
    app.controller.on_action(Action::SaveConfig, 0);
    app.controller.on_action(Action::AcceptZ, 0);
    CHECK(app.script() == "ACCEPT");
    app.transport.respond("printer.gcode.script", "\"ok\"");
    app.transport.respond("printer.objects.query", R"({"status":{"manual_probe":{"is_active":false,"z_position":null}}})");
    CHECK(app.script().find("G1 Z10 F600") != std::string::npos);
    app.transport.respond("printer.gcode.script", "\"ok\"");
    app.transport.respond("printer.objects.query", R"({"status":{}})");
    app.controller.on_action(Action::SaveConfig, 0);
    CHECK(app.script() != "SAVE_CONFIG");
    status(app, R"({"configfile":{"save_config_pending":true}})");
    app.controller.on_action(Action::SaveConfig, 0);
    CHECK(app.script() == "SAVE_CONFIG");
}

TEST_CASE("a print refuses the paper test and saving") {
    App app;
    app.equipped("paused");
    status(app, R"({"configfile":{"save_config_pending":true}})");
    app.controller.on_action(Action::StartZCalibration, 0);
    app.controller.on_action(Action::SaveConfig, 0);
    CHECK(app.transport.sent.empty());
}

TEST_CASE("a preset is named, given its temperatures, and deleted once confirmed") {
    App app;
    app.equipped("standby");
    const auto type = [&](const std::string& key) {
        const auto found = std::find(ui::kNameKeys.begin(), ui::kNameKeys.end(), key);
        app.controller.on_action(Action::TypeKey, static_cast<int>(found - ui::kNameKeys.begin()));
    };
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Settings));
    app.controller.on_action(Action::AddPreset, 0);
    for (const char* key : {" ", "P", "L", "A"}) type(key);
    app.controller.on_action(Action::SavePreset, 0);
    CHECK(parse_config(app.file).presets.size() == 3);
    type("Å");
    app.controller.on_action(Action::DeleteKey, 0);
    type("+");
    app.controller.on_action(Action::SavePreset, 0);
    app.controller.on_action(Action::SetPresetTarget, 215);
    app.controller.tick(app.now);
    REQUIRE(app.profile.view.keypad.has_value());
    CHECK(app.profile.view.keypad->heater == ui::HeaterId::Bed);
    app.controller.on_action(Action::SetPresetTarget, 65);
    app.controller.tick(app.now);
    CHECK_FALSE(app.profile.view.keypad.has_value());
    CHECK(app.profile.view.page == ui::Page::Settings);
    std::vector<Preset> saved = parse_config(app.file).presets;
    REQUIRE(saved.size() == 4);
    CHECK(saved[3].name == "PLA+");
    CHECK(saved[3].extruder == 215);
    CHECK(saved[3].bed == 65);

    app.controller.on_action(Action::DeletePreset, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::ConfirmDeletePreset);
    CHECK(parse_config(app.file).presets.size() == 4);
    app.controller.on_action(Action::ConfirmDeletePreset, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.presets->front().name == "PETG");
    CHECK(parse_config(app.file).presets.size() == 3);
    CHECK(app.transport.sent.empty());

    app.writable = false;
    app.controller.on_action(Action::DeletePreset, 0);
    app.controller.on_action(Action::ConfirmDeletePreset, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.presets->size() == 3);
    CHECK_FALSE(app.profile.view.notice.empty());
}

TEST_CASE("presets and cooldown wait while printing") {
    App app;
    app.equipped("printing");
    app.controller.on_action(Action::Preset, 0);
    app.controller.on_action(Action::Cooldown, 0);
    CHECK(app.transport.sent.empty());
}

TEST_CASE("no heater is turned off while printing, but a paused print allows it") {
    App app;
    app.equipped("printing");
    app.controller.on_action(Action::SetExtruderTarget, 0);
    app.controller.on_action(Action::SetBedTarget, 0);
    app.controller.on_action(Action::ConfirmTargets, 0);
    app.controller.tick(app.now);
    CHECK(app.transport.sent.empty());
    CHECK(app.profile.view.overlay == ui::Overlay::None);

    status(app, R"({"print_stats":{"state":"paused"}})");
    app.controller.on_action(Action::Cooldown, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::ConfirmTargets);
    CHECK(app.transport.sent.empty());
    app.controller.on_action(Action::ConfirmTargets, 0);
    CHECK(app.script() == "TURN_OFF_HEATERS");
}

TEST_CASE("a large change of temperature in a print asks first, unless Settings says not to") {
    App app;
    app.equipped("printing");
    app.controller.on_action(Action::SetExtruderTarget, 210);
    CHECK(app.script() == "SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210");

    app.transport.sent.clear();
    app.controller.on_action(Action::SetExtruderTarget, 209);
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::ConfirmTargets);
    CHECK(app.transport.sent.empty());
    app.controller.on_action(Action::Back, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::None);
    CHECK(app.transport.sent.empty());

    app.controller.on_action(Action::SetExtruderTarget, 209);
    app.controller.on_action(Action::ConfirmTargets, 0);
    CHECK(app.script() == "SET_HEATER_TEMPERATURE HEATER=extruder TARGET=209");

    app.transport.sent.clear();
    app.controller.on_action(Action::ToggleConfirmTemperature, 0);
    CHECK_FALSE(parse_config(app.file).confirm_temperature);
    app.controller.on_action(Action::SetExtruderTarget, 150);
    CHECK(app.script() == "SET_HEATER_TEMPERATURE HEATER=extruder TARGET=150");
    app.transport.sent.clear();
    app.controller.on_action(Action::SetExtruderTarget, 0);
    CHECK(app.transport.sent.empty());
}

TEST_CASE("a question about cooling a paused print goes away when it resumes") {
    App app;
    app.equipped("paused");
    app.controller.on_action(Action::Cooldown, 0);
    status(app, R"({"print_stats":{"state":"printing"}})");
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::None);
    app.controller.on_action(Action::ConfirmTargets, 0);
    CHECK(app.transport.sent.empty());
}

TEST_CASE("Back keeps a preset's temperature, and no temperature leaves the heater out") {
    App app;
    app.equipped("standby");
    const int bed = static_cast<int>(ui::HeaterId::Bed);
    app.controller.on_action(Action::EditPreset, bed);
    app.controller.on_action(Action::Digit, 9);
    app.controller.on_action(Action::Back, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.presets->front().bed == 60);
    app.controller.on_action(Action::EditPreset, bed);
    app.controller.on_action(Action::SetPresetTarget, -1);
    CHECK_FALSE(parse_config(app.file).presets[0].bed.has_value());
    app.controller.on_action(Action::Preset, 0);
    CHECK(app.script() == "SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210");
}

TEST_CASE("opening Updates checks MountainVue's sources, and an update asks first") {
    constexpr const char* kSources = R"({"version_info":{
        "moonraker":{"owner":"Arksine","version":"v1","remote_version":"v2"},
        "alabaster":{"owner":"MountainVue","version":"v1","remote_version":"v2"}}})";
    App app;
    app.equipped("standby");
    const auto open_page = [&](ui::Page page) { app.controller.on_action(Action::ShowPage, static_cast<int>(page)); };
    open_page(ui::Page::Updates);
    app.transport.respond("machine.update.status", kSources);
    CHECK(app.transport.last("machine.update.refresh")["params"]["name"] == "alabaster");
    app.transport.respond("machine.update.refresh", kSources);

    app.transport.sent.clear();
    open_page(ui::Page::More);
    open_page(ui::Page::Updates);
    app.transport.respond("machine.update.status", kSources);
    CHECK_FALSE(app.sent("machine.update.refresh"));

    app.controller.on_action(Action::AskUpdate, 1);
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::ConfirmUpdate);
    CHECK_FALSE(app.sent("machine.update.upgrade"));
    app.controller.on_action(Action::ConfirmUpdate, 0);
    CHECK(app.transport.last("machine.update.upgrade")["params"]["name"] == "alabaster");
}

TEST_CASE("an update never meets a print, a paper test or a move") {
    constexpr const char* kSources =
        R"({"version_info":{"klipper":{"owner":"Klipper3d","version":"v1","remote_version":"v2"}}})";
    const auto ask = [&](App& app) {
        app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Updates));
        app.transport.respond("machine.update.status", kSources);
        app.controller.on_action(Action::AskUpdate, 0);
        app.controller.on_action(Action::ConfirmUpdate, 0);
        return app.sent("machine.update.upgrade");
    };
    for (const char* job : {"printing", "paused"}) {
        App app;
        app.equipped(job);
        CHECK_FALSE(ask(app));
    }
    App testing;
    testing.equipped("standby");
    status(testing, R"({"manual_probe":{"is_active":true,"z_position":0.2}})");
    CHECK_FALSE(ask(testing));
    App homing;
    homing.equipped("standby");
    homing.controller.on_action(Action::HomeAxes, 0);
    CHECK_FALSE(ask(homing));

    App app;
    app.equipped("standby");
    REQUIRE(ask(app));
    app.transport.sent.clear();
    for (Action action : {Action::Jog, Action::HomeAxes, Action::Extrude, Action::LoadFilament, Action::ConfirmRunMacro,
                          Action::CalibrateMesh, Action::StartZCalibration, Action::ConfirmStart, Action::ConfirmRepeatPastPrint, Action::PrintFile}) {
        app.controller.on_action(action, 0);
    }
    CHECK(app.transport.sent.empty());
}

TEST_CASE("System reads the computer only while it is open") {
    App app;
    app.equipped("standby");
    app.controller.tick(app.now += 2);
    CHECK_FALSE(app.sent("machine.proc_stats"));
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::System));
    CHECK(app.sent("machine.system_info"));
    app.transport.respond("machine.proc_stats", R"({"system_cpu_usage":{"cpu":12}})");
    app.transport.sent.clear();
    app.controller.tick(app.now += 2);
    app.controller.tick(app.now += 1);
    CHECK(app.sent("machine.proc_stats"));
    CHECK(app.profile.view.host->cpu == 12);
    app.transport.respond("machine.proc_stats", "{}");
    app.controller.on_action(Action::Back, 0);
    app.transport.sent.clear();
    app.controller.tick(app.now += 2);
    app.controller.tick(app.now += 1);
    CHECK_FALSE(app.sent("machine.proc_stats"));
}

TEST_CASE("a shutdown asks first, and never meets a print, a paper test or a move") {
    const auto shut_down = [](App& app) {
        app.controller.on_action(Action::AskRestart, static_cast<int>(Restart::ShutDown));
        CHECK_FALSE(app.sent("machine.shutdown"));
        app.controller.on_action(Action::ConfirmRestart, 0);
        return app.sent("machine.shutdown");
    };
    App app;
    app.equipped("standby");
    CHECK(shut_down(app));
    app.transport.close();
    app.controller.tick(app.now);
    CHECK(app.profile.view.notice.empty());

    for (const char* job : {"printing", "paused"}) {
        App busy;
        busy.equipped(job);
        CHECK_FALSE(shut_down(busy));
    }
    App testing;
    testing.equipped("standby");
    status(testing, R"({"manual_probe":{"is_active":true,"z_position":0.2}})");
    CHECK_FALSE(shut_down(testing));
    App homing;
    homing.equipped("standby");
    homing.controller.on_action(Action::HomeAxes, 0);
    CHECK_FALSE(shut_down(homing));
}

TEST_CASE("a restart nobody confirmed is not asked about once a print has started") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::AskRestart, static_cast<int>(Restart::Klipper));
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::ConfirmRestart);
    status(app, R"({"print_stats":{"state":"printing"}})");
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::None);
}

TEST_CASE("power goes on at once, and off only after a question") {
    App app;
    app.transport.respond("machine.device_power.devices",
                          R"({"devices":[{"device":"psu","status":"on"},{"device":"light","status":"off"}]})");
    app.subscribed(kStandby);
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Power));
    app.controller.on_action(Action::TogglePower, 1);
    CHECK(app.transport.last("machine.device_power.post_device")["params"]["device"] == "light");
    CHECK(app.transport.last("machine.device_power.post_device")["params"]["action"] == "on");
    app.transport.sent.clear();

    app.controller.on_action(Action::TogglePower, 0);
    app.controller.tick(++app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::ConfirmPowerOff);
    CHECK_FALSE(app.sent("machine.device_power.post_device"));
    app.controller.on_action(Action::ConfirmPowerOff, 0);
    CHECK(app.transport.last("machine.device_power.post_device")["params"]["device"] == "psu");
    CHECK(app.transport.last("machine.device_power.post_device")["params"]["action"] == "off");
    app.transport.receive(
        R"({"jsonrpc":"2.0","method":"notify_power_changed","params":[{"device":"psu","status":"off"}]})");
    CHECK(app.session.power_devices()[0].status == PowerStatus::Off);
}

TEST_CASE("a locked device stays on during a print, even when the question was asked before it") {
    App app;
    app.transport.respond("machine.device_power.devices",
                          R"({"devices":[{"device":"psu","status":"on","locked_while_printing":true}]})");
    app.subscribed(kStandby);
    app.controller.on_action(Action::TogglePower, 0);
    app.transport.receive(
        R"({"jsonrpc":"2.0","method":"notify_status_update","params":[{"print_stats":{"state":"printing"}},1]})");
    app.controller.on_action(Action::ConfirmPowerOff, 0);
    CHECK_FALSE(app.sent("machine.device_power.post_device"));
}

TEST_CASE("the power can be switched while Klipper is down") {
    App app;
    app.transport.respond("machine.device_power.devices", R"({"devices":[{"device":"psu","status":"on"}]})");
    app.subscribed(kStandby);
    app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_klippy_shutdown"})");
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Power));
    app.controller.on_action(Action::TogglePower, 0);
    app.controller.tick(++app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::ConfirmPowerOff);
    app.controller.on_action(Action::ConfirmPowerOff, 0);
    CHECK(app.sent("machine.device_power.post_device"));
}

TEST_CASE("typed G-code goes out as typed, and not during a print") {
    App app;
    app.equipped("standby");
    const auto type = [&] {
        app.controller.on_action(Action::TypeGcode, 0);
        for (char c : std::string(" PARK X=1 ")) app.controller.on_action(Action::TypeCharacter, c);
    };
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Console));
    CHECK(app.sent("server.gcode_store"));
    type();
    app.controller.on_action(Action::SendGcode, 0);
    CHECK(app.script() == "PARK X=1");
    app.controller.tick(++app.now);
    CHECK_FALSE(app.profile.view.typing);
    app.transport.respond("printer.gcode.script", "\"ok\"");

    REQUIRE(app.session.console().lines().size() == 1);
    app.controller.on_action(Action::ReuseGcode, app.session.console().lines()[0].id);
    app.controller.tick(++app.now);
    REQUIRE(app.profile.view.typing);
    CHECK(app.profile.view.typing->text == "PARK X=1");

    for (const char* job : {"printing", "paused"}) {
        app.equipped(job);
        type();
        app.controller.on_action(Action::SendGcode, 0);
        CHECK_FALSE(app.sent("printer.gcode.script"));
        app.controller.on_action(Action::Back, 0);
    }
}

TEST_CASE("a protected network asks for its password, again when it was wrong") {
    App app;
    app.network.loaded = app.network.managed = app.network.has_wifi = true;
    app.network.wifi = {{"Home", 80, WifiSecurity::Password, false, ""}, {"Office", 40, WifiSecurity::Password, false, "id"}};
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Network));
    app.controller.tick(++app.now);

    app.controller.on_action(Action::ChooseNetwork, 0);
    for (char c : std::string("short")) app.controller.on_action(Action::TypeCharacter, c);
    app.controller.on_action(Action::JoinNetwork, 0);
    CHECK(app.joined.empty());
    for (char c : std::string("er one")) app.controller.on_action(Action::TypeCharacter, c);
    app.join_result = JoinResult::WrongPassword;
    app.controller.on_action(Action::JoinNetwork, 0);
    CHECK(app.joined.back() == std::pair<std::string, std::string>{"Home", "shorter one"});
    app.controller.tick(++app.now);
    REQUIRE(app.profile.view.typing);
    CHECK(app.profile.view.typing->refused);
    CHECK(app.profile.view.typing->text == "shorter one");
    app.controller.on_action(Action::Back, 0);

    app.controller.on_action(Action::ChooseNetwork, 1);
    app.controller.tick(++app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::SavedNetwork);
    app.controller.on_action(Action::ForgetNetwork, 0);
    CHECK(app.forgotten == 1);
}

TEST_CASE("Home offers the newest files of every folder, and Back from one leads Home") {
    App app;
    app.equipped("standby");
    app.controller.on_action(Action::ChooseHomeView, static_cast<int>(HomeView::RecentFiles));
    app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_filelist_changed","params":[{}]})");
    app.controller.tick(app.now);
    CHECK(app.profile.view.recent_files == nullptr);
    app.transport.respond("server.files.list", R"([{"path":"a.gcode","modified":1},{"path":"sub/b.gcode","modified":4},
        {"path":"c.gcode","modified":3},{"path":".hidden/d.gcode","modified":9},{"path":"notes.txt","modified":8},
        {"path":"e.gcode","modified":2}])");
    // The last question was about the third newest.
    app.transport.respond("server.files.metadata",
                          R"({"estimated_time":60,"thumbnails":[{"width":300,"relative_path":".thumbs/e.png"}]})");
    app.controller.tick(app.now);
    REQUIRE(app.profile.view.recent_files != nullptr);
    const auto& files = *app.profile.view.recent_files;
    REQUIRE(files.size() == 3);
    CHECK(files[0].path == "sub/b.gcode");
    CHECK(files[1].path == "c.gcode");
    CHECK(files[2].path == "e.gcode");
    CHECK(files[2].metadata.estimated_time == 60);
    CHECK(app.fetched == std::vector<std::string>{".thumbs/e.png"});

    app.controller.on_action(Action::OpenRecentFile, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.page == ui::Page::FileDetails);
    CHECK(app.profile.view.choices.file == "sub/b.gcode");
    CHECK_FALSE(app.sent("printer.print.start"));
    SUBCASE("Back") {
        app.controller.on_action(Action::Back, 0);
        app.controller.tick(app.now);
        CHECK(app.profile.view.page == ui::Page::Home);
        app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Files));
        CHECK(app.transport.last("server.files.get_directory")["params"]["path"] == "gcodes");
    }
    SUBCASE("Print, before its folder is known") {
        app.controller.on_action(Action::PrintFile, 0);
        CHECK(app.transport.last("printer.print.start")["params"]["filename"] == "sub/b.gcode");
    }
    SUBCASE("deleted by someone else") {
        app.transport.respond("server.files.get_directory", R"({"files":[]})");
        app.controller.tick(app.now);
        CHECK(app.profile.view.page == ui::Page::Home);
    }
}

namespace {

void wait(App& app, int seconds) {
    for (int i = 0; i < seconds; ++i) app.controller.tick(++app.now);
}

void clock_after_a_minute(App& app, const char* job = "standby") {
    app.equipped(job);
    app.controller.on_action(Action::ChooseClockMinutes, 1);
    app.controller.tick(app.now);
}

} // namespace

TEST_CASE("the clock opens after the chosen time without a touch, from any page") {
    App app;
    clock_after_a_minute(app);
    CHECK(app.profile.view.clock_minutes == 1);
    CHECK(parse_config(app.file).clock_minutes == 1);
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Move));
    wait(app, 59);
    CHECK(app.profile.view.page == ui::Page::Move);
    app.controller.touched();
    wait(app, 59);
    CHECK(app.profile.view.page == ui::Page::Move);
    wait(app, 1);
    CHECK(app.profile.view.page == ui::Page::Clock);
    CHECK_FALSE(app.profile.view.date.empty());

    SUBCASE("a touch leads back to the page before and sends nothing") {
        app.transport.sent.clear();
        app.controller.on_action(Action::CloseClock, 0);
        app.controller.tick(app.now);
        CHECK(app.profile.view.page == ui::Page::Move);
        CHECK(app.transport.sent.empty());
        wait(app, 60);
        CHECK(app.profile.view.page == ui::Page::Clock);
    }
    SUBCASE("the emergency stop asks as always") {
        app.controller.on_action(Action::EmergencyStop, 0);
        app.controller.tick(app.now);
        CHECK(app.profile.view.page == ui::Page::Move);
        CHECK(app.profile.view.overlay == ui::Overlay::ConfirmEmergencyStop);
        CHECK_FALSE(app.sent("printer.emergency_stop"));
    }
    SUBCASE("a print started elsewhere leads Home at once") {
        app.transport.receive(
            R"({"jsonrpc":"2.0","method":"notify_status_update","params":[{"print_stats":{"state":"printing"}},1]})");
        app.controller.tick(app.now);
        CHECK(app.profile.view.page == ui::Page::Home);
        wait(app, 200);
        CHECK(app.profile.view.page == ui::Page::Home);
        app.transport.receive(
            R"({"jsonrpc":"2.0","method":"notify_status_update","params":[{"print_stats":{"state":"complete"}},2]})");
        wait(app, 59);
        CHECK(app.profile.view.page == ui::Page::Home);
        wait(app, 1);
        CHECK(app.profile.view.page == ui::Page::Clock);
    }
    SUBCASE("a shutdown is not hidden") {
        app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_klippy_shutdown"})");
        app.controller.tick(app.now);
        CHECK(app.profile.view.page == ui::Page::Move);
    }
}

TEST_CASE("the clock stays away while printing or paused, and when it is off") {
    App app;
    SUBCASE("printing") { clock_after_a_minute(app, "printing"); }
    SUBCASE("paused") { clock_after_a_minute(app, "paused"); }
    SUBCASE("off") {
        app.equipped("standby");
        app.controller.on_action(Action::ChooseClockMinutes, 0);
    }
    wait(app, 4000);
    CHECK(app.profile.view.page == ui::Page::Home);
}

TEST_CASE("the clock's time is saved before it counts") {
    App app;
    app.equipped("standby");
    app.writable = false;
    app.controller.on_action(Action::ChooseClockMinutes, 1);
    wait(app, 60);
    CHECK(app.profile.view.clock_minutes == 0);
    CHECK(app.profile.view.page == ui::Page::Home);
    CHECK(parse_config("").clock_minutes == 10);
    CHECK(parse_config("[main]\nclock_after: 0\n").clock_minutes == 0);
    CHECK(parse_config("[main]\nclock_after: -1\n").warnings.size() == 1);
}

TEST_CASE("a new print under the same name gets its own picture") {
    App app;
    const auto metadata = [&](int modified) {
        app.transport.respond("server.files.metadata", R"({"modified":)" + std::to_string(modified) +
                                                           R"(,"thumbnails":[{"width":300,"relative_path":".thumbs/part.png"}]})");
        app.controller.tick(app.now);
    };
    const auto job = [&](const char* state) {
        app.transport.receive(
            std::string(R"({"jsonrpc":"2.0","method":"notify_status_update","params":[{"print_stats":{"state":")") + state +
            R"("}},1]})");
    };
    app.subscribed(kPrinting);
    metadata(1);
    CHECK(app.fetched.size() == 1);
    SUBCASE("the same file again keeps the picture") {
        job("complete");
        job("printing");
        metadata(1);
        CHECK(app.fetched.size() == 1);
    }
    SUBCASE("another file fetches its own") {
        job("complete");
        job("printing");
        metadata(2);
        CHECK(app.fetched == std::vector<std::string>{"dir/.thumbs/part.png", "dir/.thumbs/part.png"});
    }
}

TEST_CASE("the result of a print stays on Home until it is closed, also after a restart") {
    App app;
    app.subscribed(R"({"state":"complete","filename":"a.gcode"})");
    app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_history_changed","params":[{"action":"finished","job":
        {"job_id":"00001A","filename":"a.gcode","status":"completed",
         "metadata":{"thumbnails":[{"width":300,"relative_path":".thumbs/a.png"}]}}}]})");
    app.controller.tick(app.now);
    CHECK_FALSE(app.profile.view.open_result);

    SUBCASE("closed on this screen") {
        app.transport.receive(R"({"jsonrpc":"2.0","id":)" +
                              std::to_string(app.transport.last("server.database.get_item")["id"].as<unsigned>()) +
                              R"(,"error":{"code":404,"message":"Key not found"}})");
        app.controller.tick(app.now);
        CHECK(app.profile.view.open_result);
        CHECK(app.fetched == std::vector<std::string>{".thumbs/a.png"});
        app.controller.on_action(Action::CloseResult, 0);
        app.controller.tick(app.now);
        CHECK_FALSE(app.profile.view.open_result);
        CHECK(app.transport.last("server.database.post_item")["params"]["value"] == "00001A");
        CHECK_FALSE(app.sent("printer.gcode.script"));

        app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_history_changed","params":[{"action":"finished",
            "job":{"job_id":"00001B","filename":"a.gcode","status":"completed"}}]})");
        app.controller.tick(app.now);
        CHECK(app.profile.view.open_result);
        app.transport.receive(
            R"({"jsonrpc":"2.0","method":"notify_status_update","params":[{"print_stats":{"state":"printing"}},1]})");
        app.controller.tick(app.now);
        CHECK_FALSE(app.profile.view.open_result);
    }
    SUBCASE("closed before the restart") {
        app.transport.respond("server.database.get_item", R"({"value":"00001A"})");
        app.controller.tick(app.now);
        CHECK_FALSE(app.profile.view.open_result);
    }
}

namespace {
/** Klipper with every page's section, homed, and with one past print. */
void calibratable(App& app, const char* job = "standby", const char* homed = "xyz") {
    app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_klippy_ready"})");
    app.transport.respond("printer.objects.list",
                          R"({"objects":["screws_tilt_adjust","bed_screws","gcode_macro LOAD_FILAMENT","gcode_macro PARK","bed_mesh"]})");
    app.transport.respond("printer.objects.query", R"({"status":{"configfile":{"settings":{"probe":{},
        "screws_tilt_adjust":{"screw1":[30,30],"screw2":[300,30]},"bed_screws":{"screw1":[30,30],"screw2":[300,30]},
        "input_shaper":{"shaper_type_x":"mzv","shaper_freq_x":50},"resonance_tester":{},
        "printer":{"max_velocity":300,"max_accel":3000}}}}})");
    app.transport.respond("printer.objects.subscribe", std::string(R"({"status":{"webhooks":{"state":"ready"},
        "print_stats":{"state":")") + job + R"(","filename":"a.gcode"},"extruder":{"temperature":240,"target":240},
        "toolhead":{"homed_axes":")" + homed + R"(","axis_minimum":[0,0,-2,0],"axis_maximum":[300,300,300,0],
                    "max_velocity":300,"max_accel":5000},
        "gcode_move":{"speed_factor":1,"extrude_factor":1,"homing_origin":[0,0,0,0],
                      "position":[100,100,5,0],"gcode_position":[100,100,5,0]},
        "bed_mesh":{"profile_name":"","probed_matrix":[[]],"profiles":{"cold":{}}}}})");
    app.controller.tick(++app.now);
    app.transport.sent.clear();
}

/** Everything that moves the toolhead, starts a print or restarts Klipper. */
void try_everything(App& app) {
    app.controller.on_action(Action::RunMacro, 1);
    app.controller.on_action(Action::AskRestart, static_cast<int>(Restart::Klipper));
    for (Action action : {Action::Jog, Action::HomeAxes, Action::MotorsOff, Action::Extrude, Action::Retract,
                          Action::LoadFilament, Action::ConfirmRunMacro, Action::CalibrateMesh, Action::LoadMesh,
                          Action::StartZCalibration, Action::SaveConfig, Action::Resume, Action::MeasureScrews,
                          Action::StartScrews, Action::ConfirmMeasureShaper, Action::ChooseShaper,
                          Action::TurnShaperFrequency, Action::ResetLimits, Action::ConfirmRestart,
                          Action::ConfirmRepeatPastPrint}) {
        app.controller.on_action(action, 0);
    }
    app.controller.on_action(Action::TurnDial, 2 * static_cast<int>(ui::Dial::ZOffset));
}

void answer(App& app) { app.transport.respond("printer.gcode.script", "\"ok\""); }

void open_past_print(App& app) {
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::History));
    app.transport.respond("server.history.list", R"({"jobs":[
        {"job_id":"02","filename":"gone.gcode","status":"completed","exists":false},
        {"job_id":"01","filename":"dir/last.gcode","status":"completed","exists":true,
         "metadata":{"thumbnails":[{"width":32,"relative_path":".thumbs/s.png"}]}}]})");
    app.controller.on_action(Action::OpenPastPrint, 1);
}
} // namespace

TEST_CASE("nothing else moves the printer during a round of the bed screws, whoever started it") {
    for (const char* job : {"standby", "paused"}) {
        App app;
        calibratable(app, job);
        open_past_print(app);
        status(app, R"({"bed_screws":{"is_active":true,"state":"adjust","current_screw":0,"accepted_screws":0}})");
        app.transport.sent.clear();
        try_everything(app);
        CHECK(app.transport.sent.empty());
    }
}

TEST_CASE("nothing else moves the printer while the screws or the vibrations are measured") {
    for (Action start : {Action::MeasureScrews, Action::StartScrews, Action::ConfirmMeasureShaper}) {
        App app;
        calibratable(app);
        open_past_print(app);
        app.controller.on_action(start, 0);
        REQUIRE_FALSE(app.script().empty());
        app.transport.sent.clear();
        try_everything(app);
        CHECK(app.transport.sent.empty());
    }
}

TEST_CASE("a print or a move refuses every calibration") {
    const auto start_all = [](App& app) {
        for (Action action : {Action::MeasureScrews, Action::StartScrews, Action::ConfirmMeasureShaper, Action::ChooseShaper,
                              Action::TurnShaperFrequency}) {
            app.controller.on_action(action, 0);
        }
    };
    for (const char* job : {"printing", "paused"}) {
        App app;
        calibratable(app, job);
        start_all(app);
        CHECK(app.transport.sent.empty());
    }
    App moving;
    calibratable(moving);
    moving.controller.on_action(Action::Jog, 1);
    moving.transport.sent.clear();
    start_all(moving);
    CHECK(moving.transport.sent.empty());
}

TEST_CASE("no calibration starts until every axis is homed") {
    for (const char* homed : {"", "xy", "z"}) {
        App app;
        calibratable(app, "standby", homed);
        for (Action action : {Action::MeasureScrews, Action::StartScrews, Action::ConfirmMeasureShaper,
                              Action::CalibrateMesh, Action::StartZCalibration}) {
            app.controller.on_action(action, 0);
        }
        CHECK(app.transport.sent.empty());
        app.controller.on_action(Action::HomeAxes, static_cast<int>(ui::HomeAxes::All));
        CHECK(app.script() == "G28\nM400");
    }
}

TEST_CASE("Load and Unload run the printer's own macro, whichever name it has") {
    App app;
    app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_klippy_ready"})");
    app.transport.respond("printer.objects.list", R"({"objects":["gcode_macro FILAMENT_LOAD"]})");
    app.transport.respond("printer.objects.query", R"({"status":{"configfile":{"settings":{}}}})");
    app.transport.respond("printer.objects.subscribe", R"({"status":{"webhooks":{"state":"ready"},
        "print_stats":{"state":"standby"},"extruder":{"temperature":240,"target":240}}})");
    app.transport.sent.clear();
    app.controller.on_action(Action::UnloadFilament, 0);
    CHECK(app.script().empty());
    app.controller.on_action(Action::LoadFilament, 0);
    CHECK(app.script() == "FILAMENT_LOAD");
}

TEST_CASE("the screws are measured, and the result is read before the page shows it") {
    App homed;
    calibratable(homed);
    homed.controller.on_action(Action::MeasureScrews, 0);
    CHECK(homed.script() == "SCREWS_TILT_CALCULATE");
    answer(homed);
    homed.transport.respond("printer.objects.query", R"({"status":{"screws_tilt_adjust":{"results":{
        "screw1":{"sign":"CW","adjust":"00:00","is_base":true},"screw2":{"sign":"CCW","adjust":"01:15","is_base":false}}}}})");
    homed.controller.tick(++homed.now);
    CHECK(homed.profile.view.pending.empty());
    CHECK(homed.profile.view.state->screw_tilt->turns[1]->minutes == 75);
}

TEST_CASE("a round goes on one answer at a time, and cancelling lifts the nozzle once it is over") {
    App app;
    calibratable(app);
    app.controller.on_action(Action::AcceptScrew, 0);
    CHECK(app.transport.sent.empty());
    app.controller.on_action(Action::StartScrews, 0);
    CHECK(app.script() == "BED_SCREWS_ADJUST\nM400");
    answer(app);
    app.transport.respond("printer.objects.query",
                          R"({"status":{"bed_screws":{"is_active":true,"state":"adjust","current_screw":0,"accepted_screws":0}}})");
    app.controller.on_action(Action::AdjustedScrew, 0);
    CHECK(app.script() == "ADJUSTED\nM400");
    app.transport.sent.clear();
    app.controller.on_action(Action::AcceptScrew, 0);
    CHECK(app.transport.sent.empty());
    app.controller.on_action(Action::AbortScrews, 0);
    CHECK(app.script() == "ABORT");
    answer(app);
    CHECK(app.script() == "ABORT");
    app.transport.respond("printer.objects.query",
                          R"({"status":{"bed_screws":{"is_active":false,"state":null,"current_screw":0,"accepted_screws":0}}})");
    CHECK(app.script().find("G1 Z10 F600") != std::string::npos);
}

TEST_CASE("measuring vibrations asks first, and ends when Klipper answers") {
    App app;
    calibratable(app);
    app.controller.on_action(Action::AskMeasureShaper, static_cast<int>(ShaperAxes::Y));
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::ConfirmMeasureShaper);
    CHECK(app.transport.sent.empty());
    app.controller.on_action(Action::ConfirmMeasureShaper, 0);
    CHECK(app.script() == "SHAPER_CALIBRATE AXIS=Y");
    CHECK(app.session.state().shaper.measuring());
    const JsonDocument request = app.transport.last("printer.gcode.script");
    app.transport.receive(R"({"jsonrpc":"2.0","id":)" + std::to_string(request["id"].as<unsigned>()) +
                          R"(,"error":{"code":400,"message":"Unable to read data from accelerometer"}})");
    CHECK_FALSE(app.session.state().shaper.measuring());
}

TEST_CASE("a lost connection ends the measurement on screen") {
    App app;
    calibratable(app);
    app.controller.on_action(Action::ConfirmMeasureShaper, 0);
    app.transport.close();
    CHECK_FALSE(app.session.state().shaper.measuring());
}

TEST_CASE("the shaper is read when its page opens, and turned in the chosen steps") {
    App app;
    calibratable(app);
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::InputShaper));
    CHECK(app.script() == "SET_INPUT_SHAPER");
    app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_gcode_response",
        "params":["// shaper_type_x:ei shaper_freq_x:48.200 damping_ratio_x:0.100000"]})");
    app.controller.on_action(Action::OpenShaperAxis, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.state->shaper.axes[0].type == "EI");
    app.controller.on_action(Action::TurnShaperFrequency, 1);
    CHECK(app.script() == "SET_INPUT_SHAPER SHAPER_FREQ_X=49.2");
    app.controller.on_action(Action::ChooseShaper, 1);
    CHECK(app.script() == "SET_INPUT_SHAPER SHAPER_TYPE_X=MZV");
}

TEST_CASE("a limit never goes above printer.cfg, and Reset sends only what differs") {
    App app;
    calibratable(app);
    app.controller.on_action(Action::TurnLimit, 2 * static_cast<int>(Limit::Acceleration) + 1);
    app.controller.on_action(Action::TurnLimit, 2 * static_cast<int>(Limit::Velocity) + 1);
    for (const std::string& sent : app.transport.sent) {
        CHECK(sent.find("ACCEL=5500") == std::string::npos);
        CHECK(sent.find("VELOCITY=310") == std::string::npos);
    }
    App reset;
    calibratable(reset);
    reset.controller.on_action(Action::ResetLimits, 0);
    CHECK(reset.transport.sent.size() == 1);
    CHECK(reset.script() == "SET_VELOCITY_LIMIT ACCEL=3000");
}

TEST_CASE("a past print is printed again only after the question, and only while its file is there") {
    App app;
    calibratable(app);
    open_past_print(app);
    app.controller.on_action(Action::RepeatPastPrint, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::ConfirmRepeatPastPrint);
    CHECK_FALSE(app.sent("printer.print.start"));
    app.controller.on_action(Action::ConfirmRepeatPastPrint, 0);
    CHECK(app.transport.last("printer.print.start")["params"]["filename"] == "dir/last.gcode");
    App gone;
    calibratable(gone);
    open_past_print(gone);
    gone.controller.on_action(Action::Back, 0);
    gone.controller.on_action(Action::OpenPastPrint, 0);
    gone.controller.on_action(Action::ConfirmRepeatPastPrint, 0);
    CHECK_FALSE(gone.sent("printer.print.start"));
}

TEST_CASE("removing a past print asks first, and leads back to the list") {
    App app;
    calibratable(app);
    open_past_print(app);
    app.controller.on_action(Action::RemovePastPrint, 0);
    CHECK_FALSE(app.sent("server.history.delete_job"));
    app.controller.on_action(Action::ConfirmRemovePastPrint, 0);
    CHECK(app.transport.last("server.history.delete_job")["params"]["uid"] == "01");
    app.transport.sent.clear();
    app.transport.respond("server.history.delete_job", R"({"deleted_jobs":["01"]})");
    app.controller.tick(app.now);
    CHECK(app.profile.view.page == ui::Page::History);
}

TEST_CASE("removing the newest print from the history does not make an older one the result on Home") {
    App app;
    app.subscribed(kStandby);
    app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_history_changed","params":[{"action":"finished","job":
        {"job_id":"02","filename":"new.gcode","status":"completed"}}]})");
    app.transport.respond("server.database.get_item", R"({"value":"00"})");
    REQUIRE(app.session.has_open_result());
    app.session.remove_past_print("02", {});
    app.transport.respond("server.history.delete_job", R"({"deleted_jobs":["02"]})");
    CHECK_FALSE(app.session.has_open_result());
    CHECK(app.transport.last("server.database.post_item")["params"]["value"] == "02");
    app.transport.receive(R"({"jsonrpc":"2.0","method":"notify_history_changed","params":[{"action":"finished","job":
        {"job_id":"01","filename":"old.gcode","status":"completed"}}]})");
    CHECK_FALSE(app.session.has_open_result());
}

TEST_CASE("notices gather warnings and news, and news can be dismissed") {
    App app;
    calibratable(app);
    status(app, R"({"configfile":{"warnings":[{"type":"x","message":"old option"}]}})");
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Notices));
    app.transport.respond("server.info", R"({"klippy_state":"ready","warnings":["a<br/>b"],"failed_components":["timelapse"]})");
    app.transport.respond("server.announcements.list", R"({"entries":[
        {"entry_id":"n/1","title":"News","description":"","feed":"klipper","dismissed":false}]})");
    REQUIRE(app.session.notices().size() == 4);
    app.controller.on_action(Action::OpenNotice, 3);
    app.controller.tick(app.now);
    CHECK(app.profile.view.page == ui::Page::NoticeDetails);
    app.controller.on_action(Action::DismissNotice, 0);
    CHECK(app.transport.last("server.announcements.dismiss")["params"]["entry_id"] == "n/1");
}

TEST_CASE("the clock stays away while the bed screws or the vibrations are worked on") {
    App app;
    calibratable(app);
    status(app, R"({"bed_screws":{"is_active":true,"state":"adjust","current_screw":0,"accepted_screws":0}})");
    for (int i = 0; i < 2000; ++i) app.controller.tick(++app.now);
    CHECK(app.profile.view.page != ui::Page::Clock);
}

namespace {

constexpr const char* kNewScreen = R"({"busy":false,"version_info":{"AlabasterScreen":
    {"owner":"MountainVue","version":"v1","remote_version":"v2","is_valid":true}}})";

int count_sent(const App& app, const std::string& method) {
    return static_cast<int>(std::count_if(app.transport.sent.begin(), app.transport.sent.end(), [&](const std::string& text) {
        return text.find("\"" + method + "\"") != std::string::npos;
    }));
}

void refuse(App& app, const char* method, int code) {
    app.transport.receive(R"({"jsonrpc":"2.0","id":)" + std::to_string(app.transport.last(method)["id"].as<unsigned>()) +
                          R"(,"error":{"code":)" + std::to_string(code) + R"(,"message":"no"}})");
}

constexpr int kDay = 86400;

/** What an earlier run saved about its last check, or nothing. Call before anything else is asked for. */
void last_check(App& app, const std::string& value) {
    for (const std::string& text : app.transport.sent) {
        JsonDocument request;
        deserializeJson(request, text);
        if (request["params"]["key"] != "update_check" || request["method"] != "server.database.get_item") continue;
        const std::string id = std::to_string(request["id"].as<unsigned>());
        app.transport.receive(R"({"jsonrpc":"2.0","id":)" + id +
                              (value.empty() ? R"(,"error":{"code":404,"message":"Key not found"}})"
                                             : R"(,"result":{"value":)" + value + "}}"));
        return;
    }
    FAIL("the last check was not asked for");
}

/** Looks every third day, and has just found a new version. The heaters are off. */
void with_new_version(App& app, int install_place) {
    last_check(app, "");
    app.equipped("standby");
    status(app, R"({"extruder":{"target":0}})");
    app.controller.on_action(Action::ChooseUpdateCheckDays, 2);
    app.controller.on_action(Action::ChooseUpdateInstallMinutes, install_place);
    wait(app, 300);
    app.transport.respond("machine.update.status", kNewScreen);
    app.transport.respond("machine.update.refresh", kNewScreen);
    app.controller.touched();
    app.transport.sent.clear();
}

} // namespace

TEST_CASE("a new version is looked for as seldom as Settings says") {
    App app;
    with_new_version(app, 0);
    CHECK(parse_config(app.file).update_check_days == 3);
    CHECK(app.session.notices().size() == 1);
    wait(app, 3 * kDay - 2);
    CHECK_FALSE(app.sent("machine.update.status"));
    wait(app, 2);
    CHECK(app.sent("machine.update.status"));
    CHECK_FALSE(app.sent("machine.update.upgrade"));

    SUBCASE("a check that fails is tried again the next day, not before") {
        app.transport.respond("machine.update.status", kNewScreen);
        refuse(app, "machine.update.refresh", 500);
        app.transport.sent.clear();
        wait(app, kDay - 2);
        CHECK_FALSE(app.sent("machine.update.status"));
        wait(app, 2);
        CHECK(app.sent("machine.update.status"));
    }
    SUBCASE("a print makes it wait") {
        app.transport.respond("machine.update.status", kNewScreen);
        app.transport.respond("machine.update.refresh", kNewScreen);
        status(app, R"({"print_stats":{"state":"printing"}})");
        app.transport.sent.clear();
        wait(app, 4 * kDay);
        CHECK_FALSE(app.sent("machine.update.status"));
        status(app, R"({"print_stats":{"state":"complete"}})");
        wait(app, 1);
        CHECK(app.sent("machine.update.status"));
    }
}

TEST_CASE("a restart does not make it look again within the day") {
    App app;
    const auto saved = [&](int seconds_ago, bool succeeded) {
        last_check(app, R"({"time":)" + std::to_string(app.now - seconds_ago) + R"(,"succeeded":)" +
                            (succeeded ? "true}" : "false}"));
        app.equipped("standby");
        app.controller.on_action(Action::ChooseUpdateCheckDays, 2);
        app.transport.sent.clear();
        wait(app, 1000);
        return app.sent("machine.update.status");
    };
    SUBCASE("checked an hour ago") { CHECK_FALSE(saved(3600, true)); }
    SUBCASE("failed an hour ago") { CHECK_FALSE(saved(3600, false)); }
    SUBCASE("checked two days ago, of three") { CHECK_FALSE(saved(2 * kDay, true)); }
    SUBCASE("failed two days ago") { CHECK(saved(2 * kDay, false)); }
    SUBCASE("checked four days ago") { CHECK(saved(4 * kDay, true)); }
    SUBCASE("saved by a clock that was ahead") { CHECK_FALSE(saved(-kDay, true)); }
}

TEST_CASE("the clock being set does not make it look twice") {
    App app;
    with_new_version(app, 0);
    app.now += 1000 * kDay;
    wait(app, 1000);
    CHECK_FALSE(app.sent("machine.update.status"));
}

TEST_CASE("a new version is never looked for when that is off") {
    App app;
    last_check(app, "");
    app.equipped("standby");
    app.controller.on_action(Action::ChooseUpdateInstallMinutes, 1);
    wait(app, 2 * kDay);
    CHECK_FALSE(app.sent("machine.update.status"));
    CHECK_FALSE(app.sent("machine.update.upgrade"));
    CHECK(parse_config("").update_check_days == 1);
    CHECK(parse_config("").update_install_minutes == 0);
    CHECK(parse_config("[main]\nupdate_check_days: -1\n").warnings.size() == 1);
}

TEST_CASE("a new version is installed once nobody has used the printer for the chosen time") {
    App app;
    with_new_version(app, 1);
    wait(app, 500);

    SUBCASE("a touch starts the wait over") {
        app.controller.touched();
        wait(app, 599);
        CHECK_FALSE(app.sent("machine.update.upgrade"));
        wait(app, 1);
        CHECK(app.transport.last("machine.update.upgrade")["params"]["name"] == "AlabasterScreen");
    }
    SUBCASE("so does a heater that is on") {
        status(app, R"({"heater_bed":{"temperature":25,"target":60}})");
        wait(app, 2000);
        CHECK_FALSE(app.sent("machine.update.upgrade"));
        status(app, R"({"heater_bed":{"target":0}})");
        wait(app, 599);
        CHECK_FALSE(app.sent("machine.update.upgrade"));
    }
    SUBCASE("and a print") {
        status(app, R"({"print_stats":{"state":"printing"}})");
        wait(app, 2000);
        status(app, R"({"print_stats":{"state":"paused"}})");
        wait(app, 2000);
        CHECK_FALSE(app.sent("machine.update.upgrade"));
    }
    SUBCASE("a failure is not repeated the same day") {
        wait(app, 101);
        refuse(app, "machine.update.upgrade", 500);
        wait(app, kDay - 10);
        CHECK(count_sent(app, "machine.update.upgrade") == 1);
        wait(app, 10);
        CHECK(count_sent(app, "machine.update.upgrade") == 2);
    }
}

TEST_CASE("the notice of a new version leads to Updates, and Back returns") {
    App app;
    with_new_version(app, 0);
    app.controller.on_action(Action::ShowPage, static_cast<int>(ui::Page::Notices));
    app.controller.on_action(Action::OpenNotice, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.page == ui::Page::Updates);
    app.controller.on_action(Action::Back, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.page == ui::Page::Notices);
}

TEST_CASE("what Home shows between prints is saved before it changes") {
    App app;
    app.equipped("standby");
    CHECK(parse_config("").home_view == HomeView::ReadyCheck);
    app.controller.on_action(Action::OpenHomeViews, 0);
    app.controller.tick(app.now);
    CHECK(app.profile.view.overlay == ui::Overlay::HomeViews);
    CHECK(app.profile.view.home_view == HomeView::ReadyCheck);
    for (HomeView view : {HomeView::QuickControls, HomeView::RecentFiles, HomeView::ReadyCheck}) {
        app.controller.on_action(Action::ChooseHomeView, static_cast<int>(view));
        app.controller.tick(app.now);
        CHECK(app.profile.view.overlay == ui::Overlay::None);
        CHECK(app.profile.view.home_view == view);
        CHECK(parse_config(app.file).home_view == view);
    }
    app.writable = false;
    app.controller.on_action(Action::ChooseHomeView, static_cast<int>(HomeView::RecentFiles));
    app.controller.tick(app.now);
    CHECK(app.profile.view.home_view == HomeView::ReadyCheck);
    CHECK_FALSE(app.profile.view.notice.empty());
    CHECK(parse_config("[main]\nhome_view: camera\n").warnings.size() == 1);
}

TEST_CASE("quick controls start with the first eight, and there is never a ninth") {
    App app;
    app.equipped("standby");
    const auto all = quick_controls(app.session.state(), app.session.power_devices(), false);
    REQUIRE(all.size() == 9);
    const auto shown = [&] { return shown_quick_controls(all, app.profile.view.quick_controls); };
    app.controller.tick(app.now);
    CHECK_FALSE(app.profile.view.quick_controls);
    CHECK(shown().size() == kMaxQuickControls);

    app.controller.on_action(Action::ToggleQuickControl, 8);
    app.controller.tick(app.now);
    CHECK_FALSE(app.profile.view.quick_controls);

    app.controller.on_action(Action::ToggleQuickControl, 0);
    app.controller.tick(app.now);
    CHECK(shown().size() == 7);
    CHECK(shown().front().id == "home");
    app.controller.on_action(Action::ToggleQuickControl, 8);
    app.controller.tick(app.now);
    CHECK(shown().size() == 8);
    CHECK(shown().back().id == all[8].id);
    CHECK(parse_config(app.file).quick_controls == app.profile.view.quick_controls);
}
