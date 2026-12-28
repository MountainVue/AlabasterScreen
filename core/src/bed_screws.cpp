#include "alabaster_screen/bed_screws.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <numeric>

namespace alabaster_screen {

namespace {

std::optional<BedScrew> parse_place(JsonVariantConst place) {
    BedScrew screw;
    if (place[0].is<double>() && place[1].is<double>()) {
        screw.x = place[0];
        screw.y = place[1];
        return screw;
    }
    if (std::sscanf(place | "", "%lf , %lf", &screw.x, &screw.y) == 2) return screw;
    return std::nullopt;
}

/** "front left screw" reads "Front left", and a screw Klipper named by its place reads "30, 40". */
std::string screw_name(const std::string& given, const BedScrew& screw) {
    constexpr std::string_view kSuffix = " screw";
    std::string name = given;
    if (name.empty() || name.rfind("screw at ", 0) == 0) {
        char text[48];
        std::snprintf(text, sizeof text, "%.0f, %.0f", screw.x, screw.y);
        return text;
    }
    if (name.size() > kSuffix.size() && name.compare(name.size() - kSuffix.size(), kSuffix.size(), kSuffix) == 0) {
        name.erase(name.size() - kSuffix.size());
    }
    name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
    return name;
}

} // namespace

bool ScrewRound::is_accepted(std::size_t screw) const {
    const int count = static_cast<int>(visited().size());
    if (!active || count == 0) return false;
    const int behind = (current - 1 - static_cast<int>(screw) + 2 * count) % count;
    return static_cast<int>(screw) != current && behind < accepted;
}

std::vector<BedScrew> parse_screws(JsonObjectConst section, bool fine) {
    std::vector<BedScrew> screws;
    for (int i = 1;; ++i) {
        const std::string key = "screw" + std::to_string(i);
        const auto place = parse_place(section[key]);
        if (!place) return screws;
        BedScrew screw = *place;
        screw.name = screw_name(section[key + "_name"] | "", screw);
        if (fine) {
            const auto fine_place = parse_place(section[key + "_fine_adjust"]);
            if (!fine_place) continue;
            screw.x = fine_place->x;
            screw.y = fine_place->y;
        }
        screws.push_back(std::move(screw));
    }
}

void apply_screw_tilt(ScrewTilt& tilt, JsonObjectConst status) {
    JsonObjectConst results = status["results"];
    if (results.isNull()) return;
    tilt.turns.clear();
    for (JsonPairConst entry : results) {
        int number = 0;
        if (std::sscanf(entry.key().c_str(), "screw%d", &number) != 1 || number < 1 || number > 99) continue;
        const auto place = static_cast<std::size_t>(number - 1);
        int turns = 0, minutes = 0;
        if (std::sscanf(entry.value()["adjust"] | "", "%d:%d", &turns, &minutes) != 2) continue;
        if (tilt.turns.size() <= place) tilt.turns.resize(place + 1);
        tilt.turns[place] = ScrewTurn{entry.value()["is_base"] | false, entry.value()["sign"] == "CW", turns * 60 + minutes};
    }
}

void apply_screw_round(ScrewRound& round, JsonObjectConst status) {
    if (status.isNull()) return;
    if (status["is_active"].is<bool>()) {
        round.active = status["is_active"];
        if (round.active) round.finished = false;
    }
    if (!status["state"].isUnbound()) round.fine = status["state"] == "fine";
    // Klipper counts from -1 while it handles ADJUSTED.
    if (status["accepted_screws"].is<int>()) round.accepted = std::max(0, status["accepted_screws"].as<int>());
    if (status["current_screw"].is<int>()) round.current = std::max(0, status["current_screw"].as<int>());
}

void apply_screw_reply(ScrewRound& round, std::string_view line) {
    if (line.find("Bed screws tool completed successfully") != std::string_view::npos) round.finished = true;
}

std::vector<std::vector<std::size_t>> screw_rows(const std::vector<BedScrew>& screws) {
    std::vector<std::vector<std::size_t>> rows;
    if (screws.empty()) return rows;
    std::vector<std::size_t> order(screws.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return screws[a].y > screws[b].y; });
    // Screws of one row are seldom at exactly the same depth.
    const double same_row = (screws[order.front()].y - screws[order.back()].y) / 5;
    for (std::size_t screw : order) {
        if (rows.empty() || screws[rows.back().front()].y - screws[screw].y > same_row) rows.emplace_back();
        rows.back().push_back(screw);
    }
    for (auto& row : rows) {
        std::stable_sort(row.begin(), row.end(), [&](std::size_t a, std::size_t b) { return screws[a].x < screws[b].x; });
    }
    return rows;
}

} // namespace alabaster_screen
