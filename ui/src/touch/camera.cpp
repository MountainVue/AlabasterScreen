#include "touch/screen.hpp"

namespace alabaster_screen::ui {

namespace {
constexpr int kFrame = 4;
}

DisplayInfo Screen::camera_size(int width, int height) {
    const Rect room = below_title(body(width, height));
    return {room.w - 2 * kFrame, room.h - 2 * kFrame};
}

void Screen::camera() {
    const Rect area = subpage(t_(Text::Camera));
    card(area);
    if (const lv_image_dsc_t* picture = pictures_.camera()) {
        return p_.picture(area.x + (area.w - static_cast<int>(picture->header.w)) / 2,
                          area.y + (area.h - static_cast<int>(picture->header.h)) / 2, *picture);
    }
    message(area, t_(view_.camera && view_.camera->failed ? Text::CameraUnavailable : Text::LoadingCamera));
}

} // namespace alabaster_screen::ui
