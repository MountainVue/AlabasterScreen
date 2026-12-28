#include "alabaster_screen/session.hpp"

#include "fake_transport.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;
using testing::FakeTransport;

namespace {

constexpr const char* kStatus = R"({"busy":false,"version_info":{
    "system":{"package_count":3},
    "klipper":{},
    "moonraker":{"owner":"Arksine","version":"v1","remote_version":"v1","commits_behind_count":2,"is_valid":true},
    "mainsail":{"owner":"mainsail-crew","version":"v1","remote_version":"v1","is_valid":true},
    "alabaster":{"owner":"mountainvue","version":"v1","remote_version":"v2","is_valid":true},
    "AlabasterScreen":{"owner":"MountainVue","version":"v1","remote_version":"v2","is_valid":true,"is_dirty":true}}})";

struct Printer {
    FakeTransport transport;
    Session session{transport, ClientIdentity{}};

    explicit Printer(const std::string& job = "standby") {
        transport.open();
        transport.respond("server.connection.identify", "{}");
        transport.respond("server.info", R"({"klippy_state":"ready"})");
        transport.respond("printer.objects.list", R"({"objects":[]})");
        transport.respond("printer.objects.subscribe",
                          R"({"status":{"webhooks":{"state":"ready"},"print_stats":{"state":")" + job + "\"}}}");
    }

    void load(bool check_mountainvue = false) {
        session.fetch_updates(check_mountainvue);
        transport.respond("machine.update.status", kStatus);
    }
    std::string refreshed() { return transport.last("machine.update.refresh")["params"]["name"] | ""; }
    void refuse(const char* method, int code) {
        const JsonDocument request = transport.last(method);
        transport.receive(R"({"jsonrpc":"2.0","id":)" + std::to_string(request["id"].as<unsigned>()) +
                          R"(,"error":{"code":)" + std::to_string(code) + R"(,"message":"no"}})");
    }
    int count(const std::string& method) {
        int found = 0;
        for (const std::string& text : transport.sent) found += text.find("\"" + method + "\"") != std::string::npos;
        return found;
    }
};

} // namespace

TEST_CASE("sources tell who made them and whether they can be updated") {
    Printer printer;
    printer.load();
    const Updates& updates = printer.session.updates();
    CHECK(updates.sources.size() == 5);
    CHECK(updates.find("klipper") == nullptr);
    CHECK(updates.find("system")->state == UpdateState::Available);
    CHECK(updates.find("moonraker")->state == UpdateState::Available);
    CHECK(updates.find("mainsail")->state == UpdateState::Current);
    CHECK(updates.find("alabaster")->mountainvue);
    CHECK(updates.find("AlabasterScreen")->state == UpdateState::LocalChanges);
    CHECK_FALSE(updates.find("moonraker")->mountainvue);
}

TEST_CASE("MountainVue's sources are checked alone, one by one") {
    Printer printer;
    printer.load(true);
    CHECK(printer.refreshed() == "alabaster");
    printer.transport.respond("machine.update.refresh", kStatus);
    CHECK(printer.refreshed() == "AlabasterScreen");
    printer.transport.respond("machine.update.refresh", kStatus);
    CHECK(printer.count("machine.update.refresh") == 2);
    CHECK_FALSE(printer.session.updates().is_checking(true));
    CHECK(printer.session.updates().checked.at("alabaster"));
}

TEST_CASE("MountainVue's check goes ahead of a full check, whose slowest source comes last") {
    Printer printer;
    printer.load();
    printer.session.check_updates(false);
    CHECK(printer.refreshed() == "moonraker");
    printer.session.check_updates(true);
    CHECK(printer.count("machine.update.refresh") == 1);
    for (const char* next : {"alabaster", "AlabasterScreen", "mainsail", "system"}) {
        printer.transport.respond("machine.update.refresh", kStatus);
        CHECK(printer.refreshed() == next);
    }
}

TEST_CASE("one failed check does not stop the others, but a busy Moonraker does") {
    Printer printer;
    printer.load();
    printer.session.check_updates(false);
    printer.refuse("machine.update.refresh", 500);
    CHECK(printer.refreshed() == "mainsail");
    CHECK_FALSE(printer.session.updates().checked.at("moonraker"));
    printer.refuse("machine.update.refresh", 503);
    CHECK(printer.refreshed() == "mainsail");
    CHECK(printer.session.updates().queue.empty());
}

TEST_CASE("a lost connection ends the checks") {
    Printer printer;
    printer.load(true);
    printer.transport.close();
    CHECK(printer.session.updates().checking.empty());
    CHECK(printer.session.updates().queue.empty());
}

TEST_CASE("nothing is checked or installed at the wrong moment") {
    Printer printing("printing");
    printing.load(true);
    printing.session.install_update("alabaster", nullptr);
    CHECK(printing.count("machine.update.refresh") == 0);
    CHECK(printing.count("machine.update.upgrade") == 0);

    Printer paused("paused");
    paused.load();
    paused.session.install_update("alabaster", nullptr);
    CHECK(paused.count("machine.update.upgrade") == 0);
}

TEST_CASE("an update runs once, until Moonraker answers") {
    Printer printer;
    printer.load(true);
    int answers = 0;
    printer.session.install_update("alabaster", [&](const RpcError* error) { answers += error == nullptr; });
    printer.session.install_update("alabaster", nullptr);
    CHECK(printer.count("machine.update.upgrade") == 1);
    CHECK(printer.session.updates().queue.empty());
    // It still waits for the check, so Moonraker is not busy with it yet.
    printer.transport.respond("machine.update.refresh", kStatus);
    CHECK(printer.session.updates().installing);
    printer.transport.receive(R"({"jsonrpc":"2.0","method":"notify_update_response",
        "params":[{"application":"alabaster","message":"Downloading","complete":false}]})");
    CHECK(printer.session.updates().output == "Downloading");
    printer.transport.respond("machine.update.upgrade", "\"ok\"");
    CHECK(answers == 1);
    CHECK_FALSE(printer.session.updates().installing);
}

TEST_CASE("an older Moonraker is asked in its own way, and its restart is not a failure") {
    Printer printer;
    printer.load();
    bool failed = false;
    printer.session.install_update("moonraker", [&](const RpcError* error) { failed = error != nullptr; });
    printer.refuse("machine.update.upgrade", -32601);
    CHECK(printer.count("machine.update.moonraker") == 1);
    printer.transport.close();
    CHECK_FALSE(failed);
    CHECK_FALSE(printer.session.updates().installing);
}

TEST_CASE("another client's update is followed until it ends") {
    Printer printer;
    printer.load();
    printer.transport.receive(R"({"jsonrpc":"2.0","method":"notify_update_response",
        "params":[{"application":"moonraker","message":"Updating","complete":false}]})");
    CHECK(printer.session.updates().installing_id == "moonraker");
    printer.session.install_update("alabaster", nullptr);
    CHECK(printer.count("machine.update.upgrade") == 0);
    printer.load();
    CHECK_FALSE(printer.session.updates().installing);
}

TEST_CASE("this screen is checked alone and ahead of the others, and a new version is a notice") {
    Printer printer;
    printer.load();
    printer.session.check_updates(false);
    printer.session.check_screen_update(1000);
    printer.transport.respond("machine.update.status", kStatus);
    printer.transport.respond("machine.update.refresh", kStatus);
    CHECK(printer.refreshed() == "AlabasterScreen");
    CHECK_FALSE(printer.session.screen_check()->succeeded);
    CHECK(printer.session.notices().empty());
    printer.transport.respond("machine.update.refresh", R"({"version_info":{"AlabasterScreen":
        {"owner":"MountainVue","version":"v1","remote_version":"v2","is_valid":true}}})");
    CHECK(printer.session.screen_check()->succeeded);
    CHECK(printer.transport.last("server.database.post_item")["params"]["value"]["time"] == 1000);
    REQUIRE(printer.session.notices().size() == 1);
    CHECK(printer.session.notices()[0].kind == Notice::Kind::Update);
    CHECK_FALSE(printer.session.notices()[0].is_warning());
    printer.load();
    CHECK(printer.session.notices().empty());
}

TEST_CASE("nothing is installed unattended while a heater is on or a print is active") {
    PrinterState state;
    state.job = JobState::Standby;
    CHECK(can_install_unattended(state));
    state.bed.target = 60;
    CHECK_FALSE(can_install_unattended(state));
    state.bed.target = 0;
    state.extruder.target = 150;
    CHECK_FALSE(can_install_unattended(state));
    state.extruder.target = 0;
    state.job = JobState::Paused;
    CHECK_FALSE(can_install_unattended(state));
}
