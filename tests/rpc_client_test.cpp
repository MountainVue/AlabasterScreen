#include "alabaster_screen/rpc_client.hpp"

#include "fake_transport.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;
using testing::FakeTransport;

namespace {
// The session normally routes the transport's frames to its client.
void route(FakeTransport& transport, RpcClient& rpc) {
    transport.set_handlers({{}, {}, [&rpc](std::string_view text) { rpc.handle_message(text); }});
}
} // namespace

TEST_CASE("a response reaches the request it answers") {
    FakeTransport transport;
    transport.open();
    RpcClient rpc(transport);
    route(transport, rpc);
    int answered = 0;
    rpc.call("server.info", [&](JsonVariantConst result, const RpcError* error) {
        CHECK(error == nullptr);
        CHECK(std::string(result["klippy_state"] | "") == "ready");
        ++answered;
    });
    transport.respond("server.info", R"({"klippy_state":"ready"})");
    CHECK(answered == 1);
    CHECK(rpc.pending_count() == 0);
}

TEST_CASE("an error response is reported as an error") {
    FakeTransport transport;
    transport.open();
    RpcClient rpc(transport);
    route(transport, rpc);
    int code = 0;
    rpc.call("printer.print.pause", [&](JsonVariantConst, const RpcError* error) { code = error ? error->code : 0; });
    const auto id = transport.last("printer.print.pause")["id"].as<unsigned>();
    transport.receive("{\"jsonrpc\":\"2.0\",\"id\":" + std::to_string(id) +
                      ",\"error\":{\"code\":400,\"message\":\"Not printing\"}}");
    CHECK(code == 400);
}

TEST_CASE("a closed connection fails every pending call and never resends it") {
    FakeTransport transport;
    transport.open();
    RpcClient rpc(transport);
    route(transport, rpc);
    int failed = 0;
    rpc.call("printer.print.cancel", [&](JsonVariantConst, const RpcError* error) {
        CHECK(error->code == RpcClient::kConnectionLostCode);
        ++failed;
    });
    transport.close();
    rpc.fail_pending("closed");
    transport.open();
    CHECK(failed == 1);
    CHECK(transport.sent.size() == 1);
}

TEST_CASE("a call while disconnected fails at once") {
    FakeTransport transport;
    RpcClient rpc(transport);
    route(transport, rpc);
    int code = 0;
    rpc.call("server.info", [&](JsonVariantConst, const RpcError* error) { code = error->code; });
    CHECK(code == RpcClient::kNotSentCode);
    CHECK(rpc.pending_count() == 0);
}

TEST_CASE("process statistics are dropped before parsing") {
    FakeTransport transport;
    transport.open();
    RpcClient rpc(transport);
    route(transport, rpc);
    int notifications = 0;
    rpc.set_notification_handler([&](std::string_view, JsonArrayConst) { ++notifications; });
    transport.receive(R"({"jsonrpc":"2.0","method":"notify_proc_stat_update","params":[{}]})");
    transport.receive(R"({"jsonrpc":"2.0","method":"notify_klippy_ready"})");
    CHECK(notifications == 1);
}
