#pragma once

#include "alabaster_screen/transport.hpp"

#include <ArduinoJson.h>

#include <string>
#include <vector>

namespace alabaster_screen::testing {

class FakeTransport final : public Transport {
public:
    void set_handlers(Handlers handlers) override { handlers_ = std::move(handlers); }

    bool send(std::string_view text) override {
        if (!open_) return false;
        sent.emplace_back(text);
        return true;
    }

    bool is_open() const override { return open_; }

    void open() {
        open_ = true;
        if (handlers_.on_open) handlers_.on_open();
    }

    void close() {
        open_ = false;
        if (handlers_.on_close) handlers_.on_close();
    }

    void receive(const std::string& text) {
        if (handlers_.on_message) handlers_.on_message(text);
    }

    /** The last request sent with `method`, parsed; null when there was none. */
    JsonDocument last(const std::string& method) const {
        for (auto it = sent.rbegin(); it != sent.rend(); ++it) {
            JsonDocument doc;
            deserializeJson(doc, *it);
            if (method == (doc["method"] | "")) return doc;
        }
        return JsonDocument();
    }

    /** Answers the last request for `method` with a raw JSON result. */
    void respond(const std::string& method, const std::string& result_json) {
        const JsonDocument request = last(method);
        receive("{\"jsonrpc\":\"2.0\",\"id\":" + std::to_string(request["id"].as<unsigned>()) +
                ",\"result\":" + result_json + "}");
    }

    std::vector<std::string> sent;

private:
    Handlers handlers_;
    bool open_ = false;
};

} // namespace alabaster_screen::testing
