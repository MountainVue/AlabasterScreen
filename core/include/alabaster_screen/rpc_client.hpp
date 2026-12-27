#pragma once

#include "alabaster_screen/transport.hpp"

#include <ArduinoJson.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace alabaster_screen {

struct RpcError {
    int code = 0;
    std::string message;
};

/**
 * JSON-RPC 2.0 over a Transport: numbers requests, matches responses to them,
 * and hands notifications to one handler.
 */
class RpcClient {
public:
    /** `error` is null on success. `result` is only valid during the call. */
    using ResultHandler = std::function<void(JsonVariantConst result, const RpcError* error)>;
    using NotificationHandler = std::function<void(std::string_view method, JsonArrayConst params)>;

    explicit RpcClient(Transport& transport);

    /**
     * Sends a request. When it cannot be sent, `on_result` is called at once
     * with an error and the call is not retried later.
     */
    void call(std::string_view method, JsonVariantConst params, ResultHandler on_result);
    void call(std::string_view method, ResultHandler on_result);

    void set_notification_handler(NotificationHandler handler);

    void handle_message(std::string_view text);

    /**
     * Answers every outstanding request with an error. Called when the
     * connection drops: a mutating command is never replayed on a new socket,
     * so its caller has to learn it failed.
     */
    void fail_pending(std::string_view reason);

    std::size_t pending_count() const { return pending_.size(); }

    static constexpr int kNotSentCode = -1;
    static constexpr int kConnectionLostCode = -2;

private:
    Transport& transport_;
    std::uint32_t next_id_ = 1;
    std::map<std::uint32_t, ResultHandler> pending_;
    NotificationHandler on_notification_;
};

} // namespace alabaster_screen
