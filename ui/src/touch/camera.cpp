#include "touch/screen.hpp"

namespace alabaster_screen::ui {

namespace {
constexpr int kFrame = 4;
}

DisplayInfo Screen::camera_size(int width, int height) {
    const Rect room = body(width, height);
    return {room.w - 2 * kFrame, room.h - 2 * kFrame};
}

void Screen::camera() {
    card(body_);
    if (const lv_image_dsc_t* picture = pictures_.camera()) {
        return p_.picture(body_.x + (body_.w - static_cast<int>(picture->header.w)) / 2,
                          body_.y + (body_.h - static_cast<int>(picture->header.h)) / 2, *picture);
    }
    message(body_, t_(view_.camera && view_.camera->failed ? Text::CameraUnavailable : Text::LoadingCamera));
}

} // namespace alabaster_screen::ui
