cmake_minimum_required(VERSION 3.24)
project(AlabasterScreen VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ALABASTER_SCREEN_TESTS "Build the unit tests" ON)
option(ALABASTER_SCREEN_SIMULATOR "Build the PNG simulator" ON)

include(FetchContent)

FetchContent_Declare(ArduinoJson
  GIT_REPOSITORY https://github.com/bblanchon/ArduinoJson.git
  GIT_TAG v7.2.1
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(ArduinoJson)

# ---- core: Moonraker, printer state, config, strings. No UI, no platform. ----
add_library(alabaster_screen_core
  core/src/config.cpp
  core/src/printer_state.cpp
  core/src/rpc_client.cpp
  core/src/session.cpp
  core/src/subscription.cpp
  core/src/temperature_history.cpp
  core/src/text.cpp
  core/src/text_tables.cpp)
target_include_directories(alabaster_screen_core PUBLIC core/include)
target_link_libraries(alabaster_screen_core PUBLIC ArduinoJson)
target_compile_options(alabaster_screen_core PRIVATE -Wall -Wextra -Wpedantic)

# ---- ui: LVGL profiles ----
set(LV_CONF_PATH ${CMAKE_CURRENT_SOURCE_DIR}/ui/lv_conf.h CACHE STRING "" FORCE)
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON CACHE BOOL "" FORCE)
FetchContent_Declare(lvgl
  GIT_REPOSITORY https://github.com/lvgl/lvgl.git
  GIT_TAG v9.2.2
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(lvgl)

file(GLOB ALABASTER_SCREEN_FONTS CONFIGURE_DEPENDS ui/fonts/*.c)
add_library(alabaster_screen_ui
  ui/src/icons.cpp
  ui/src/navigation.cpp
  ui/src/thumbnail.cpp
  ui/src/touch/painter.cpp
  ui/src/touch/icons.c
  ui/src/profiles.cpp
  ui/src/profiles/epaper_strip.cpp
  ui/src/profiles/touch_landscape.cpp
  ${ALABASTER_SCREEN_FONTS})
target_include_directories(alabaster_screen_ui PUBLIC ui/include PRIVATE ui/src)
target_link_libraries(alabaster_screen_ui PUBLIC alabaster_screen_core lvgl)

if(ALABASTER_SCREEN_SIMULATOR)
  add_executable(alabaster-screen-sim targets/simulator/main.cpp targets/simulator/png.cpp)
  target_link_libraries(alabaster-screen-sim PRIVATE alabaster_screen_ui)
endif()

if(ALABASTER_SCREEN_TESTS)
  FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.4.11
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(doctest)

  enable_testing()
  add_executable(alabaster_screen_tests
    tests/main.cpp
    tests/config_test.cpp
    tests/printer_state_test.cpp
    tests/rpc_client_test.cpp
    tests/session_test.cpp
    tests/text_test.cpp
    tests/profile_test.cpp
    tests/temperature_history_test.cpp
    tests/touch_landscape_test.cpp)
  target_include_directories(alabaster_screen_tests PRIVATE tests)
  target_link_libraries(alabaster_screen_tests PRIVATE alabaster_screen_ui doctest::doctest)
  add_test(NAME alabaster_screen_tests COMMAND alabaster_screen_tests)

  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME alabaster_screen_micropython_tests
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/micropython_test.py)
  endif()
endif()
