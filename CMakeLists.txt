cmake_minimum_required(VERSION 3.16)
project(AlabasterScreen VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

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
  core/src/bed_screws.cpp
  core/src/build_log.cpp
  core/src/config.cpp
  core/src/console.cpp
  core/src/files.cpp
  core/src/history.cpp
  core/src/host.cpp
  core/src/input_shaper.cpp
  core/src/limits.cpp
  core/src/network.cpp
  core/src/notices.cpp
  core/src/power.cpp
  core/src/printer_state.cpp
  core/src/rpc_client.cpp
  core/src/script.cpp
  core/src/quick_controls.cpp
  core/src/session.cpp
  core/src/subscription.cpp
  core/src/temperature_history.cpp
  core/src/text.cpp
  core/src/text_tables.cpp
  core/src/updates.cpp
  core/src/webcam.cpp)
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

add_library(alabaster_screen_ui
  ui/src/dials.cpp
  ui/src/jpeg.cpp
  ui/src/navigation.cpp
  ui/src/thumbnail.cpp
  ui/src/touch/build.cpp
  ui/src/touch/bed_screws.cpp
  ui/src/touch/camera.cpp
  ui/src/touch/clock.cpp
  ui/src/touch/console.cpp
  ui/src/touch/input_shaper.cpp
  ui/src/touch/keyboard.cpp
  ui/src/touch/limits.cpp
  ui/src/touch/network.cpp
  ui/src/touch/notices.cpp
  ui/src/touch/painter.cpp
  ui/src/touch/power.cpp
  ui/src/touch/raster.cpp
  ui/src/touch/presets.cpp
    ui/src/touch/presets.cpp
  ui/src/touch/screen.cpp
  ui/src/touch/history.cpp
  ui/src/touch/home.cpp
  ui/src/touch/heat.cpp
  ui/src/touch/controls.cpp
  ui/src/touch/files.cpp
  ui/src/touch/mesh.cpp
  ui/src/touch/more.cpp
  ui/src/touch/settings.cpp
  ui/src/touch/startup.cpp
  ui/src/touch/system.cpp
  ui/src/touch/updates.cpp
  ui/src/touch/z_offset.cpp
  ui/src/touch/interruptions.cpp
  ui/src/touch/icons.c
  ui/src/profiles.cpp
  ui/src/profiles/touch_landscape.cpp
  ui/fonts/noto_sans.c
  ui/fonts/source_code_pro.c)
target_include_directories(alabaster_screen_ui PUBLIC ui/include PRIVATE ui/src)
target_link_libraries(alabaster_screen_ui PUBLIC alabaster_screen_core lvgl)

if(ALABASTER_SCREEN_SIMULATOR)
  add_executable(alabaster-screen-sim targets/simulator/main.cpp targets/common/png.cpp)
  target_link_libraries(alabaster-screen-sim PRIVATE alabaster_screen_ui)
endif()

# ---- the touchscreen application, Linux only ----
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(Threads REQUIRED)
  add_library(alabaster_screen_app
    targets/linux/controller.cpp
    targets/linux/http.cpp
    targets/linux/network.cpp
    targets/linux/websocket.cpp)
  target_include_directories(alabaster_screen_app PUBLIC targets/linux)
  target_link_libraries(alabaster_screen_app PUBLIC alabaster_screen_ui Threads::Threads)
  target_compile_options(alabaster_screen_app PRIVATE -Wall -Wextra)

  add_executable(alabaster-screen targets/linux/main.cpp targets/linux/hardware.cpp targets/common/png.cpp)
  target_link_libraries(alabaster-screen PRIVATE alabaster_screen_app)
  target_compile_options(alabaster-screen PRIVATE -Wall -Wextra)
  target_compile_definitions(alabaster-screen PRIVATE ALABASTER_SCREEN_VERSION="${PROJECT_VERSION}")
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
    tests/bed_screws_test.cpp
    tests/build_log_test.cpp
    tests/config_test.cpp
    tests/console_test.cpp
    tests/history_test.cpp
    tests/host_test.cpp
    tests/input_shaper_test.cpp
    tests/limits_test.cpp
    tests/network_test.cpp
    tests/notices_test.cpp
    tests/power_test.cpp
    tests/printer_state_test.cpp
    tests/rpc_client_test.cpp
    tests/script_test.cpp
    tests/session_test.cpp
    tests/text_test.cpp
    tests/profile_test.cpp
    tests/temperature_history_test.cpp
    tests/touch_landscape_test.cpp
    tests/updates_test.cpp)
  target_include_directories(alabaster_screen_tests PRIVATE tests)
  target_compile_definitions(alabaster_screen_tests PRIVATE FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
  target_link_libraries(alabaster_screen_tests PRIVATE alabaster_screen_ui doctest::doctest)
  add_test(NAME alabaster_screen_tests COMMAND alabaster_screen_tests)

  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME moonraker_conf_tests
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/moonraker_conf_test.py)
  endif()

  if(TARGET alabaster-screen)
    target_sources(alabaster_screen_tests PRIVATE tests/controller_test.cpp)
    target_link_libraries(alabaster_screen_tests PRIVATE alabaster_screen_app)

    if(Python3_Interpreter_FOUND)
      add_test(NAME alabaster_screen_app_tests
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/app_test.py $<TARGET_FILE:alabaster-screen>)
    endif()
  endif()
endif()
