#include "alabaster_screen/updates.hpp"

#include <algorithm>

namespace alabaster_screen {

namespace {

constexpr const char* kOwner = "mountainvue";

std::string lower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

UpdateState parse_state(const UpdateSource& source, JsonObjectConst entry) {
    if (entry["corrupt"] | false) return UpdateState::Damaged;
    if (entry["is_dirty"] | false) return UpdateState::LocalChanges;
    if (!(entry["is_valid"] | true)) return UpdateState::Invalid;
    const bool newer = !source.version.empty() && !source.remote_version.empty() && source.version != source.remote_version;
    return source.packages > 0 || source.commits_behind > 0 || newer ? UpdateState::Available : UpdateState::Current;
}

} // namespace

const UpdateSource* Updates::find(const std::string& id) const {
    const auto found = std::find_if(sources.begin(), sources.end(), [&](const UpdateSource& s) { return s.id == id; });
    return found == sources.end() ? nullptr : &*found;
}

bool Updates::is_waiting(const std::string& id) const {
    return std::find(queue.begin(), queue.end(), id) != queue.end();
}

bool Updates::is_checking(bool mountainvue) const {
    return std::any_of(sources.begin(), sources.end(), [&](const UpdateSource& s) {
        return s.mountainvue == mountainvue && (s.id == checking || is_waiting(s.id));
    });
}

std::vector<UpdateSource> parse_update_sources(JsonObjectConst version_info) {
    std::vector<UpdateSource> sources;
    for (JsonPairConst pair : version_info) {
        const auto entry = pair.value().as<JsonObjectConst>();
        // Moonraker has an empty entry for a Klipper it cannot update.
        if (entry.size() == 0) continue;
        UpdateSource source;
        source.id = pair.key().c_str();
        source.version = entry["version"] | "";
        source.remote_version = entry["remote_version"] | "";
        source.commits_behind = entry["commits_behind_count"] | 0;
        source.packages = entry["package_count"] | 0;
        source.system = source.id == "system";
        source.mountainvue = lower(entry["owner"] | "") == kOwner;
        source.state = parse_state(source, entry);
        sources.push_back(std::move(source));
    }
    return sources;
}

const UpdateSource* screen_update(const Updates& updates) {
    const UpdateSource* source = updates.find(kScreenSource);
    return source != nullptr && source->state == UpdateState::Available ? source : nullptr;
}

std::optional<Notice> update_notice(const Updates& updates) {
    if (screen_update(updates) == nullptr) return std::nullopt;
    Notice notice;
    notice.kind = Notice::Kind::Update;
    notice.id = "update";
    notice.source = kScreenSource;
    return notice;
}

bool can_check_updates(const PrinterState& state) {
    return state.job != JobState::Printing && state.job != JobState::Unknown;
}

bool can_install_updates(const PrinterState& state) {
    return can_check_updates(state) && !has_active_job(state) && !is_calibrating(state);
}

bool can_install_unattended(const PrinterState& state) {
    return can_install_updates(state) && state.extruder.target <= 0 && state.bed.target <= 0;
}

} // namespace alabaster_screen
