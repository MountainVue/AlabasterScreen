#pragma once

#include <cstddef>
#include <deque>
#include <string>
#include <string_view>

namespace alabaster_screen {

/** What a running `cmake --build` has printed: its last lines, and how far it says it is. */
class BuildLog {
public:
    static constexpr std::size_t kLines = 100;

    /** Takes output as it arrives, in pieces of any size. */
    void add(std::string_view output);

    /** 0 until the compiler starts. */
    int percent() const { return percent_; }
    /** Without the percentages, oldest first. */
    const std::deque<std::string>& lines() const { return lines_; }

private:
    void finish_line();

    std::string line_;
    std::deque<std::string> lines_;
    int percent_ = 0;
};

} // namespace alabaster_screen
