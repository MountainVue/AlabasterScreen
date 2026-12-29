#include "alabaster_screen/session.hpp"

#include "fake_transport.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;
using testing::FakeTransport;

namespace {
void connect_ready(FakeTransport& transport) {
    transport.open();
    transport.respond("server.connection.identify", R"({"connection_id":1})");
    transport.respond("server.info", R"({"klippy_state":"ready"})");
    transport.respond("printer.objects.list",
                      R"({"objects":["extruder","fan","temperature_sensor chamber","gcode_macro PARK"]})");
}
} // namespace

TEST_CASE("identifies as a display, then subscribes once Klipper is ready") {
    FakeTransport transport;
    Session session(transport, ClientIdentity{"AlabasterScreen", "0.1.0", "u", "key"});
    transport.open();

    const JsonDocument identify = transport.last("server.connection.identify");
    CHECK(std::string(identify["params"]["type"] | "") == "display");
    CHECK(std::string(identify["params"]["api_key"] | "") == "key");

    transport.respond("server.connection.identify", R"({"connection_id":1})");
    transport.respond("server.info", R"({"klippy_state":"startup"})");
    CHECK(session.availability() == Availability::KlipperStarting);
    CHECK(transport.last("printer.objects.subscribe").isNull());

    transport.receive(R"({"jsonrpc":"2.0","method":"notify_klippy_ready"})");
    transport.respond("printer.objects.list", R"({"objects":["extruder","temperature_sensor chamber"]})");
    const JsonDocument subscribe = transport.last("printer.objects.subscribe");
    CHECK(subscribe["params"]["objects"]["print_stats"].size() == 5);
    CHECK(subscribe["params"]["objects"]["bed_mesh"].isNull());
    CHECK(subscribe["params"]["objects"]["temperature_sensor chamber"][0] == "temperature");
}

TEST_CASE("status updates reach the state, and a new file fetches its metadata") {
    FakeTransport transport;
    Session session(transport, ClientIdentity{});
    int changes = 0;
    session.set_change_handler([&] { ++changes; });
    connect_ready(transport);
    transport.respond("printer.objects.subscribe",
                      R"({"eventtime":1,"status":{"webhooks":{"state":"ready"},
                          "print_stats":{"state":"printing","filename":"a.gcode"}}})");
    CHECK(session.availability() == Availability::Ready);
    CHECK(session.state().job == JobState::Printing);
    CHECK(std::string(transport.last("server.files.metadata")["params"]["filename"] | "") == "a.gcode");

    transport.respond("server.files.metadata", R"({"estimated_time":1200})");
    REQUIRE(session.state().metadata.has_value());
    CHECK(*session.state().metadata->estimated_time == 1200);

    transport.receive(R"({"jsonrpc":"2.0","method":"notify_status_update",
                          "params":[{"extruder":{"temperature":210,"target":210}},1]})");
    CHECK(session.state().extruder.temperature == 210);
    CHECK(changes > 0);
}

TEST_CASE("a file replaced under the same name gets its own metadata") {
    FakeTransport transport;
    Session session(transport, ClientIdentity{});
    connect_ready(transport);
    const std::string printing =
        R"({"status":{"webhooks":{"state":"ready"},"print_stats":{"state":"printing","filename":"a.gcode"},
            "virtual_sdcard":{"file_position":600}}})";
    transport.respond("printer.objects.subscribe", printing);
    transport.respond("server.files.metadata", R"({"gcode_start_byte":100,"gcode_end_byte":1100})");
    CHECK(progress(session.state()) == doctest::Approx(0.5));
    const auto job = [&](const char* state) {
        transport.receive(std::string(R"({"jsonrpc":"2.0","method":"notify_status_update","params":[{"print_stats":{"state":")") +
                          state + R"("}},1]})");
    };
    const auto asked = [&] { return !transport.last("server.files.metadata").isNull(); };
    const std::string larger = R"({"gcode_start_byte":100,"gcode_end_byte":5100})";
    transport.sent.clear();

    SUBCASE("before the next print") {
        job("complete");
        CHECK_FALSE(asked());
        job("printing");
        REQUIRE(asked());
        transport.respond("server.files.metadata", larger);
        CHECK(progress(session.state()) == doctest::Approx(0.1));
    }
    SUBCASE("pausing and resuming is the same print") {
        job("paused");
        job("printing");
        CHECK_FALSE(asked());
    }
    SUBCASE("when Moonraker has read the file only after the start") {
        const auto file_changed = [&](const char* path) {
            transport.receive(std::string(R"({"jsonrpc":"2.0","method":"notify_filelist_changed","params":[
                {"action":"create_file","item":{"root":"gcodes","path":")") + path + R"("}}]})");
        };
        file_changed("b.gcode");
        CHECK_FALSE(asked());
        file_changed("a.gcode");
        REQUIRE(asked());
        transport.respond("server.files.metadata", larger);
        CHECK(progress(session.state()) == doctest::Approx(0.1));
    }
    SUBCASE("while the connection was down") {
        transport.close();
        connect_ready(transport);
        transport.respond("printer.objects.subscribe", printing);
        REQUIRE(asked());
        transport.respond("server.files.metadata", larger);
        CHECK(progress(session.state()) == doctest::Approx(0.1));
    }
    SUBCASE("and no metadata is better than the old file's") {
        job("complete");
        job("printing");
        transport.receive(R"({"jsonrpc":"2.0","id":)" +
                          std::to_string(transport.last("server.files.metadata")["id"].as<unsigned>()) +
                          R"(,"error":{"code":404,"message":"no metadata"}})");
        CHECK_FALSE(session.state().metadata.has_value());
    }
}

TEST_CASE("a dropped connection keeps the last-known state and says so") {
    FakeTransport transport;
    Session session(transport, ClientIdentity{});
    connect_ready(transport);
    transport.respond("printer.objects.subscribe",
                      R"({"status":{"webhooks":{"state":"ready"},"print_stats":{"state":"printing","filename":"a.gcode"}}})");

    transport.close();
    CHECK(session.availability() == Availability::MoonrakerReconnecting);
    CHECK(session.state().job == JobState::Printing);
}

TEST_CASE("never reached is connecting, not reconnecting") {
    FakeTransport transport;
    Session session(transport, ClientIdentity{});
    transport.open();
    transport.close();
    CHECK(session.availability() == Availability::MoonrakerConnecting);
}

TEST_CASE("a command lost with the connection reports failure") {
    FakeTransport transport;
    Session session(transport, ClientIdentity{});
    connect_ready(transport);
    bool failed = false;
    session.pause([&](const RpcError* error) { failed = error != nullptr; });
    transport.close();
    CHECK(failed);
}

TEST_CASE("presets leave a missing heater alone") {
    FakeTransport transport;
    Session session(transport, ClientIdentity{});
    connect_ready(transport);
    session.set_targets(230, std::nullopt, nullptr);
    CHECK(std::string(transport.last("printer.gcode.script")["params"]["script"] | "") ==
          "SET_HEATER_TEMPERATURE HEATER=extruder TARGET=230");
}

TEST_CASE("a printer that cannot list its objects still gets a screen") {
    FakeTransport transport;
    Session session(transport, ClientIdentity{});
    transport.open();
    transport.respond("server.connection.identify", R"({"connection_id":1})");
    transport.respond("server.info", R"({"klippy_state":"ready"})");
    const JsonDocument request = transport.last("printer.objects.list");
    transport.receive(R"({"jsonrpc":"2.0","id":)" + std::to_string(request["id"].as<unsigned>()) +
                      R"(,"error":{"code":-32601,"message":"nope"}})");
    CHECK_FALSE(transport.last("printer.objects.subscribe").isNull());
}

TEST_CASE("limits, the graph and the last job are fetched beside the subscription") {
    FakeTransport transport;
    Session session(transport, ClientIdentity{});
    connect_ready(transport);
    transport.respond("printer.objects.query",
                      R"({"status":{"configfile":{"settings":{"extruder":{"max_temp":300},"heater_bed":{"max_temp":120}}}}})");
    transport.respond("server.temperature_store", R"({"extruder":{"temperatures":[20,21.5]}})");
    transport.respond("server.history.list", R"({"count":1,"jobs":[{"filename":"a.gcode","status":"completed"}]})");
    CHECK(session.state().extruder.max_temperature == 300);
    CHECK(session.state().bed.max_temperature == 120);
    CHECK(session.temperatures().series("extruder").size() == 2);
    REQUIRE(session.state().last_job.has_value());

    transport.receive(R"({"jsonrpc":"2.0","method":"notify_history_changed",
                          "params":[{"action":"added","job":{"filename":"b.gcode","status":"in_progress"}}]})");
    CHECK(session.state().last_job->filename == "a.gcode");
    transport.receive(R"({"jsonrpc":"2.0","method":"notify_history_changed",
                          "params":[{"action":"finished","job":{"filename":"b.gcode","status":"cancelled"}}]})");
    CHECK(session.state().last_job->filename == "b.gcode");
    CHECK(session.state().last_job->outcome == JobState::Cancelled);
}

TEST_CASE("the first enabled camera is known, and follows Moonraker's changes") {
    FakeTransport transport;
    Session session(transport, ClientIdentity{});
    connect_ready(transport);
    CHECK_FALSE(session.camera().has_value());
    transport.respond("server.webcams.list", R"({"webcams":[{"name":"off","enabled":false,"snapshot_url":"/off"},
        {"name":"bed","snapshot_url":"/webcam/?action=snapshot","flip_vertical":true,"rotation":90}]})");
    REQUIRE(session.camera().has_value());
    CHECK(session.camera()->snapshot_url == "/webcam/?action=snapshot");
    CHECK(session.camera()->orientation.flip_vertical);
    CHECK(session.camera()->orientation.degrees == 90);

    transport.receive(R"({"jsonrpc":"2.0","method":"notify_webcams_changed",
                          "params":[{"webcams":[{"name":"bed","stream_url":"/webcam/?action=stream"}]}]})");
    REQUIRE(session.camera().has_value());
    CHECK(session.camera()->snapshot_url == "/webcam/?action=snapshot");
    transport.receive(R"({"jsonrpc":"2.0","method":"notify_webcams_changed","params":[{"webcams":[]}]})");
    CHECK_FALSE(session.camera().has_value());
}
