#include "alabaster_screen/session.hpp"

#include "fake_transport.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;
using testing::FakeTransport;

namespace {

Host read_stats(const char* json) {
    JsonDocument stats;
    deserializeJson(stats, json);
    Host host;
    apply_host_stats(host, stats);
    return host;
}

struct Printer {
    FakeTransport transport;
    Session session{transport, ClientIdentity{}};

    explicit Printer(const std::string& job) {
        transport.open();
        transport.respond("server.connection.identify", "{}");
        transport.respond("server.info", R"({"klippy_state":"ready"})");
        transport.respond("printer.objects.list", R"({"objects":[]})");
        transport.respond("printer.objects.subscribe",
                          R"({"status":{"webhooks":{"state":"ready"},"print_stats":{"state":")" + job + "\"}}}");
        transport.sent.clear();
    }
};

} // namespace

TEST_CASE("the computer's readings are Moonraker's") {
    const Host pi = read_stats(R"({"cpu_temp":52,"system_cpu_usage":{"cpu":12.5},"system_uptime":90000.5,
        "system_memory":{"total":2048,"used":1024},"throttled_state":{"bits":0,"flags":[]}})");
    CHECK(pi.loaded);
    CHECK(pi.cpu == 12.5);
    CHECK(pi.memory_total == 2048 * 1024);
    CHECK(pi.temperature == 52);
    CHECK(pi.power == HostPower::Good);

    const Host other = read_stats(R"({"cpu_temp":null,"throttled_state":null})");
    CHECK_FALSE(other.temperature);
    CHECK_FALSE(other.power);
}

TEST_CASE("low voltage now outranks a slow processor, and that outranks the past") {
    const auto power = [](int bits) {
        return read_stats((R"({"throttled_state":{"bits":)" + std::to_string(bits) + "}}").c_str()).power;
    };
    CHECK(power(0x50005) == HostPower::Low);
    CHECK(power(0x50004) == HostPower::Throttled);
    CHECK(power(0x50000) == HostPower::WasLow);
}

TEST_CASE("the operating system stands in for a computer without a model") {
    Host host;
    JsonDocument info;
    deserializeJson(info, R"({"cpu_info":{"cpu_count":4,"model":""},"distribution":{"name":"Debian"}})");
    apply_system_info(host, info);
    CHECK(host.model == "Debian");
    CHECK(host.cores == 4);
}

TEST_CASE("one question about the readings is on its way at a time, also after a lost connection") {
    Printer printer("standby");
    printer.session.fetch_host_stats();
    printer.session.fetch_host_stats();
    CHECK(printer.transport.sent.size() == 1);
    printer.transport.close();
    printer.transport.open();
    printer.transport.sent.clear();
    printer.session.fetch_host_stats();
    CHECK(printer.transport.sent.size() == 1);
}

TEST_CASE("each restart reaches what it names") {
    const auto sent = [](Restart restart) {
        Printer printer("standby");
        printer.session.restart(restart, nullptr);
        REQUIRE(printer.transport.sent.size() == 1);
        JsonDocument request;
        deserializeJson(request, printer.transport.sent[0]);
        return std::string(request["method"] | "") + " " + (request["params"]["service"] | "");
    };
    CHECK(sent(Restart::Klipper) == "printer.restart ");
    CHECK(sent(Restart::Firmware) == "printer.firmware_restart ");
    CHECK(sent(Restart::Moonraker) == "machine.services.restart moonraker");
    CHECK(sent(Restart::Screen) == "machine.services.restart AlabasterScreen");
    CHECK(sent(Restart::Host) == "machine.reboot ");
    CHECK(sent(Restart::ShutDown) == "machine.shutdown ");
}

TEST_CASE("only the screen restarts during a print") {
    for (const char* job : {"printing", "paused"}) {
        Printer printer(job);
        for (Restart restart :
             {Restart::Klipper, Restart::Firmware, Restart::Moonraker, Restart::Host, Restart::ShutDown}) {
            printer.session.restart(restart, nullptr);
        }
        CHECK(printer.transport.sent.empty());
        printer.session.restart(Restart::Screen, nullptr);
        CHECK(printer.transport.sent.size() == 1);
    }
}

TEST_CASE("nothing restarts while an update is being installed") {
    Printer printer("standby");
    printer.transport.receive(R"({"jsonrpc":"2.0","method":"notify_update_response",
        "params":[{"application":"system","message":"Unpacking","complete":false}]})");
    printer.session.restart(Restart::ShutDown, nullptr);
    printer.session.restart(Restart::Screen, nullptr);
    CHECK(printer.transport.sent.empty());
}
