#include "alabaster_screen/history.hpp"

#include <algorithm>
#include <string_view>

namespace alabaster_screen {

const PastPrint* PrintHistory::find(const std::string& id) const {
    const auto print = std::find_if(prints.begin(), prints.end(), [&](const PastPrint& p) { return p.id == id; });
    return print == prints.end() ? nullptr : &*print;
}

std::vector<PastPrint> parse_history(JsonArrayConst jobs) {
    std::vector<PastPrint> prints;
    for (JsonObjectConst job : jobs) {
        const std::string_view status = job["status"] | "";
        PastPrint print;
        print.id = job["job_id"] | "";
        if (print.id.empty() || status.empty() || status == "in_progress") continue;
        print.filename = job["filename"] | "";
        print.outcome = status == "completed"   ? JobState::Complete
                        : status == "cancelled" ? JobState::Cancelled
                                                : JobState::Error;
        print.started = job["start_time"] | 0.0;
        print.print_duration = job["print_duration"] | 0.0;
        print.filament_used = job["filament_used"] | 0.0;
        print.metadata = parse_metadata(job["metadata"]);
        print.file_exists = job["exists"] | false;
        print.modified = job["metadata"]["modified"] | 0.0;
        prints.push_back(std::move(print));
    }
    return prints;
}

} // namespace alabaster_screen
