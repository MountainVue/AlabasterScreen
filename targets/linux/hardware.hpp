#pragma once

#include <lvgl.h>

#include <cstdint>
#include <string>
#include <vector>

namespace alabaster_screen::app {

struct Framebuffer {
    std::string path;
    int width = 0;
    int height = 0;
    int bits_per_pixel = 0;
};

/** The screens the kernel offers: HDMI, DSI and SPI panels alike. */
std::vector<Framebuffer> find_framebuffers();

/** `rotation` is 0, 90, 180 or 270 degrees. */
lv_display_t* open_framebuffer(const Framebuffer& framebuffer, int rotation);

void rotate(lv_display_t* display, int rotation);

/**
 * Takes over the virtual terminal the service was given, so the kernel's text
 * console and its cursor stop drawing over the screen. Gives it back at the
 * end. Does nothing when standard input is not a terminal.
 */
class Console {
public:
    Console();
    ~Console();
    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

private:
    int previous_mode_ = -1;
};

/** The touch panel, found on its own and found again if it is unplugged. */
class Touch {
public:
    /** `width` and `height` are the panel's own, before rotation. */
    Touch(lv_display_t* display, int width, int height);
    ~Touch();
    Touch(const Touch&) = delete;
    Touch& operator=(const Touch&) = delete;

private:
    bool open_device();
    void close_device();
    void read(lv_indev_data_t& data);

    lv_indev_t* indev_ = nullptr;
    int width_;
    int height_;
    int fd_ = -1;
    std::uint32_t searched_at_ = 0;
    bool searched_ = false;
    /** The panel reports a single touch the classic way beside multitouch. */
    bool single_touch_ = false;
    int min_x_ = 0, max_x_ = 0, min_y_ = 0, max_y_ = 0;
    int slot_ = 0;
    int x_ = 0, y_ = 0;
    bool pressed_ = false;
};

} // namespace alabaster_screen::app
