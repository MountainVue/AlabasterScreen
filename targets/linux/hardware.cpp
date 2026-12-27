#include "hardware.hpp"

#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <linux/kd.h>
#include <linux/vt.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <system_error>

namespace alabaster_screen::app {

namespace {

constexpr std::uint32_t kSearchInterval = 3000;

std::vector<std::string> devices(const std::string& directory, const std::string& prefix) {
    std::vector<std::string> paths;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(directory, error)) {
        const std::string name = entry.path().filename().string();
        if (name.compare(0, prefix.size(), prefix) == 0) paths.push_back(entry.path().string());
    }
    std::sort(paths.begin(), paths.end(), [](const std::string& a, const std::string& b) {
        return a.size() != b.size() ? a.size() < b.size() : a < b;
    });
    return paths;
}

template <std::size_t Bits> class Capabilities {
public:
    bool has(unsigned bit) const { return (bytes_[bit / 8] >> (bit % 8)) & 1; }
    std::uint8_t* data() { return bytes_; }
    static constexpr std::size_t size() { return Bits / 8 + 1; }

private:
    std::uint8_t bytes_[Bits / 8 + 1] = {};
};

int scale(int value, int low, int high, int size) {
    if (high <= low) return std::clamp(value, 0, size - 1);
    const auto scaled = static_cast<std::int64_t>(value - low) * (size - 1) / (high - low);
    return static_cast<int>(std::clamp<std::int64_t>(scaled, 0, size - 1));
}

} // namespace

std::vector<Framebuffer> find_framebuffers() {
    std::vector<Framebuffer> found;
    for (const std::string& path : devices("/dev", "fb")) {
        const int fd = open(path.c_str(), O_RDWR | O_CLOEXEC);
        fb_var_screeninfo info{};
        if (fd >= 0 && ioctl(fd, FBIOGET_VSCREENINFO, &info) == 0) {
            found.push_back({path, static_cast<int>(info.xres), static_cast<int>(info.yres),
                             static_cast<int>(info.bits_per_pixel)});
        } else {
            std::cerr << path << ": " << std::generic_category().message(errno) << "\n";
        }
        if (fd >= 0) close(fd);
    }
    return found;
}

lv_display_t* open_framebuffer(const Framebuffer& framebuffer, int rotation) {
    lv_display_t* display = lv_linux_fbdev_create();
    lv_linux_fbdev_set_file(display, framebuffer.path.c_str());
    rotate(display, rotation);
    return display;
}

void rotate(lv_display_t* display, int rotation) {
    lv_display_set_rotation(display, rotation == 90    ? LV_DISPLAY_ROTATION_90
                                     : rotation == 180 ? LV_DISPLAY_ROTATION_180
                                     : rotation == 270 ? LV_DISPLAY_ROTATION_270
                                                       : LV_DISPLAY_ROTATION_0);
}

Console::Console() {
    int mode = 0;
    if (ioctl(STDIN_FILENO, KDGETMODE, &mode) != 0) return;
    if (ioctl(STDIN_FILENO, KDSETMODE, KD_GRAPHICS) != 0) {
        std::cerr << "could not take over the console; text may show through\n";
        return;
    }
    previous_mode_ = mode;
    struct stat info{};
    if (fstat(STDIN_FILENO, &info) == 0) ioctl(STDIN_FILENO, VT_ACTIVATE, minor(info.st_rdev));
}

Console::~Console() {
    if (previous_mode_ >= 0) ioctl(STDIN_FILENO, KDSETMODE, previous_mode_);
}

Touch::Touch(lv_display_t* display, int width, int height) : width_(width), height_(height) {
    indev_ = lv_indev_create();
    lv_indev_set_type(indev_, LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(indev_, display);
    lv_indev_set_user_data(indev_, this);
    lv_indev_set_read_cb(indev_, [](lv_indev_t* indev, lv_indev_data_t* data) {
        static_cast<Touch*>(lv_indev_get_user_data(indev))->read(*data);
    });
}

Touch::~Touch() {
    lv_indev_delete(indev_);
    close_device();
}

void Touch::close_device() {
    if (fd_ >= 0) close(fd_);
    fd_ = -1;
    pressed_ = false;
}

bool Touch::open_device() {
    for (const std::string& path : devices("/dev/input", "event")) {
        const int fd = open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        Capabilities<ABS_MAX> axes;
        Capabilities<KEY_MAX> keys;
        Capabilities<INPUT_PROP_MAX> properties;
        ioctl(fd, EVIOCGBIT(EV_ABS, axes.size()), axes.data());
        ioctl(fd, EVIOCGBIT(EV_KEY, keys.size()), keys.data());
        ioctl(fd, EVIOCGPROP(properties.size()), properties.data());

        const bool classic = axes.has(ABS_X) && axes.has(ABS_Y) && keys.has(BTN_TOUCH);
        const bool multitouch = axes.has(ABS_MT_POSITION_X) && axes.has(ABS_MT_POSITION_Y);
        const bool touchpad = properties.has(INPUT_PROP_POINTER);
        if ((!classic && !multitouch) || touchpad) {
            close(fd);
            continue;
        }
        single_touch_ = classic;
        input_absinfo x{}, y{};
        ioctl(fd, EVIOCGABS(classic ? ABS_X : ABS_MT_POSITION_X), &x);
        ioctl(fd, EVIOCGABS(classic ? ABS_Y : ABS_MT_POSITION_Y), &y);
        min_x_ = x.minimum;
        max_x_ = x.maximum;
        min_y_ = y.minimum;
        max_y_ = y.maximum;
        slot_ = 0;
        char name[128] = "";
        ioctl(fd, EVIOCGNAME(sizeof name - 1), name);
        std::cerr << "touch: " << path << " (" << name << ")\n";
        fd_ = fd;
        return true;
    }
    return false;
}

void Touch::read(lv_indev_data_t& data) {
    if (fd_ < 0 && (!searched_ || lv_tick_elaps(searched_at_) > kSearchInterval)) {
        if (!open_device() && !searched_) std::cerr << "no touch panel found; still looking\n";
        searched_ = true;
        searched_at_ = lv_tick_get();
    }

    const bool was_pressed = pressed_;
    input_event event{};
    while (fd_ >= 0) {
        const ssize_t count = ::read(fd_, &event, sizeof event);
        if (count != static_cast<ssize_t>(sizeof event)) {
            if (count < 0 && errno == EINTR) continue;
            if (count < 0 && errno == EAGAIN) break;
            std::cerr << "touch panel lost\n";
            close_device();
            break;
        }
        if (event.type == EV_SYN && event.code == SYN_REPORT) {
            // Hand over each press and release on its own, so a tap that starts
            // and ends between two reads is not missed.
            if (pressed_ != was_pressed) {
                data.continue_reading = true;
                break;
            }
        } else if (event.type == EV_SYN && event.code == SYN_DROPPED) {
            pressed_ = false;
        } else if (single_touch_) {
            if (event.type == EV_ABS && event.code == ABS_X) x_ = event.value;
            if (event.type == EV_ABS && event.code == ABS_Y) y_ = event.value;
            if (event.type == EV_KEY && event.code == BTN_TOUCH) pressed_ = event.value != 0;
        } else if (event.type == EV_ABS) {
            if (event.code == ABS_MT_SLOT) slot_ = event.value;
            if (slot_ != 0) continue;
            if (event.code == ABS_MT_POSITION_X) x_ = event.value;
            if (event.code == ABS_MT_POSITION_Y) y_ = event.value;
            if (event.code == ABS_MT_TRACKING_ID) pressed_ = event.value >= 0;
        }
    }
    data.point.x = scale(x_, min_x_, max_x_, width_);
    data.point.y = scale(y_, min_y_, max_y_, height_);
    data.state = pressed_ ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

} // namespace alabaster_screen::app
