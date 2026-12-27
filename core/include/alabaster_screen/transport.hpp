#pragma once

#include <functional>
#include <string_view>

namespace alabaster_screen {

/**
 * A text-frame WebSocket connection to Moonraker. Each target implements it
 * with whatever its platform offers; the core never sees a socket.
 *
 * Reconnecting is the implementation's job. It reports every transition
 * through the handlers, and `on_open` fires again after each reconnect.
 */
class Transport {
public:
    struct Handlers {
        std::function<void()> on_open;
        std::function<void()> on_close;
        std::function<void(std::string_view)> on_message;
    };

    virtual ~Transport() = default;

    virtual void set_handlers(Handlers handlers) = 0;

    /** Returns false when the frame could not be queued, e.g. while closed. */
    virtual bool send(std::string_view text) = 0;

    virtual bool is_open() const = 0;
};

} // namespace alabaster_screen
