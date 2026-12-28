#include "network.hpp"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstring>
#include <fstream>
#include <sstream>

extern char** environ;

namespace alabaster_screen::app {

namespace {

struct Output {
    int status = -1;
    std::string text;
};

/**
 * Runs nmcli without a shell. `input` goes to its standard input, since
 * everyone on the computer can read the arguments.
 */
Output nmcli(const std::vector<std::string>& arguments, const std::string& input = {}) {
    // A socket rather than a pipe: writing to it when nmcli has ended must not raise SIGPIPE.
    int in[2], out[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, in) != 0) return {};
    if (pipe2(out, O_CLOEXEC) != 0) {
        close(in[0]);
        close(in[1]);
        return {};
    }

    std::vector<std::string> words{"nmcli"};
    words.insert(words.end(), arguments.begin(), arguments.end());
    std::vector<char*> argv;
    for (std::string& word : words) argv.push_back(word.data());
    argv.push_back(nullptr);
    std::string english = "LC_ALL=C.UTF-8";
    std::vector<char*> environment;
    for (char** entry = environ; *entry != nullptr; ++entry) {
        if (std::strncmp(*entry, "LC_ALL=", 7) != 0) environment.push_back(*entry);
    }
    environment.push_back(english.data());
    environment.push_back(nullptr);

    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_adddup2(&files, in[1], STDIN_FILENO);
    posix_spawn_file_actions_adddup2(&files, out[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&files, out[1], STDERR_FILENO);
    pid_t child = 0;
    const bool started = posix_spawnp(&child, "nmcli", &files, nullptr, argv.data(), environment.data()) == 0;
    posix_spawn_file_actions_destroy(&files);
    close(in[1]);
    close(out[1]);

    Output result;
    if (started) {
        if (!input.empty()) send(in[0], input.data(), input.size(), MSG_NOSIGNAL);
        shutdown(in[0], SHUT_WR);
        char buffer[4096];
        ssize_t size = 0;
        while ((size = read(out[0], buffer, sizeof buffer)) > 0 || (size < 0 && errno == EINTR)) {
            if (size > 0) result.text.append(buffer, static_cast<std::size_t>(size));
        }
        int status = 0;
        while (waitpid(child, &status, 0) < 0 && errno == EINTR) {}
        if (WIFEXITED(status)) result.status = WEXITSTATUS(status);
    }
    close(in[0]);
    close(out[0]);
    return result;
}

std::vector<std::vector<std::string>> table(const Output& output) {
    std::vector<std::vector<std::string>> rows;
    std::istringstream lines(output.status == 0 ? output.text : std::string());
    for (std::string line; std::getline(lines, line);) rows.push_back(split_terse(line));
    return rows;
}

/** The one the computer sends through, or empty. */
std::string default_interface() {
    std::ifstream routes("/proc/net/route");
    std::string line, best;
    std::getline(routes, line);
    long lowest = LONG_MAX;
    while (std::getline(routes, line)) {
        std::istringstream fields(line);
        std::string interface, destination, gateway, flags, references, uses;
        long metric = 0;
        if (!(fields >> interface >> destination >> gateway >> flags >> references >> uses >> metric)) continue;
        if (destination != "00000000" || metric >= lowest) continue;
        lowest = metric;
        best = interface;
    }
    return best;
}

void read_address(Network& network) {
    ifaddrs* all = nullptr;
    if (getifaddrs(&all) != 0) return;
    const std::string preferred = default_interface();
    for (const ifaddrs* entry = all; entry != nullptr; entry = entry->ifa_next) {
        if (entry->ifa_addr == nullptr || entry->ifa_addr->sa_family != AF_INET) continue;
        if ((entry->ifa_flags & IFF_LOOPBACK) != 0 || (entry->ifa_flags & IFF_UP) == 0) continue;
        const std::string name = entry->ifa_name;
        const std::string folder = "/sys/class/net/" + name;
        // With no way out, a real adapter's address still leads here; a container's does not.
        if (name != preferred && (!preferred.empty() || access((folder + "/device").c_str(), F_OK) != 0)) continue;
        char text[INET_ADDRSTRLEN] = "";
        const auto* address = reinterpret_cast<const sockaddr_in*>(entry->ifa_addr);
        inet_ntop(AF_INET, &address->sin_addr, text, sizeof text);
        network.address = text;
        network.wireless = access((folder + "/wireless").c_str(), F_OK) == 0;
        break;
    }
    freeifaddrs(all);
}

/** The id of each saved connection, with the name of its network. */
std::vector<std::pair<std::string, std::string>> saved_networks() {
    std::vector<std::pair<std::string, std::string>> result;
    for (const auto& row : table(nmcli({"--terse", "--fields", "UUID,TYPE", "connection", "show"}))) {
        if (row.size() < 2 || row[1] != "802-11-wireless") continue;
        const auto name = table(nmcli({"--get-values", "802-11-wireless.ssid", "connection", "show", "uuid", row[0]}));
        if (!name.empty()) result.emplace_back(row[0], name[0][0]);
    }
    return result;
}

Network read_network(bool search) {
    Network network;
    network.loaded = true;
    char hostname[256] = "";
    if (gethostname(hostname, sizeof hostname - 1) == 0) network.hostname = hostname;
    read_address(network);

    const Output devices = nmcli({"--terse", "--fields", "TYPE,STATE", "device", "status"});
    network.managed = devices.status == 0;
    for (const auto& row : table(devices)) {
        if (row.size() < 2 || row[0] != "wifi") continue;
        network.has_wifi = true;
        if (row[1] == "unmanaged") network.managed = false;
    }
    if (!network.managed || !network.has_wifi) return network;

    const auto list = [](const char* rescan) {
        return nmcli({"--terse", "--fields", "IN-USE,SSID,SIGNAL,SECURITY", "device", "wifi", "list", "--rescan", rescan});
    };
    Output found = list(search ? "yes" : "no");
    if (found.status != 0 && search) found = list("no");
    if (found.status == 0) network.wifi = parse_wifi_list(found.text);
    const auto saved = saved_networks();
    for (WifiNetwork& wifi : network.wifi) {
        const auto match = std::find_if(saved.begin(), saved.end(), [&](const auto& s) { return s.second == wifi.ssid; });
        if (match != saved.end()) wifi.saved = match->first;
    }
    return network;
}

JoinResult judge(const Output& output) {
    if (output.status == 0) return JoinResult::Joined;
    const auto says = [&](const char* words) { return output.text.find(words) != std::string::npos; };
    if (says("nsufficient privileges") || says("ot authorized")) return JoinResult::NotAllowed;
    if (says("ecrets were required")) return JoinResult::WrongPassword;
    return JoinResult::Failed;
}

JoinResult join_network(const WifiNetwork& network, const std::string& password) {
    if (!network.saved.empty()) return judge(nmcli({"--wait", "45", "connection", "up", "uuid", network.saved}));
    std::vector<std::string> arguments{"--wait", "45"};
    if (!password.empty()) arguments.push_back("--ask");
    for (const char* word : {"device", "wifi", "connect"}) arguments.push_back(word);
    arguments.push_back(network.ssid);
    const JoinResult result = judge(nmcli(arguments, password.empty() ? password : password + "\n"));
    if (result != JoinResult::Joined) {
        // nmcli can keep the connection it made, which would look like a saved network.
        for (const auto& [id, ssid] : saved_networks()) {
            if (ssid == network.ssid) nmcli({"connection", "delete", "uuid", id});
        }
    }
    return result;
}

JoinResult forget_network(const WifiNetwork& network) {
    return judge(nmcli({"connection", "delete", "uuid", network.saved}));
}

} // namespace

NetworkAccess computer_network() {
    return {
        [](bool search) { return std::async(std::launch::async, read_network, search); },
        [](const WifiNetwork& network, const std::string& password) {
            return std::async(std::launch::async, join_network, network, password);
        },
        [](const WifiNetwork& network) { return std::async(std::launch::async, forget_network, network); },
    };
}

} // namespace alabaster_screen::app
