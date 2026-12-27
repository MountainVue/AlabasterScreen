#include "http.hpp"

#include "websocket.hpp"

#include <sys/time.h>
#include <unistd.h>

#include <cctype>
#include <cstdio>

namespace alabaster_screen::app {

namespace {

constexpr std::size_t kMaxResponse = 8u << 20;

bool send_all(int fd, const std::string& text) {
    for (std::size_t sent = 0; sent < text.size();) {
        const ssize_t count = send(fd, text.data() + sent, text.size() - sent, MSG_NOSIGNAL);
        if (count <= 0) return false;
        sent += static_cast<std::size_t>(count);
    }
    return true;
}

} // namespace

std::string gcode_url(const std::string& relative_path) {
    std::string url = "/server/files/gcodes/";
    for (const char c : relative_path) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte < 0x80 && (std::isalnum(byte) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~')) {
            url += c;
        } else {
            char escaped[4];
            std::snprintf(escaped, sizeof escaped, "%%%02X", static_cast<unsigned>(byte));
            url += escaped;
        }
    }
    return url;
}

std::optional<std::string> http_get(const PrinterEntry& printer, const std::string& url_path) {
    int fd = -1;
    for (const Address& address : resolve(printer.moonraker_host, printer.moonraker_port)) {
        fd = socket(address.data.ss_family, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (fd < 0) continue;
        const timeval timeout{5, 0};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
        if (connect(fd, reinterpret_cast<const sockaddr*>(&address.data), address.size) == 0) break;
        close(fd);
        fd = -1;
    }
    if (fd < 0) return std::nullopt;

    // HTTP/1.0, so the body is never chunked and ends with the connection.
    std::string request = "GET " + url_path + " HTTP/1.0\r\nHost: " + printer.moonraker_host + "\r\n";
    if (!printer.moonraker_api_key.empty()) request += "X-Api-Key: " + printer.moonraker_api_key + "\r\n";
    request += "Connection: close\r\n\r\n";

    std::string response;
    bool complete = false;
    if (send_all(fd, request)) {
        char buffer[16384];
        ssize_t count = 0;
        while (response.size() < kMaxResponse && (count = recv(fd, buffer, sizeof buffer, 0)) > 0) {
            response.append(buffer, static_cast<std::size_t>(count));
        }
        complete = count == 0;
    }
    close(fd);

    const auto body = response.find("\r\n\r\n");
    const auto status = response.find(' ');
    if (!complete || body == std::string::npos || response.compare(status + 1, 3, "200") != 0) return std::nullopt;
    return response.substr(body + 4);
}

} // namespace alabaster_screen::app
