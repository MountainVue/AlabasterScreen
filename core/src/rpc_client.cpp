#include "alabaster_screen/rpc_client.hpp"

#include <utility>
#include <vector>

namespace alabaster_screen {

namespace {

// Moonraker pushes this to every socket once a second and it cannot be
// declined. Recognising it from the first bytes keeps a microcontroller from
// parsing a kilobyte of host CPU statistics nobody asked for.
constexpr std::string_view kProcStatMethod = "\"notify_proc_stat_update\"";
constexpr std::size_t kMethodScanBytes = 64;

bool is_proc_stat(std::string_view text) {
    return text.substr(0, kMethodScanBytes).find(kProcStatMethod) != std::string_view::npos;
}

} // namespace

RpcClient::RpcClient(Transport& transport) : transport_(transport) {}

void RpcClient::call(std::string_view method, ResultHandler on_result) {
    call(method, JsonVariantConst(), std::move(on_result));
}

void RpcClient::call(std::string_view method, JsonVariantConst params, ResultHandler on_result) {
    const std::uint32_t id = next_id_++;

    JsonDocument request;
    request["jsonrpc"] = "2.0";
    request["method"] = method;
    if (!params.isNull()) {
        request["params"] = params;
    }
    request["id"] = id;

    std::string text;
    serializeJson(request, text);

    if (!transport_.send(text)) {
        if (on_result) {
            const RpcError error{kNotSentCode, "not connected"};
            on_result(JsonVariantConst(), &error);
        }
        return;
    }
    pending_.emplace(id, std::move(on_result));
}

void RpcClient::set_notification_handler(NotificationHandler handler) {
    on_notification_ = std::move(handler);
}

void RpcClient::handle_message(std::string_view text) {
    if (is_proc_stat(text)) {
        return;
    }

    JsonDocument message;
    if (deserializeJson(message, text.data(), text.size())) {
        return;
    }

    JsonVariantConst id = message["id"];
    if (id.is<std::uint32_t>()) {
        auto found = pending_.find(id.as<std::uint32_t>());
        if (found == pending_.end()) {
            return;
        }
        ResultHandler handler = std::move(found->second);
        pending_.erase(found);
        if (!handler) {
            return;
        }
        JsonVariantConst error = message["error"];
        if (!error.isNull()) {
            const RpcError rpc_error{error["code"] | 0, error["message"] | std::string()};
            handler(JsonVariantConst(), &rpc_error);
        } else {
            handler(message["result"], nullptr);
        }
        return;
    }

    const char* method = message["method"];
    if (method != nullptr && on_notification_) {
        on_notification_(method, message["params"].as<JsonArrayConst>());
    }
}

void RpcClient::fail_pending(std::string_view reason) {
    std::vector<ResultHandler> handlers;
    handlers.reserve(pending_.size());
    for (auto& entry : pending_) {
        handlers.push_back(std::move(entry.second));
    }
    pending_.clear();

    const RpcError error{kConnectionLostCode, std::string(reason)};
    for (auto& handler : handlers) {
        if (handler) {
            handler(JsonVariantConst(), &error);
        }
    }
}

} // namespace alabaster_screen
