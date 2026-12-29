#include "alabaster_screen/ui/profile.hpp"

#include <doctest/doctest.h>
#include <lvgl.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace alabaster_screen;
using namespace alabaster_screen::ui;

namespace {

constexpr int kWidth = 800;
constexpr int kHeight = 480;

/** The profile on a display in memory, with a finger. */
class Screen {
public:
    explicit Screen(int width = kWidth, int height = kHeight) {
        if (!lv_is_initialized()) lv_init();
        lv_tick_set_cb([] { return now_; });
        buffer_.resize(static_cast<std::size_t>(width) * height * 4);
        display_ = lv_display_create(width, height);
        lv_display_set_color_format(display_, LV_COLOR_FORMAT_XRGB8888);
        lv_display_set_buffers(display_, buffer_.data(), nullptr, static_cast<std::uint32_t>(buffer_.size()),
                               LV_DISPLAY_RENDER_MODE_DIRECT);
        lv_display_set_flush_cb(display_, [](lv_display_t* d, const lv_area_t*, std::uint8_t*) { lv_display_flush_ready(d); });
        finger_ = lv_indev_create();
        lv_indev_set_type(finger_, LV_INDEV_TYPE_POINTER);
        lv_indev_set_display(finger_, display_);
        lv_indev_set_mode(finger_, LV_INDEV_MODE_EVENT);
        lv_indev_set_user_data(finger_, this);
        lv_indev_set_read_cb(finger_, [](lv_indev_t* indev, lv_indev_data_t* data) {
            const auto* self = static_cast<const Screen*>(lv_indev_get_user_data(indev));
            data->point = self->point_;
            data->state = self->down_ ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        });
        profile_ = choose_profile({width, height}, "auto").profile->create();
        profile_->attach(lv_display_get_screen_active(display_), strings_,
                         [this](Action action, int argument) { taps.emplace_back(action, argument); });

        state.job = JobState::Printing;
        state.filename = "part.gcode";
        state.sd_progress = 0.5;
        state.print_duration = 600;
        state.extruder = {true, 245, 245, 300.0};
        state.bed = {true, 100, 100, 120.0};
        view.state = &state;
        view.availability = Availability::Ready;
        view.presets = &presets_;
    }

    ~Screen() {
        profile_.reset();
        lv_indev_delete(finger_);
        lv_display_delete(display_);
    }

    void show() {
        profile_->show(view);
        lv_refr_now(display_);
    }

    std::vector<std::uint8_t> pixels() {
        show();
        return buffer_;
    }

    void startup() { profile_->show_startup(); }
    void advance(std::uint32_t ms) {
        now_ += ms;
        lv_timer_handler();
        lv_refr_now(display_);
    }

    void press(int x, int y) { finger(x, y, true); }
    void drag(int x, int y) { finger(x, y, true); }
    void release() { finger(point_.x, point_.y, false); }
    /** Lets a thrown list come to rest and its scrollbar fade. */
    void settle() {
        for (int i = 0; i < 100; ++i) {
            now_ += 50;
            lv_indev_read(finger_);
            lv_timer_handler();
        }
    }
    void tap(int x, int y) {
        press(x, y);
        release();
    }

    PrinterState state;
    ScreenView view;
    std::vector<std::pair<Action, int>> taps;

private:
    void finger(int x, int y, bool down) {
        now_ += 50;
        point_ = {x, y};
        down_ = down;
        lv_indev_read(finger_);
    }

    static inline std::uint32_t now_ = 0;
    std::vector<std::uint8_t> buffer_;
    lv_display_t* display_ = nullptr;
    lv_indev_t* finger_ = nullptr;
    lv_point_t point_{0, 0};
    bool down_ = false;
    Strings strings_{"en"};
    std::vector<Preset> presets_ = default_presets();
    std::unique_ptr<Profile> profile_;
};

using Taps = std::vector<std::pair<Action, int>>;

constexpr lv_point_t kPauseButton{216, 438};
constexpr lv_point_t kCancelButton{692, 438};
constexpr lv_point_t kStopButton{750, 25};
constexpr lv_point_t kFirstPreset{171, 440};
constexpr lv_point_t kSetKey{729, 421};

} // namespace

TEST_CASE("a tap survives readings that change under the finger") {
    Screen screen;
    screen.show();
    screen.press(kPauseButton.x, kPauseButton.y);
    screen.state.extruder.temperature = 246;
    screen.state.sd_progress = 0.6;
    screen.show();
    screen.release();
    CHECK(screen.taps == Taps{{Action::Pause, 0}});
}

namespace {

/** The mean brightness of each square of `side` pixels. */
std::vector<double> squares(const std::vector<std::uint8_t>& pixels, int width, int height, int side) {
    const int columns = width / side;
    std::vector<double> sums(static_cast<std::size_t>(columns) * (height / side));
    for (int y = 0; y < height / side * side; ++y) {
        for (int x = 0; x < columns * side; ++x) {
            const std::uint8_t* p = &pixels[(static_cast<std::size_t>(y) * width + x) * 4];
            sums[static_cast<std::size_t>(y / side) * columns + x / side] += (p[0] + p[1] + p[2]) / 3.0 / (side * side);
        }
    }
    return sums;
}

} // namespace

TEST_CASE("screens of the same proportions show the same picture") {
    struct Size {
        int width, height, times;
    };
    for (const Size size : {Size{800, 480, 2}, Size{800, 480, 3}, Size{1024, 600, 2}, Size{1024, 768, 2}}) {
        for (const Page page : {Page::Home, Page::Heat, Page::Move, Page::Files, Page::Settings, Page::System, Page::Clock}) {
            CAPTURE(size.width);
            CAPTURE(size.times);
            CAPTURE(static_cast<int>(page));
            const auto draw = [&](int times) {
                Screen screen(size.width * times, size.height * times);
                screen.view.page = page;
                screen.view.printer_name = "A printer with a name that is much too long for the header of any screen";
                screen.view.clock = "14:50";
                screen.state.filename = "a file with a name that is much too long for the card that it is shown on.gcode";
                return squares(screen.pixels(), size.width * times, size.height * times, 8 * times);
            };
            const std::vector<double> once = draw(1), larger = draw(size.times);
            REQUIRE(once.size() == larger.size());
            double most = 0;
            for (std::size_t i = 0; i < once.size(); ++i) most = std::max(most, std::abs(once[i] - larger[i]));
            CHECK(most < 40);
        }
    }
}

TEST_CASE("a tap lands on the same button at every scale") {
    for (const double times : {1.0, 1.28, 2.0, 2.25}) {
        CAPTURE(times);
        Screen screen(static_cast<int>(kWidth * times), static_cast<int>(kHeight * times));
        const auto tap = [&](lv_point_t at) { screen.tap(static_cast<int>(at.x * times), static_cast<int>(at.y * times)); };
        screen.show();
        tap(kPauseButton);
        tap(kCancelButton);
        tap(kStopButton);
        CHECK(screen.taps == Taps{{Action::Pause, 0}, {Action::Cancel, 0}, {Action::EmergencyStop, 0}});
    }
}

TEST_CASE("a button that changed meaning under the finger does nothing") {
    Screen screen;
    screen.show();
    screen.press(kPauseButton.x, kPauseButton.y);
    screen.state.job = JobState::Paused;
    screen.show();
    screen.release();
    CHECK(screen.taps.empty());
}

TEST_CASE("a tap has to end on the button it started on") {
    Screen screen;
    screen.show();

    SUBCASE("dragged off to empty space") {
        screen.press(kPauseButton.x, kPauseButton.y);
        screen.drag(400, 200);
        screen.release();
        CHECK(screen.taps.empty());
    }
    SUBCASE("dragged off to another button") {
        screen.press(kPauseButton.x, kPauseButton.y);
        screen.drag(kCancelButton.x, kCancelButton.y);
        screen.drag(kCancelButton.x + 1, kCancelButton.y);
        screen.release();
        CHECK(screen.taps.empty());
    }
    SUBCASE("dragged on from empty space") {
        screen.press(400, 200);
        screen.drag(kPauseButton.x, kPauseButton.y);
        screen.drag(kPauseButton.x + 1, kPauseButton.y);
        screen.release();
        CHECK(screen.taps.empty());
    }
    SUBCASE("moved about on the button itself, or off it and back") {
        screen.press(kPauseButton.x, kPauseButton.y);
        screen.drag(400, 200);
        screen.drag(kPauseButton.x + 20, kPauseButton.y + 5);
        screen.release();
        CHECK(screen.taps == Taps{{Action::Pause, 0}});
    }
}

TEST_CASE("a button replaced under a resting finger does not press its replacement") {
    Screen screen;
    screen.show();
    screen.press(kPauseButton.x, kPauseButton.y);
    screen.state.job = JobState::Paused;
    screen.show();
    screen.drag(kPauseButton.x, kPauseButton.y);
    screen.drag(kPauseButton.x, kPauseButton.y);
    screen.release();
    CHECK(screen.taps.empty());
    screen.tap(kPauseButton.x, kPauseButton.y);
    CHECK(screen.taps == Taps{{Action::Resume, 0}});
}

TEST_CASE("the file list scrolls, and scrolling does not open a file") {
    Screen screen;
    Folder folder;
    folder.loaded = true;
    for (int i = 0; i < 60; ++i) folder.files.push_back({"part" + std::to_string(i) + ".gcode", 1000.0 - i, {}});
    screen.view.folder = &folder;
    screen.view.page = Page::Files;
    screen.show();
    screen.tap(300, 160);
    CHECK(screen.taps == Taps{{Action::OpenFile, 0}});

    screen.taps.clear();
    screen.press(300, 400);
    for (int y = 390; y >= 200; y -= 10) {
        screen.drag(300, y);
        screen.show();
    }
    screen.release();
    CHECK(screen.taps.empty());
    screen.tap(300, 160);
    REQUIRE(screen.taps.size() == 1);
    CHECK(screen.taps[0].first == Action::OpenFile);
    CHECK(screen.taps[0].second > 0);

    // A new order starts from the top again.
    screen.taps.clear();
    screen.view.choices.file_order = FileOrder::Name;
    screen.show();
    screen.tap(300, 160);
    CHECK(screen.taps == Taps{{Action::OpenFile, 0}});
}

TEST_CASE("moving follows the homed axes, and homing waits until no print is loaded") {
    constexpr lv_point_t kUp{272, 118}, kHomeXY{272, 235}, kZDown{512, 351}, kHomeAll{682, 312}, kMotorsOff{682, 378};
    Screen screen;
    screen.view.page = Page::Move;
    const auto tap_all = [&] {
        screen.taps.clear();
        screen.show();
        for (const lv_point_t& p : {kUp, kHomeXY, kZDown, kHomeAll, kMotorsOff}) screen.tap(p.x, p.y);
        return screen.taps;
    };
    const std::pair<Action, int> y_plus{Action::Jog, 3}, z_minus{Action::Jog, 4};
    // Printing: the page only offers a pause, which one of these points is on.
    CHECK(tap_all() == Taps{{Action::Pause, 0}});

    screen.state.motion.homed = {true, true, true};
    screen.state.motion.toolhead = screen.state.motion.position = {100, 100, 10};
    CHECK(tap_all() == Taps{{Action::Pause, 0}});

    screen.state.job = JobState::Paused;
    CHECK(tap_all() == Taps{y_plus, z_minus});

    screen.state.job = JobState::Standby;
    CHECK(tap_all() == Taps{y_plus, {Action::HomeAxes, 1}, z_minus, {Action::HomeAxes, 0}, {Action::MotorsOff, 0}});

    screen.state.motion.homed = {true, true, false};
    CHECK(tap_all() == Taps{y_plus, {Action::HomeAxes, 1}, {Action::HomeAxes, 0}, {Action::MotorsOff, 0}});

    screen.view.pending = {{Action::HomeAxes, 0}};
    CHECK(tap_all().empty());
}

TEST_CASE("a calibration waits for homing, and its page offers it") {
    Screen screen;
    screen.state.job = JobState::Standby;
    screen.state.mesh.emplace();
    screen.state.screw_tilt.emplace();
    screen.state.shaper.present = screen.state.shaper.can_measure = true;
    screen.state.z_calibration.command = "PROBE_CALIBRATE";
    const std::pair<Action, int> home{Action::HomeAxes, 0};
    const auto taps = [&](Page page, bool homed, std::initializer_list<lv_point_t> points) {
        screen.view.page = page;
        screen.state.motion.homed = {true, true, homed};
        screen.taps.clear();
        screen.show();
        for (const lv_point_t& p : points) screen.tap(p.x, p.y);
        return screen.taps;
    };
    constexpr lv_point_t kLeft{200, 440}, kRight{700, 440}, kSideUpper{680, 374};
    CHECK(taps(Page::BedMesh, false, {kSideUpper, kRight}) == Taps{home});
    CHECK(taps(Page::BedMesh, true, {kRight}) == Taps{{Action::CalibrateMesh, 0}});
    CHECK(taps(Page::BedScrews, false, {kSideUpper, kRight}) == Taps{home});
    CHECK(taps(Page::BedScrews, true, {kRight}) == Taps{{Action::MeasureScrews, 0}});
    CHECK(taps(Page::ZOffset, false, {kLeft, kRight}) == Taps{home});
    CHECK(taps(Page::ZOffset, true, {kLeft}) == Taps{{Action::StartZCalibration, 0}});
    CHECK(taps(Page::InputShaper, false, {kLeft, kRight}) == Taps{home});
    CHECK(taps(Page::InputShaper, true, {kRight}) == Taps{{Action::AskMeasureShaper, static_cast<int>(ShaperAxes::Both)}});
}

TEST_CASE("Load and Unload are shown only with a macro behind them") {
    Screen screen;
    screen.state.job = JobState::Standby;
    screen.state.extruder.present = true;
    screen.state.extruder.temperature = 240;
    screen.view.page = Page::Filament;
    const auto taps = [&] {
        screen.taps.clear();
        screen.show();
        screen.tap(200, 110);
        screen.tap(650, 110);
        return screen.taps;
    };
    CHECK(taps() == Taps{{Action::Extrude, 0}, {Action::Retract, 0}});
    screen.state.unload_macro = "FILAMENT_UNLOAD";
    CHECK(taps() == Taps{{Action::UnloadFilament, 0}, {Action::UnloadFilament, 0}});
    screen.state.load_macro = "LOAD_FILAMENT";
    CHECK(taps() == Taps{{Action::LoadFilament, 0}, {Action::UnloadFilament, 0}});
}

TEST_CASE("Back leads to the page before, and the side bar starts over") {
    Navigation navigation;
    const auto show = [&](Page page) { navigate(navigation, Action::ShowPage, static_cast<int>(page)); };
    const auto back = [&] {
        navigate(navigation, Action::Back, 0);
        return navigation.page;
    };
    show(Page::Files);
    show(Page::Folders);
    CHECK(back() == Page::Files);
    CHECK(back() == Page::Home);

    show(Page::Filament);
    show(Page::Power);
    CHECK(back() == Page::Filament);

    show(Page::More);
    show(Page::Files);
    CHECK(back() == Page::More);
    CHECK(back() == Page::More);
}

TEST_CASE("setting a temperature leads back to the page it was opened from") {
    Navigation navigation;
    navigate(navigation, Action::ShowPage, static_cast<int>(Page::Filament));
    navigate(navigation, Action::EditTarget, static_cast<int>(HeaterId::Extruder));
    SUBCASE("Back") { CHECK(navigate(navigation, Action::Back, 0)); }
    SUBCASE("Set") { CHECK_FALSE(navigate(navigation, Action::SetExtruderTarget, 200)); }
    CHECK_FALSE(navigation.keypad.has_value());
    CHECK(navigation.page == Page::Filament);
}

TEST_CASE("the side bar has Mesh only with a bed mesh, and Files and Camera are under More") {
    constexpr int kRailMiddle = 40;
    Screen screen;
    const auto rail = [&] {
        screen.taps.clear();
        screen.show();
        for (int y = 10; y < kHeight; y += 20) screen.tap(kRailMiddle, y);
        std::vector<int> pages;
        for (const auto& [action, page] : screen.taps) {
            CHECK(action == Action::ShowPage);
            if (pages.empty() || pages.back() != page) pages.push_back(page);
        }
        return pages;
    };
    const auto pages = [](std::vector<Page> list) {
        std::vector<int> numbers;
        for (Page page : list) numbers.push_back(static_cast<int>(page));
        return numbers;
    };
    CHECK(rail() == pages({Page::Home, Page::Heat, Page::Move, Page::Filament, Page::More}));
    screen.state.mesh.emplace();
    CHECK(rail() == pages({Page::Home, Page::Heat, Page::Move, Page::Filament, Page::BedMesh, Page::More}));

    screen.view.page = Page::More;
    screen.taps.clear();
    screen.show();
    screen.tap(170, 110);
    CHECK(screen.taps == Taps{{Action::ShowPage, static_cast<int>(Page::Files)}});
    CHECK(parent(Page::Files) == Page::More);

    screen.taps.clear();
    screen.tap(710, 110);
    CHECK(screen.taps.empty());
    screen.view.camera.emplace();
    screen.show();
    screen.tap(710, 110);
    CHECK(screen.taps == Taps{{Action::ShowPage, static_cast<int>(Page::Camera)}});
}

TEST_CASE("a camera's picture is turned upright and fitted, and bad data gives none") {
    std::ifstream file(FIXTURES "/camera.jpg", std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const auto decode = [&](std::size_t size, int width, int height, const Orientation& orientation) {
        return decode_jpeg(reinterpret_cast<const std::uint8_t*>(bytes.data()), size, width, height, orientation);
    };
    const Thumbnail fitted = decode(bytes.size(), 684, 396, {});
    CHECK(fitted.width() == 684);
    CHECK(fitted.height() == 385);

    const Thumbnail upright = decode(bytes.size(), 1280, 1280, {});
    REQUIRE(upright.width() == 1280);
    REQUIRE(upright.height() == 720);
    const auto pixel = [](const Thumbnail& picture, int x, int y) {
        const auto* p = &picture.pixels()[static_cast<std::size_t>(y * picture.width() + x) * 4];
        return std::vector<std::uint8_t>(p, p + 4);
    };
    const int x = 730, y = 100;
    const auto red = pixel(upright, x, y);
    CHECK(red[2] > red[0] + 100);
    CHECK(pixel(decode(bytes.size(), 1280, 1280, {true, false, 0}), 1279 - x, y) == red);
    CHECK(pixel(decode(bytes.size(), 1280, 1280, {false, true, 0}), x, 719 - y) == red);
    CHECK(pixel(decode(bytes.size(), 1280, 1280, {false, false, 180}), 1279 - x, 719 - y) == red);
    CHECK(pixel(decode(bytes.size(), 1280, 1280, {false, false, 90}), 719 - y, x) == red);
    CHECK(pixel(decode(bytes.size(), 1280, 1280, {false, false, 270}), y, 1279 - x) == red);

    CHECK(decode(bytes.size() / 2, 684, 396, {}).empty());
    CHECK(decode(10, 684, 396, {}).empty());
    CHECK(decode(0, 684, 396, {}).empty());
}

TEST_CASE("the mesh opens over the whole screen, flat or in 3D") {
    Screen screen;
    screen.state.mesh = BedMesh{"default", {{0.1, 0}, {0, -0.1}}, {}, {}, {}, {}};
    screen.view.page = Page::BedMesh;
    screen.show();
    screen.tap(250, 250);
    CHECK(screen.taps == Taps{{Action::ShowPage, static_cast<int>(Page::MeshFullscreen)}});

    screen.taps.clear();
    screen.tap(730, 86);
    CHECK(screen.taps == Taps{{Action::ChooseMeshView, 1}});

    screen.view.page = Page::MeshFullscreen;
    const auto flat = screen.pixels();
    screen.view.mesh_3d = true;
    const auto surface = screen.pixels();
    CHECK(surface != flat);
    screen.state.mesh->points[0][0] = 0.3;
    CHECK(screen.pixels() != surface);

    screen.taps.clear();
    screen.tap(kStopButton.x, kStopButton.y);
    CHECK(screen.taps == Taps{{Action::EmergencyStop, 0}});

    Navigation navigation;
    navigation.page = Page::MeshFullscreen;
    navigate(navigation, Action::Back, 0);
    CHECK(navigation.page == Page::BedMesh);
}

TEST_CASE("the temperature graph opens over the whole screen") {
    Screen screen;
    screen.view.page = Page::Heat;
    screen.show();
    screen.tap(620, 200);
    CHECK(screen.taps == Taps{{Action::ShowPage, static_cast<int>(Page::GraphFullscreen)}});

    screen.taps.clear();
    screen.press(620, 200);
    screen.drag(200, 100);
    screen.release();
    CHECK(screen.taps.empty());

    const auto heat = screen.pixels();
    screen.view.page = Page::GraphFullscreen;
    CHECK(screen.pixels() != heat);
    screen.tap(620, 200);
    CHECK(screen.taps.empty());
    screen.tap(40, 26);
    screen.tap(kStopButton.x, kStopButton.y);
    CHECK(screen.taps == Taps{{Action::Back, 0}, {Action::EmergencyStop, 0}});

    screen.view.availability = Availability::MoonrakerReconnecting;
    const auto stale = screen.pixels();
    screen.view.page = Page::Heat;
    CHECK(screen.pixels() == stale);

    Navigation navigation;
    navigation.page = Page::GraphFullscreen;
    navigate(navigation, Action::Back, 0);
    CHECK(navigation.page == Page::Heat);
}

TEST_CASE("an updated screen looks exactly like one drawn from scratch") {
    Screen updated;
    updated.pixels();
    updated.view.overlay = Overlay::ConfirmCancel;
    updated.pixels();
    updated.view.overlay = Overlay::None;
    updated.view.page = Page::Heat;
    updated.pixels();
    updated.view.page = Page::Home;
    updated.state.job = JobState::Paused;
    updated.state.extruder.temperature = 99;
    const auto after = updated.pixels();

    Screen fresh;
    fresh.state = updated.state;
    CHECK(fresh.pixels() == after);
}

TEST_CASE("the hotend shows a degree only once it has reached it") {
    const auto check = [](Page page, std::optional<Keypad> keypad) {
        CAPTURE(static_cast<int>(page));
        const auto at = [&](double temperature) {
            Screen screen;
            screen.state.job = JobState::Standby;
            screen.state.extruder.temperature = temperature;
            screen.view.page = page;
            screen.view.keypad = keypad;
            return screen.pixels();
        };
        const auto below = at(244);
        const bool rounded_down = at(244.9) == below;
        const bool changed = at(245) != below;
        CHECK(rounded_down);
        CHECK(changed);
    };
    for (Page page : {Page::Home, Page::Heat, Page::GraphFullscreen, Page::Filament, Page::Clock}) check(page, {});
    check(Page::Heat, Keypad{HeaterId::Extruder, "", {}});
}

TEST_CASE("a dialog covers the screen behind it") {
    Screen screen;
    screen.show();
    screen.tap(kStopButton.x, kStopButton.y);
    CHECK(screen.taps == Taps{{Action::EmergencyStop, 0}});

    screen.taps.clear();
    screen.view.overlay = Overlay::ConfirmCancel;
    screen.show();
    screen.tap(kPauseButton.x, kPauseButton.y);
    screen.tap(kStopButton.x, kStopButton.y);
    CHECK(screen.taps.empty());
}

TEST_CASE("nothing reaches the printer while the readings are not current") {
    Screen screen;
    const auto tap_all = [&] {
        screen.show();
        for (const lv_point_t& p : {kPauseButton, kCancelButton, kStopButton}) screen.tap(p.x, p.y);
    };
    tap_all();
    CHECK(screen.taps == Taps{{Action::Pause, 0}, {Action::Cancel, 0}, {Action::EmergencyStop, 0}});

    screen.taps.clear();
    screen.view.availability = Availability::MoonrakerReconnecting;
    tap_all();
    CHECK(screen.taps.empty());
}

TEST_CASE("presets are locked while printing and open when paused") {
    Screen screen;
    screen.view.page = Page::Heat;
    screen.show();
    screen.tap(kFirstPreset.x, kFirstPreset.y);
    CHECK(screen.taps.empty());
    screen.state.job = JobState::Paused;
    screen.show();
    screen.tap(kFirstPreset.x, kFirstPreset.y);
    CHECK(screen.taps == Taps{{Action::Preset, 0}});
}

TEST_CASE("the keypad refuses a target above the heater's limit") {
    Screen screen;
    screen.view.page = Page::Heat;
    screen.view.keypad = Keypad{HeaterId::Bed, "121", {}};
    screen.show();
    screen.tap(kSetKey.x, kSetKey.y);
    CHECK(screen.taps.empty());
    screen.view.keypad->digits = "120";
    screen.show();
    screen.tap(kSetKey.x, kSetKey.y);
    CHECK(screen.taps == Taps{{Action::SetBedTarget, 120}});
}

TEST_CASE("the keypad cannot turn a heater off while printing") {
    constexpr lv_point_t kTurnOff{250, 374};
    Screen screen;
    screen.view.page = Page::Heat;
    screen.view.keypad = Keypad{HeaterId::Extruder, "0", {}};
    screen.show();
    screen.tap(kTurnOff.x, kTurnOff.y);
    screen.tap(kSetKey.x, kSetKey.y);
    CHECK(screen.taps.empty());
    screen.state.job = JobState::Paused;
    screen.show();
    screen.tap(kTurnOff.x, kTurnOff.y);
    screen.tap(kSetKey.x, kSetKey.y);
    CHECK(screen.taps == Taps{{Action::SetExtruderTarget, 0}, {Action::SetExtruderTarget, 0}});
}

TEST_CASE("the keypad opens on the target the heater has") {
    Screen screen;
    screen.view.page = Page::Heat;
    screen.view.keypad = Keypad{HeaterId::Bed, "", {}};
    screen.state.bed.target = 0;
    const auto off = screen.pixels();
    screen.state.bed.target = 100;
    CHECK(screen.pixels() != off);
    screen.tap(kSetKey.x, kSetKey.y);
    CHECK(screen.taps.empty());
}

TEST_CASE("asking first is navigation, confirming is a command") {
    Navigation navigation;
    CHECK(navigate(navigation, Action::EmergencyStop, 0));
    CHECK(navigation.overlay == Overlay::ConfirmEmergencyStop);
    CHECK_FALSE(navigate(navigation, Action::ConfirmEmergencyStop, 0));
    CHECK(navigation.overlay == Overlay::None);

    navigate(navigation, Action::EditTarget, static_cast<int>(HeaterId::Bed));
    for (int digit : {0, 1, 0, 5, 9}) navigate(navigation, Action::Digit, digit);
    CHECK(navigation.keypad->digits == "105");
    CHECK_FALSE(navigate(navigation, Action::SetBedTarget, 105));
    CHECK_FALSE(navigation.keypad.has_value());
    CHECK(navigation.page == Page::Home);
}

TEST_CASE("a thumbnail knows where its model is and survives bad data") {
    std::vector<std::uint8_t> pixels(4 * 4 * 4, 0);
    for (int y : {1, 2}) pixels[static_cast<std::size_t>(y * 4 + 1) * 4 + 3] = 255;
    const Thumbnail thumbnail(4, 4, pixels);
    CHECK(thumbnail.content_top() == 1);
    CHECK(thumbnail.content_bottom() == 3);
    CHECK(thumbnail.scaled(8, 100).height() == 8);
    CHECK(Thumbnail::decode_png(pixels.data(), pixels.size()).empty());
}

TEST_CASE("a heater hovering at its target does not move the graph's scale") {
    const auto labels = [](double overshoot) {
        Screen screen;
        TemperatureHistory history;
        screen.view.page = Page::Heat;
        screen.view.graph.show = {"heater_bed"};
        screen.view.temperatures = &history;
        screen.state.bed.temperature = 100 + overshoot;
        history.sample(screen.state);
        screen.state.bed.temperature = 100;
        return screen.pixels();
    };
    CHECK(labels(-0.4) == labels(0.4));
}

TEST_CASE("inverting Z swaps what the arrows do") {
    Screen screen;
    screen.state.job = JobState::Standby;
    screen.state.motion.homed = {true, true, true};
    screen.state.motion.toolhead = screen.state.motion.position = {100, 100, 50};
    screen.state.motion.maximum = {300, 300, 300};
    screen.view.page = Page::Move;
    const int z = 2 * static_cast<int>(Axis::Z);
    for (bool invert : {false, true}) {
        screen.view.invert_z = invert;
        screen.taps.clear();
        screen.show();
        screen.tap(512, 118);
        screen.tap(512, 351);
        CHECK(screen.taps == Taps{{Action::Jog, z + !invert}, {Action::Jog, z + invert}});
    }
}

TEST_CASE("inverting Z swaps the Z offset buttons and no others") {
    Screen screen;
    screen.state.motion.homed = {true, true, true};
    screen.state.fan_speed = 0.4;
    screen.view.page = Page::Tune;
    const int fan = 2 * static_cast<int>(Dial::PartFan);
    const int z = 2 * static_cast<int>(Dial::ZOffset);
    for (bool invert : {false, true}) {
        screen.view.invert_z = invert;
        screen.taps.clear();
        screen.show();
        screen.tap(527, 338);
        screen.tap(739, 338);
        screen.tap(527, 428);
        screen.tap(739, 428);
        CHECK(screen.taps == Taps{{Action::TurnDial, fan}, {Action::TurnDial, fan + 1},
                                  {Action::TurnDial, z + invert}, {Action::TurnDial, z + !invert}});
    }
}

TEST_CASE("inverting Z swaps the paper test's buttons") {
    Screen screen;
    screen.state.job = JobState::Standby;
    screen.state.motion.homed = {true, true, true};
    screen.state.z_calibration.active = true;
    screen.state.z_calibration.height = 1.4;
    screen.view.page = Page::ZOffset;
    for (bool invert : {false, true}) {
        screen.view.invert_z = invert;
        screen.taps.clear();
        screen.show();
        screen.tap(660, 170);
        screen.tap(660, 284);
        CHECK(screen.taps == Taps{{Action::MovePaperTest, invert}, {Action::MovePaperTest, !invert}});
    }
}

TEST_CASE("the startup logo builds, moves left, reveals the name and yields to Home") {
    Screen screen;
    screen.state.job = JobState::Standby;
    const auto home = screen.pixels();
    screen.startup();
    screen.advance(660);
    const auto mark = screen.pixels();
    // The yellow stripe sits at the bottom of the printer, initially centered.
    const auto yellow = [](const auto& pixels, int x) {
        const int i = (316 * kWidth + x) * 4;
        return pixels[i] < 100 && pixels[i + 1] > 200 && pixels[i + 2] > 200;
    };
    CHECK(yellow(mark, 400));
    screen.advance(960);
    const auto name = screen.pixels();
    CHECK_FALSE(yellow(name, 400));
    CHECK(yellow(name, 175));
    // The name ends at 709, and its last letter a little before that.
    for (int y = 200; y < 280; ++y) CHECK(name[static_cast<std::size_t>(y * kWidth + 708) * 4] < 40);
    screen.advance(300);
    CHECK(screen.pixels() == name);
    screen.advance(240);
    const auto fade = screen.pixels();
    CHECK(fade != name);
    CHECK(fade != home);
    screen.advance(160);
    CHECK(screen.pixels() == home);
}

TEST_CASE("a startup tap is consumed and an active print or shutdown dismisses the logo") {
    Screen screen;
    screen.state.job = JobState::Standby;
    const auto home = screen.pixels();
    screen.startup();
    screen.show();
    screen.tap(kStopButton.x, kStopButton.y);
    CHECK(screen.taps.empty());
    CHECK(screen.pixels() == home);
    screen.state.job = JobState::Printing;
    const auto printing = screen.pixels();
    screen.startup();
    CHECK(screen.pixels() == printing);
    screen.state.job = JobState::Standby;
    screen.view.availability = Availability::KlipperShutdown;
    const auto shutdown = screen.pixels();
    screen.startup();
    CHECK(screen.pixels() == shutdown);
}

TEST_CASE("General offers the startup animation switch") {
    Screen screen;
    screen.view.page = Page::Settings;
    const auto enabled = screen.pixels();
    screen.tap(700, 340);
    CHECK(screen.taps == Taps{{Action::ToggleStartupAnimation, 0}});
    screen.view.startup_animation = false;
    CHECK(screen.pixels() != enabled);
}

TEST_CASE("the language list opens under its button and closes when anything else is touched") {
    Screen screen;
    screen.view.page = Page::Settings;
    screen.show();
    screen.tap(650, 196);
    CHECK(screen.taps == Taps{{Action::OpenLanguages, 0}});
    screen.taps.clear();
    screen.view.overlay = Overlay::Languages;
    screen.show();
    screen.tap(650, 310);
    screen.tap(200, 380);
    CHECK(screen.taps == Taps{{Action::ChooseLanguage, 1}, {Action::Back, 0}});
}

TEST_CASE("Settings is where it was after a preset is changed, and at the top when opened again") {
    Screen screen;
    screen.view.page = Page::Settings;
    const auto top = screen.pixels();
    screen.press(150, 440);
    for (int y = 430; y >= 200; y -= 10) {
        screen.drag(150, y);
        screen.show();
    }
    screen.release();
    screen.settle();
    const auto scrolled = screen.pixels();
    CHECK(scrolled != top);
    screen.view.keypad = Keypad{HeaterId::Bed, "", 0};
    screen.show();
    screen.view.keypad.reset();
    CHECK(screen.pixels() == scrolled);
    screen.view.page = Page::Home;
    screen.show();
    screen.view.page = Page::Settings;
    CHECK(screen.pixels() == top);
}

TEST_CASE("presets without a button are in a list that is locked while printing") {
    std::vector<Preset> presets = default_presets();
    presets.push_back({"TPU", 230, 40});
    presets.push_back({"NEW", std::nullopt, std::nullopt});
    Screen screen;
    screen.view.presets = &presets;
    screen.view.page = Page::Heat;
    screen.state.job = JobState::Standby;
    screen.show();
    screen.tap(492, 440);
    CHECK(screen.taps == Taps{{Action::OpenPresets, 0}});
    screen.taps.clear();
    screen.view.overlay = Overlay::Presets;
    screen.show();
    screen.tap(400, 324);
    screen.tap(400, 380);
    CHECK(screen.taps == Taps{{Action::Preset, 3}});
    screen.taps.clear();
    screen.press(400, 268);
    screen.drag(700, 200);
    screen.release();
    CHECK(screen.taps.empty());
    screen.state.job = JobState::Printing;
    screen.show();
    screen.tap(400, 324);
    screen.tap(492, 440);
    for (const auto& [action, argument] : screen.taps) CHECK(action != Action::Preset);
}

TEST_CASE("the keyboard saves only a name that is free") {
    Screen screen;
    screen.view.page = Page::Settings;
    screen.view.preset_name = "PLA";
    screen.show();
    screen.tap(124, 264);
    screen.tap(680, 442);
    CHECK(screen.taps == Taps{{Action::TypeKey, 11}});
    screen.view.preset_name = "PLAQ";
    screen.show();
    screen.tap(680, 442);
    CHECK(screen.taps.back() == std::pair{Action::SavePreset, 0});
}

TEST_CASE("Home cools down only what is heating") {
    Screen screen;
    screen.state.job = JobState::Standby;
    screen.show();
    screen.tap(704, 440);
    CHECK(screen.taps == Taps{{Action::Cooldown, 0}});
    screen.taps.clear();
    screen.state.extruder.target = screen.state.bed.target = 0;
    screen.show();
    screen.tap(704, 440);
    CHECK(screen.taps.empty());
}

TEST_CASE("an update is offered by a tap, but not during a print") {
    Screen screen;
    Updates updates;
    updates.loaded = true;
    UpdateSource source;
    source.id = "alabaster";
    source.mountainvue = true;
    source.state = UpdateState::Available;
    updates.sources = {source};
    screen.view.updates = &updates;
    screen.view.page = Page::Updates;
    constexpr lv_point_t kUpdateButton{735, 212};
    screen.show();
    screen.tap(kUpdateButton.x, kUpdateButton.y);
    CHECK(screen.taps.empty());
    screen.state.job = JobState::Standby;
    screen.show();
    screen.tap(kUpdateButton.x, kUpdateButton.y);
    CHECK(screen.taps == Taps{{Action::AskUpdate, 0}});
}

TEST_CASE("System offers a shutdown, but during a print only the screen restarts") {
    Screen screen;
    screen.view.page = Page::System;
    constexpr lv_point_t kRestartScreen{210, 440};
    constexpr lv_point_t kShutDown{675, 440};
    screen.show();
    screen.tap(kShutDown.x, kShutDown.y);
    CHECK(screen.taps.empty());
    screen.tap(kRestartScreen.x, kRestartScreen.y);
    CHECK(screen.taps == Taps{{Action::AskRestart, static_cast<int>(Restart::Screen)}});
    screen.taps.clear();
    screen.state.job = JobState::Standby;
    screen.show();
    screen.tap(kShutDown.x, kShutDown.y);
    CHECK(screen.taps == Taps{{Action::AskRestart, static_cast<int>(Restart::ShutDown)}});
}

TEST_CASE("the console stays at its newest line until it is scrolled away") {
    constexpr lv_point_t kNewestButton{700, 360};
    Screen screen;
    ConsoleLog log;
    for (int i = 0; i < 60; ++i) log.add_command("G1 X" + std::to_string(i), i);
    screen.state.job = JobState::Standby;
    screen.view.page = Page::Console;
    screen.view.console = &log;
    const auto tapped = [&] {
        screen.taps.clear();
        screen.tap(300, 380);
        return screen.taps.empty() ? std::pair{Action::Back, 0} : screen.taps.back();
    };
    screen.show();
    CHECK(tapped() == std::pair{Action::ReuseGcode, 59});
    log.add_command("G28", 60);
    screen.show();
    CHECK(tapped() == std::pair{Action::ReuseGcode, 60});

    screen.taps.clear();
    screen.press(300, 150);
    for (int y = 160; y <= 350; y += 10) screen.drag(300, y);
    screen.release();
    screen.settle();
    CHECK(screen.taps.empty());
    screen.show();
    const auto before = tapped();
    CHECK(before.second < 58);
    log.add_command("M84", 61);
    screen.show();
    CHECK(tapped() == before);
    screen.taps.clear();
    screen.tap(kNewestButton.x, kNewestButton.y);
    CHECK(screen.taps == Taps{{Action::ShowNewest, 0}});
    ++screen.view.choices.newest;
    screen.show();
    CHECK(tapped() == std::pair{Action::ReuseGcode, 61});
}

TEST_CASE("nothing on the console can be sent during a print or a pause") {
    Screen screen;
    ConsoleLog log;
    log.add_command("G28", 1);
    screen.view.page = Page::Console;
    screen.view.console = &log;
    for (JobState job : {JobState::Printing, JobState::Paused}) {
        screen.state.job = job;
        screen.show();
        screen.tap(300, 135);
        screen.tap(300, 440);
        CHECK(screen.taps.empty());
    }
}

TEST_CASE("the keyboard types every printable character") {
    std::string typed;
    for (KeySet keys : {KeySet::Lower, KeySet::Upper, KeySet::Symbols}) {
        Screen screen;
        screen.state.job = JobState::Standby;
        screen.view.page = Page::Console;
        screen.view.typing = Typing{Typing::Purpose::Gcode, "", keys};
        screen.show();
        for (int y = 145; y < kHeight; y += 20) {
            for (int x = 90; x < kWidth; x += 20) screen.tap(x, y);
        }
        for (const auto& [action, argument] : screen.taps) {
            if (action == Action::TypeCharacter) typed += static_cast<char>(argument);
        }
    }
    for (char c = ' '; c <= '~'; ++c) {
        CAPTURE(c);
        CHECK(typed.find(c) != std::string::npos);
    }
}

TEST_CASE("Power and Network open over a printer that cannot be reached") {
    Screen screen;
    const std::vector<PowerDevice> devices{{"psu", "Psu", PowerStatus::On, true}};
    screen.view.power_devices = &devices;
    screen.view.page = Page::Power;
    screen.view.availability = Availability::KlipperShutdown;
    screen.show();
    screen.tap(300, 150);
    CHECK(screen.taps == Taps{{Action::TogglePower, 0}});

    screen.taps.clear();
    screen.view.availability = Availability::Ready;
    screen.show();
    screen.tap(300, 150);
    CHECK(screen.taps.empty());

    screen.view.availability = Availability::MoonrakerReconnecting;
    screen.show();
    screen.tap(300, 150);
    CHECK(screen.taps.empty());

    NetworkView network;
    network.network.loaded = network.network.managed = network.network.has_wifi = true;
    network.network.wifi = {{"Home", 80, WifiSecurity::Password, false, ""}};
    screen.view.network = &network;
    screen.view.page = Page::Network;
    screen.show();
    screen.tap(500, 150);
    CHECK(screen.taps == Taps{{Action::ChooseNetwork, 0}});
}

TEST_CASE("the clock takes a touch anywhere but on the emergency stop") {
    Screen screen;
    screen.state.job = JobState::Standby;
    screen.view.page = Page::Clock;
    screen.view.clock = "14:50";
    screen.show();
    screen.tap(40, 40);
    screen.tap(40, 300);
    screen.tap(400, 200);
    CHECK(screen.taps == Taps{{Action::CloseClock, 0}, {Action::CloseClock, 0}, {Action::CloseClock, 0}});
    screen.taps.clear();
    screen.tap(kStopButton.x, kStopButton.y);
    CHECK(screen.taps == Taps{{Action::EmergencyStop, 0}});
    screen.taps.clear();
    screen.press(kStopButton.x, kStopButton.y);
    screen.drag(400, 300);
    screen.release();
    CHECK(screen.taps.empty());
}

TEST_CASE("the touch that closes the clock presses nothing on Home") {
    Screen screen;
    screen.view.page = Page::Clock;
    screen.state.job = JobState::Standby;
    screen.show();
    screen.press(kPauseButton.x, kPauseButton.y);
    screen.view.page = Page::Home;
    screen.state.job = JobState::Printing;
    screen.show();
    screen.release();
    CHECK(screen.taps.empty());
}

TEST_CASE("a recent file on Home opens, and dragging between two does nothing") {
    Screen screen;
    screen.state.job = JobState::Standby;
    const std::vector<GcodeFile> files{{"a.gcode", 3, {}}, {"b.gcode", 2, {}}, {"c.gcode", 1, {}}};
    screen.view.recent_files = &files;
    screen.view.home_view = HomeView::RecentFiles;
    screen.show();
    screen.tap(390, 280);
    screen.tap(740, 280);
    CHECK(screen.taps == Taps{{Action::OpenRecentFile, 1}, {Action::ShowPage, static_cast<int>(Page::Files)}});
    screen.taps.clear();
    screen.press(200, 280);
    screen.drag(390, 280);
    screen.release();
    CHECK(screen.taps.empty());
}

TEST_CASE("Settings offers the time before the clock") {
    Screen screen;
    screen.view.page = Page::Settings;
    screen.view.clock_minutes = 10;
    screen.show();
    screen.tap(480, 408);
    CHECK(screen.taps == Taps{{Action::ChooseClockMinutes, 1}});
}

TEST_CASE("Settings offers the rotations that fit") {
    Screen screen;
    screen.view.page = Page::Settings;
    screen.view.rotation_fits = {true, false, true, false};
    screen.show();
    screen.tap(564, 272);
    CHECK(screen.taps.empty());
    screen.tap(648, 272);
    CHECK(screen.taps == Taps{{Action::ChooseRotation, 2}});
}

TEST_CASE("the result of the last print can be closed") {
    Screen screen;
    screen.state.job = JobState::Standby;
    LastJob job;
    job.id = "1";
    job.filename = "a.gcode";
    job.outcome = JobState::Complete;
    screen.state.last_job = job;
    screen.view.open_result = true;
    screen.show();
    screen.tap(400, 360);
    screen.tap(700, 360);
    CHECK(screen.taps == Taps{{Action::PrintAgain, 0}, {Action::CloseResult, 0}});
    screen.taps.clear();
    screen.press(400, 360);
    screen.drag(700, 360);
    screen.release();
    CHECK(screen.taps.empty());
}

TEST_CASE("the bed screws' answers take a tap only in a round, and cancelling always does") {
    Screen screen;
    screen.state.motion.homed = {true, true, true};
    screen.state.job = JobState::Standby;
    screen.state.screw_round.emplace();
    screen.state.screw_round->screws = {{"A", 0, 0}, {"B", 10, 0}};
    screen.view.page = Page::BedScrews;
    screen.show();
    constexpr lv_point_t kLeft{150, 440}, kRight{700, 440};
    screen.tap(kRight.x, kRight.y);
    CHECK(screen.taps == Taps{{Action::StartScrews, 0}});
    screen.taps.clear();
    screen.state.screw_round->active = true;
    screen.show();
    screen.tap(kRight.x, kRight.y);
    screen.tap(kLeft.x, kLeft.y);
    CHECK(screen.taps == Taps{{Action::AcceptScrew, 0}, {Action::AbortScrews, 0}});
    screen.taps.clear();
    screen.view.pending = {{Action::AcceptScrew, 0}};
    screen.show();
    screen.tap(kRight.x, kRight.y);
    screen.tap(kLeft.x, kLeft.y);
    CHECK(screen.taps == Taps{{Action::AbortScrews, 0}});
}

TEST_CASE("vibrations cannot be measured during a print, nor twice at once") {
    Screen screen;
    screen.state.motion.homed = {true, true, true};
    screen.state.shaper.present = screen.state.shaper.can_measure = true;
    screen.view.page = Page::InputShaper;
    screen.show();
    constexpr lv_point_t kBoth{680, 440}, kCard{200, 200};
    screen.tap(kBoth.x, kBoth.y);
    screen.tap(kCard.x, kCard.y);
    CHECK(screen.taps.empty());
    screen.state.job = JobState::Standby;
    screen.show();
    screen.tap(kBoth.x, kBoth.y);
    screen.tap(kCard.x, kCard.y);
    CHECK(screen.taps == Taps{{Action::AskMeasureShaper, static_cast<int>(ShaperAxes::Both)}, {Action::OpenShaperAxis, 0}});
    screen.taps.clear();
    begin_measuring(screen.state.shaper, ShaperAxes::Both);
    screen.show();
    screen.tap(kBoth.x, kBoth.y);
    screen.tap(kCard.x, kCard.y);
    CHECK(screen.taps.empty());
}

TEST_CASE("the icon beside the time opens Updates, and is there only when there is a new version") {
    Screen screen;
    screen.view.clock = "14:50";
    Updates updates;
    UpdateSource source;
    source.id = kScreenSource;
    updates.sources = {source};
    screen.view.updates = &updates;
    int found = 0;
    for (const UpdateState state : {UpdateState::Current, UpdateState::LocalChanges, UpdateState::Available}) {
        updates.sources[0].state = state;
        screen.show();
        for (int x = 400; x < 800; x += 20) {
            screen.taps.clear();
            screen.tap(x, 26);
            if (screen.taps != Taps{{Action::ShowPage, static_cast<int>(Page::Updates)}}) continue;
            CHECK(state == UpdateState::Available);
            ++found;
        }
    }
    CHECK(found >= 2);
}

TEST_CASE("installing by itself can be chosen only when new versions are looked for") {
    Screen screen;
    screen.view.page = Page::Settings;
    const auto tap_last_row = [&] {
        screen.show();
        screen.press(150, 440);
        for (int y = 430; y >= 190; y -= 10) {
            screen.drag(150, y);
            screen.show();
        }
        screen.release();
        screen.settle();
        screen.taps.clear();
        std::vector<Action> hit;
        for (int y = 110; y < 470; y += 20) {
            screen.taps.clear();
            screen.tap(480, y);
            if (!screen.taps.empty()) hit.push_back(screen.taps.front().first);
        }
        return std::count(hit.begin(), hit.end(), Action::ChooseUpdateInstallMinutes);
    };
    screen.view.update_check_days = 1;
    CHECK(tap_last_row() > 0);
    screen.view.page = Page::Home;
    screen.show();
    screen.view.page = Page::Settings;
    screen.view.update_check_days = 0;
    CHECK(tap_last_row() == 0);
}

TEST_CASE("a line of the ready check opens its page") {
    Screen screen;
    screen.state.job = JobState::Standby;
    screen.state.spoolman = true;
    screen.state.mesh.emplace();
    screen.state.filament_sensors = {{"filament_switch_sensor runout", "Runout", false}};
    screen.show();
    screen.tap(300, 200);
    screen.tap(300, 284);
    screen.tap(300, 370);
    screen.tap(700, 284);
    const auto show = [](Page page) { return std::pair{Action::ShowPage, static_cast<int>(page)}; };
    CHECK(screen.taps == Taps{show(Page::Spools), show(Page::BedMesh), show(Page::Filament), show(Page::Files)});
    screen.taps.clear();
    screen.press(300, 200);
    screen.drag(300, 284);
    screen.release();
    CHECK(screen.taps.empty());
}

TEST_CASE("quick controls that move the printer wait for a calibration and a lost connection") {
    Screen screen;
    screen.state.job = JobState::Standby;
    screen.view.home_view = HomeView::QuickControls;
    screen.view.quick_controls = std::vector<std::string>{"home", "motors_off", "output_pin light", "power filter"};
    screen.state.outputs = {{"output_pin light", "Light", OutputKind::Switch}};
    const std::vector<PowerDevice> devices{{"filter", "Filter", PowerStatus::Off, false}};
    screen.view.power_devices = &devices;
    const auto tap_all = [&] {
        screen.taps.clear();
        screen.show();
        for (int x : {180, 360, 540, 710}) screen.tap(x, 284);
    };
    tap_all();
    CHECK(screen.taps == Taps{{Action::HomeAxes, 0}, {Action::ToggleOutput, 0}, {Action::TogglePower, 0}, {Action::MotorsOff, 0}});

    screen.state.z_calibration.active = true;
    tap_all();
    CHECK(screen.taps == Taps{{Action::ToggleOutput, 0}, {Action::TogglePower, 0}});
    screen.state.z_calibration.active = false;
    screen.view.pending = {{Action::HomeAxes, 0}};
    tap_all();
    CHECK(screen.taps == Taps{{Action::ToggleOutput, 0}, {Action::TogglePower, 0}});
    screen.view.pending.clear();
    screen.view.availability = Availability::MoonrakerReconnecting;
    tap_all();
    CHECK(screen.taps.empty());

    screen.view.availability = Availability::Ready;
    screen.show();
    screen.taps.clear();
    screen.press(180, 284);
    screen.drag(360, 284);
    screen.release();
    CHECK(screen.taps.empty());
}
