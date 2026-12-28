#pragma once

#include "alabaster_screen/files.hpp"
#include "alabaster_screen/printer_state.hpp"

#include <ArduinoJson.h>

#include <string>
#include <vector>

namespace alabaster_screen {

/** A finished print in Moonraker's history. */
struct PastPrint {
    std::string id;
    std::string filename;
    /** `Complete`, `Cancelled` or `Error`. */
    JobState outcome = JobState::Unknown;
    /** Seconds since the epoch. */
    double started = 0;
    /** Seconds. */
    double print_duration = 0;
    /** Millimetres. */
    double filament_used = 0;
    FileMetadata metadata;
    /** The file is still there, and is the one that was printed. */
    bool file_exists = false;
    /** When that file was made. */
    double modified = 0;

    /** The file as the file list has it, to share its picture. */
    GcodeFile file() const { return {filename, modified, metadata}; }
};

struct PrintHistory {
    /** Moonraker has answered. */
    bool loaded = false;
    /** The newest first, without a print still running. */
    std::vector<PastPrint> prints;
    /** There may be older ones than these. */
    bool more = false;

    int total_prints = 0;
    /** Seconds. */
    double total_time = 0;
    /** Millimetres. */
    double total_filament = 0;

    const PastPrint* find(const std::string& id) const;
};

/** The jobs in `server.history.list`. */
std::vector<PastPrint> parse_history(JsonArrayConst jobs);

} // namespace alabaster_screen
