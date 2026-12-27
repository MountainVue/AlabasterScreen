#include "websocket.hpp"

#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <random>
#include <utility>

namespace alabaster_screen::app {

namespace {

using namespace std::chrono_literals;

constexpr auto kRetryDelay = 2s;
constexpr auto kConnectTimeout = 10s;
// Moonraker sends its own statistics every second, so silence means a dead link.
constexpr auto kPingAfter = 10s;
constexpr auto kGiveUpAfter = 20s;

constexpr std::size_t kMaxMessage = 32u << 20;
constexpr std::size_t kMaxHandshake = 16u << 10;
/** Bytes taken in one go, so a large answer cannot hold up the screen. */
constexpr std::size_t kReadBudget = 1u << 20;

enum Opcode : std::uint8_t { kContinuation = 0, kText = 1, kBinary = 2, kClose = 8, kPing = 9, kPong = 10 };

std::string random_bytes(std::size_t count) {
    static std::random_device device;
    std::string bytes(count, '\0');
    for (char& byte : bytes) byte = static_cast<char>(device() & 0xFF);
    return bytes;
}

std::string base64(const std::string& bytes) {
    static constexpr char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string text;
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        std::uint32_t group = 0;
        for (std::size_t j = 0; j < 3; ++j) {
            group = (group << 8) | (i + j < bytes.size() ? static_cast<std::uint8_t>(bytes[i + j]) : 0);
        }
        for (std::size_t j = 0; j < 4; ++j) {
            text += i + j <= bytes.size() ? kAlphabet[(group >> (18 - 6 * j)) & 0x3F] : '=';
        }
    }
    return text;
}

} // namespace

std::vector<Address> resolve(const std::string& host, int port) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found = nullptr;
    std::vector<Address> addresses;
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &found) != 0) return addresses;
    for (const addrinfo* entry = found; entry != nullptr; entry = entry->ai_next) {
        Address address;
        std::memcpy(&address.data, entry->ai_addr, entry->ai_addrlen);
        address.size = entry->ai_addrlen;
        addresses.push_back(address);
    }
    freeaddrinfo(found);
    return addresses;
}

WebSocket::WebSocket(std::string host, int port) : host_(std::move(host)), port_(port) {}

WebSocket::~WebSocket() {
    if (fd_ >= 0) close(fd_);
}

short WebSocket::events() const {
    if (state_ == State::Connecting) return POLLOUT;
    return static_cast<short>(out_.empty() ? POLLIN : POLLIN | POLLOUT);
}

bool WebSocket::send(std::string_view text) {
    if (state_ != State::Open) return false;
    queue_frame(kText, text);
    return true;
}

void WebSocket::service() {
    const auto now = Clock::now();
    switch (state_) {
    case State::Waiting:
        if (now < retry_at_) return;
        resolving_ = std::async(std::launch::async, resolve, host_, port_);
        state_ = State::Resolving;
        return;
    case State::Resolving:
        if (resolving_.wait_for(0s) != std::future_status::ready) return;
        addresses_ = resolving_.get();
        connect_next();
        return;
    case State::Connecting: {
        pollfd ready{fd_, POLLOUT, 0};
        if (poll(&ready, 1, 0) > 0) {
            int error = 0;
            socklen_t size = sizeof error;
            getsockopt(fd_, SOL_SOCKET, SO_ERROR, &error, &size);
            if (error == 0) {
                start_handshake();
            } else {
                connect_next();
            }
        } else if (now > deadline_) {
            connect_next();
        }
        return;
    }
    case State::Handshaking:
        if (!flush() || !receive() || now > deadline_) {
            disconnect();
            return;
        }
        finish_handshake();
        return;
    case State::Open:
        if (!receive()) {
            // What arrived before the connection ended still counts.
            read_frames();
            disconnect();
            return;
        }
        if (!read_frames()) {
            disconnect();
            return;
        }
        if (now - heard_at_ > kGiveUpAfter) {
            disconnect();
            return;
        }
        if (now - heard_at_ > kPingAfter && !pinged_) {
            pinged_ = true;
            queue_frame(kPing, {});
        }
        if (!flush()) disconnect();
        return;
    }
}

void WebSocket::connect_next() {
    while (true) {
        if (fd_ >= 0) close(fd_);
        fd_ = -1;
        if (addresses_.empty()) {
            disconnect();
            return;
        }
        const Address address = addresses_.front();
        addresses_.erase(addresses_.begin());
        fd_ = socket(address.data.ss_family, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
        if (fd_ < 0) continue;
        const int on = 1;
        setsockopt(fd_, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
        deadline_ = Clock::now() + kConnectTimeout;
        const int result = connect(fd_, reinterpret_cast<const sockaddr*>(&address.data), address.size);
        if (result == 0 || errno == EINPROGRESS) {
            state_ = State::Connecting;
            return;
        }
    }
}

void WebSocket::start_handshake() {
    in_.clear();
    message_.clear();
    out_ = "GET /websocket HTTP/1.1\r\nHost: " + host_ + ":" + std::to_string(port_) +
           "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: " +
           base64(random_bytes(16)) + "\r\n\r\n";
    state_ = State::Handshaking;
}

void WebSocket::finish_handshake() {
    const auto end = in_.find("\r\n\r\n");
    if (end == std::string::npos) {
        if (in_.size() > kMaxHandshake) disconnect();
        return;
    }
    if (in_.compare(0, 12, "HTTP/1.1 101") != 0) {
        std::cerr << "Moonraker refused the connection: " << in_.substr(0, in_.find("\r\n")) << "\n";
        disconnect();
        return;
    }
    in_.erase(0, end + 4);
    state_ = State::Open;
    heard_at_ = Clock::now();
    pinged_ = false;
    if (handlers_.on_open) handlers_.on_open();
    if (!read_frames() || !flush()) disconnect();
}

bool WebSocket::receive() {
    char buffer[16384];
    for (std::size_t taken = 0; taken < kReadBudget;) {
        const ssize_t count = recv(fd_, buffer, sizeof buffer, 0);
        if (count > 0) {
            in_.append(buffer, static_cast<std::size_t>(count));
            taken += static_cast<std::size_t>(count);
            heard_at_ = Clock::now();
            pinged_ = false;
        } else if (count < 0 && errno == EINTR) {
            continue;
        } else {
            return count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK);
        }
    }
    return true;
}

bool WebSocket::flush() {
    while (!out_.empty()) {
        const ssize_t count = ::send(fd_, out_.data(), out_.size(), MSG_NOSIGNAL);
        if (count > 0) {
            out_.erase(0, static_cast<std::size_t>(count));
        } else if (count < 0 && errno == EINTR) {
            continue;
        } else {
            return count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK);
        }
    }
    return true;
}

bool WebSocket::read_frames() {
    std::size_t at = 0;
    bool alive = true;
    while (alive) {
        const auto byte = [&](std::size_t offset) { return static_cast<std::uint8_t>(in_[at + offset]); };
        const std::size_t available = in_.size() - at;
        if (available < 2) break;
        const bool final = (byte(0) & 0x80) != 0;
        const std::uint8_t opcode = byte(0) & 0x0F;
        std::uint64_t length = byte(1) & 0x7F;
        std::size_t header = 2;
        if (length >= 126) {
            const std::size_t extra = length == 126 ? 2 : 8;
            if (available < header + extra) break;
            length = 0;
            for (std::size_t i = 0; i < extra; ++i) length = (length << 8) | byte(header + i);
            header += extra;
        }
        const bool masked = (byte(1) & 0x80) != 0; // servers must not mask
        if (masked || length > kMaxMessage) {
            alive = false;
            break;
        }
        if (available - header < length) break;
        const std::string_view payload(in_.data() + at + header, static_cast<std::size_t>(length));
        at += header + static_cast<std::size_t>(length);

        switch (opcode) {
        case kText:
        case kBinary:
        case kContinuation:
            if (final && opcode != kContinuation) {
                if (handlers_.on_message) handlers_.on_message(payload);
                break;
            }
            if (opcode != kContinuation) message_.clear();
            if (message_.size() + payload.size() > kMaxMessage) {
                alive = false;
                break;
            }
            message_ += payload;
            if (final) {
                if (handlers_.on_message) handlers_.on_message(message_);
                message_.clear();
            }
            break;
        case kPing: queue_frame(kPong, payload); break;
        case kPong: break;
        case kClose:
        default: alive = false; break;
        }
    }
    in_.erase(0, at);
    return alive;
}

void WebSocket::queue_frame(std::uint8_t opcode, std::string_view payload) {
    out_ += static_cast<char>(0x80 | opcode);
    const std::size_t size = payload.size();
    if (size < 126) {
        out_ += static_cast<char>(0x80 | size);
    } else {
        const int bytes = size <= 0xFFFF ? 2 : 8;
        out_ += static_cast<char>(0x80 | (bytes == 2 ? 126 : 127));
        for (int i = bytes - 1; i >= 0; --i) out_ += static_cast<char>((static_cast<std::uint64_t>(size) >> (8 * i)) & 0xFF);
    }
    const std::string mask = random_bytes(4);
    out_ += mask;
    for (std::size_t i = 0; i < size; ++i) out_ += static_cast<char>(payload[i] ^ mask[i % 4]);
}

void WebSocket::disconnect() {
    const bool was_open = state_ == State::Open;
    if (fd_ >= 0) close(fd_);
    fd_ = -1;
    in_.clear();
    out_.clear();
    addresses_.clear();
    retry_at_ = Clock::now() + kRetryDelay;
    state_ = State::Waiting;
    if (was_open && handlers_.on_close) handlers_.on_close();
}

} // namespace alabaster_screen::app
