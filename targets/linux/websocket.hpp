#pragma once

#include "alabaster_screen/transport.hpp"

#include <sys/socket.h>

#include <chrono>
#include <cstdint>
#include <future>
#include <string>
#include <vector>

namespace alabaster_screen::app {

struct Address {
    sockaddr_storage data{};
    socklen_t size = 0;
};

/** Blocks for as long as the resolver takes. Empty when the name is unknown. */
std::vector<Address> resolve(const std::string& host, int port);

/**
 * Moonraker's WebSocket over plain TCP. Never blocks: everything happens in
 * `service()`, which the main loop calls at least every 100 ms, and at once
 * when `fd()` is ready for `events()`.
 */
class WebSocket final : public Transport {
public:
    WebSocket(std::string host, int port);
    ~WebSocket() override;

    void set_handlers(Handlers handlers) override { handlers_ = std::move(handlers); }
    bool send(std::string_view text) override;
    bool is_open() const override { return state_ == State::Open; }

    /** -1 while there is nothing to wait for. */
    int fd() const { return fd_; }
    short events() const;
    void service();

private:
    enum class State { Waiting, Resolving, Connecting, Handshaking, Open };
    using Clock = std::chrono::steady_clock;

    void connect_next();
    void start_handshake();
    void finish_handshake();
    bool receive();
    bool flush();
    bool read_frames();
    void queue_frame(std::uint8_t opcode, std::string_view payload);
    void disconnect();

    std::string host_;
    int port_;
    Handlers handlers_;
    State state_ = State::Waiting;
    int fd_ = -1;
    std::future<std::vector<Address>> resolving_;
    std::vector<Address> addresses_;
    Clock::time_point retry_at_{};
    Clock::time_point deadline_{};
    Clock::time_point heard_at_{};
    bool pinged_ = false;
    std::string in_;
    std::string out_;
    std::string message_;
};

} // namespace alabaster_screen::app
