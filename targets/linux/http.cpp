#include "http.hpp"

#include "websocket.hpp"

#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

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

HttpTarget moonraker_target(const PrinterEntry& printer, const std::string& url_path) {
    return {printer.moonraker_host, printer.moonraker_port, url_path, printer.moonraker_api_key};
}

std::optional<HttpTarget> camera_target(const PrinterEntry& printer, const std::string& url) {
    const auto unsafe = [](char c) { return static_cast<unsigned char>(c) <= ' ' || c == 0x7F; };
    if (url.empty() || std::any_of(url.begin(), url.end(), unsafe)) return std::nullopt;
    const auto scheme = url.find("://");
    if (scheme == std::string::npos || scheme > url.find_first_of("/?")) {
        return HttpTarget{printer.moonraker_host, 80, url[0] == '/' ? url : "/" + url, {}};
    }
    if (url.compare(0, scheme, "http") != 0) return std::nullopt;
    const auto host = scheme + 3;
    const auto end = std::min(url.find_first_of("/?", host), url.size());
    HttpTarget target{url.substr(host, end - host), 80, url.substr(end), {}};
    if (target.path.empty() || target.path[0] != '/') target.path.insert(0, "/");
    if (const auto colon = target.host.rfind(':'); colon != std::string::npos) {
        target.port = std::atoi(target.host.c_str() + colon + 1);
        target.host.erase(colon);
    }
    if (target.host.empty() || target.port <= 0 || target.port > 65535) return std::nullopt;
    return target;
}

std::optional<std::string> http_get(const HttpTarget& target) {
    int fd = -1;
    for (const Address& address : resolve(target.host, target.port)) {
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
    std::string request = "GET " + target.path + " HTTP/1.0\r\nHost: " + target.host + "\r\n";
    if (!target.api_key.empty()) request += "X-Api-Key: " + target.api_key + "\r\n";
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
