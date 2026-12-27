#include "alabaster_screen/build_log.hpp"

#include <algorithm>
#include <cstdio>

namespace alabaster_screen {

void BuildLog::add(std::string_view output) {
    for (const char c : output) {
        if (c == '\n') {
            finish_line();
        } else if (c == '\t') {
            line_ += ' ';
        } else if (c >= ' ' && c <= '~') {
            line_ += c;
        }
    }
}

void BuildLog::finish_line() {
    int percent = 0;
    int length = 0;
    if (std::sscanf(line_.c_str(), "[%d%%] %n", &percent, &length) == 1 && length > 0) {
        percent_ = std::clamp(percent, percent_, 100);
        line_.erase(0, static_cast<std::size_t>(length));
    }
    if (!line_.empty()) lines_.push_back(std::move(line_));
    if (lines_.size() > kLines) lines_.pop_front();
    line_.clear();
}

} // namespace alabaster_screen
