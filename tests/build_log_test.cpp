#include "alabaster_screen/build_log.hpp"

#include <doctest/doctest.h>

using namespace alabaster_screen;

TEST_CASE("a build log follows make's percentages and keeps the latest lines") {
    BuildLog log;
    log.add("-- Configuring done\n[  3%] Building C obj");
    CHECK(log.percent() == 0);
    log.add("ect a.c.o\n[ 45%] Built target lvgl\n");
    CHECK(log.percent() == 45);
    CHECK(log.lines().back() == "Built target lvgl");
    CHECK(log.lines()[1] == "Building C object a.c.o");
    log.add("[ 44%] out of order\n\nwarning: 100% [odd]\n");
    CHECK(log.percent() == 45);
    CHECK(log.lines().back() == "warning: 100% [odd]");
    for (int i = 0; i < 300; ++i) log.add("line\n");
    CHECK(log.lines().size() == BuildLog::kLines);
}
