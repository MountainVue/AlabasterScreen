#pragma once

#include "alabaster_screen/printer_state.hpp"

#include <ArduinoJson.h>

#include <cstddef>
#include <string>
#include <vector>

namespace alabaster_screen {

struct GcodeFile {
    std::string path; // below the `gcodes` folder, as Moonraker's commands take it
    double modified = 0; // seconds since the epoch
    FileMetadata metadata;
};

/** One folder of G-code files, from `server.files.get_directory`. */
struct Folder {
    std::string path; // empty for `gcodes` itself
    bool loaded = false;
    std::vector<GcodeFile> files;
    std::vector<std::string> folders; // names only, in order
};

enum class FileOrder { Newest, Name };

Folder parse_folder(const std::string& path, JsonObjectConst listing);

/** The files as the list shows them. A row's number is its place here. */
std::vector<const GcodeFile*> sorted_files(const Folder& folder, FileOrder order);

/** The newest `count` of what `server.files.list` answers, without their metadata. */
std::vector<GcodeFile> newest_files(JsonArrayConst listing, std::size_t count);

const GcodeFile* find_file(const std::vector<GcodeFile>& files, const std::string& path);
inline const GcodeFile* find_file(const Folder& folder, const std::string& path) { return find_file(folder.files, path); }

/** "a/b" for "a/b/c.gcode"; empty at the top. */
std::string parent_folder(const std::string& path);

/** A file beside `path`, such as its thumbnail. */
std::string beside(const std::string& path, const std::string& relative);

} // namespace alabaster_screen
