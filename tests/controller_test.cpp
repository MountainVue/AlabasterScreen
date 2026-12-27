#include "controller.hpp"
#include "http.hpp"

#include "fake_transport.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;
using alabaster_screen::testing::FakeTransport;
using ui::Action;

namespace {

class RecordingProfile final : public ui::Profile {
public:
    void attach(lv_obj_t*, const Strings&, ui::ActionHandler) override {}
    void show(const ui::ScreenView& shown) override { view = shown; }
    ui::ScreenView view;
};

struct App {
    FakeTransport transport;
    Session session{transport, ClientIdentity{}};
    Strings strings{"en"};
    RecordingProfile profile;
    std::vector<std::string> fetched;
    app::Controller controller{session, PrinterEntry{}, default_presets(), strings, profile,
                               [this](const std::string& path) {
                                   fetched.push_back(path);
                                   std::promise<std::optional<std::string>> none;
                                   none.set_value(std::nullopt);
                                   return none.get_future();
                               }};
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

    bool sent(const char* method) { return !transport.last(method).isNull(); }
};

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
    CHECK(app.profile.view.pending == Action::ConfirmCancel);
    app.transport.respond("printer.print.cancel", "\"ok\"");
    app.controller.tick(app.now);
    CHECK_FALSE(app.profile.view.pending.has_value());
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
    CHECK(app.fetched == std::vector<std::string>{"dir/.thumbs/l.png"});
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
    CHECK_FALSE(app.profile.view.pending.has_value());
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
