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
    const JsonDocument subscribe = transport.last("printer.objects.subscribe");
    CHECK(subscribe["params"]["objects"]["print_stats"].size() == 5);
    CHECK(subscribe["params"]["objects"]["toolhead"].isNull());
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
