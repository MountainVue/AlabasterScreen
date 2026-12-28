#include "alabaster_screen/files.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>

namespace alabaster_screen {

namespace {

bool is_gcode(std::string_view name) {
    for (std::string_view extension : {".gcode", ".g", ".gco", ".ufp", ".nc"}) {
        if (name.size() > extension.size() && name.substr(name.size() - extension.size()) == extension) return true;
    }
    return false;
}

bool alphabetical(const std::string& a, const std::string& b) {
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) {
        return std::tolower(x) < std::tolower(y);
    });
}

} // namespace

Folder parse_folder(const std::string& path, JsonObjectConst listing) {
    Folder result;
    result.path = path;
    result.loaded = true;
    for (JsonObjectConst entry : listing["files"].as<JsonArrayConst>()) {
        const std::string name = entry["filename"] | "";
        if (!is_gcode(name) || name[0] == '.') continue;
        result.files.push_back({path.empty() ? name : path + "/" + name, entry["modified"] | 0.0, parse_metadata(entry)});
    }
    for (JsonObjectConst entry : listing["dirs"].as<JsonArrayConst>()) {
        const std::string name = entry["dirname"] | "";
        if (!name.empty() && name[0] != '.') result.folders.push_back(name);
    }
    std::sort(result.folders.begin(), result.folders.end(), alphabetical);
    return result;
}

std::vector<const GcodeFile*> sorted_files(const Folder& folder, FileOrder order) {
    std::vector<const GcodeFile*> files;
    for (const GcodeFile& file : folder.files) files.push_back(&file);
    std::stable_sort(files.begin(), files.end(), [order](const GcodeFile* a, const GcodeFile* b) {
        return order == FileOrder::Newest ? a->modified > b->modified : alphabetical(a->path, b->path);
    });
    return files;
}

std::vector<GcodeFile> newest_files(JsonArrayConst listing, std::size_t count) {
    std::vector<GcodeFile> files;
    for (JsonObjectConst entry : listing) {
        const std::string path = entry["path"] | "";
        const bool hidden = path.rfind('.', 0) == 0 || path.find("/.") != std::string::npos;
        if (is_gcode(path) && !hidden) files.push_back({path, entry["modified"] | 0.0, {}});
    }
    std::stable_sort(files.begin(), files.end(),
                     [](const GcodeFile& a, const GcodeFile& b) { return a.modified > b.modified; });
    if (files.size() > count) files.erase(files.begin() + static_cast<std::ptrdiff_t>(count), files.end());
    return files;
}

const GcodeFile* find_file(const std::vector<GcodeFile>& files, const std::string& path) {
    for (const GcodeFile& file : files) {
        if (file.path == path) return &file;
    }
    return nullptr;
}

std::string parent_folder(const std::string& path) {
    const auto slash = path.rfind('/');
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

std::string beside(const std::string& path, const std::string& relative) {
    return path.substr(0, path.rfind('/') + 1) + relative;
}

} // namespace alabaster_screen
