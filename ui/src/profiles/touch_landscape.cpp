#include "profiles/touch_landscape.hpp"

#include "touch/build.hpp"
#include "touch/screen.hpp"

#include <iterator>
#include <utility>

namespace alabaster_screen::ui {

namespace {

lv_image_dsc_t describe(const Thumbnail& thumbnail) {
    lv_image_dsc_t image{};
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_ARGB8888;
    image.header.w = static_cast<std::uint32_t>(thumbnail.width());
    image.header.h = static_cast<std::uint32_t>(thumbnail.height());
    image.header.stride = static_cast<std::uint32_t>(thumbnail.width() * 4);
    image.data_size = static_cast<std::uint32_t>(thumbnail.pixels().size());
    image.data = thumbnail.pixels().data();
    return image;
}

} // namespace

int TouchLandscapeProfile::fit(const DisplayInfo& display) {
    if (display.width < kMinWidth || display.height < kMinHeight || display.width <= display.height) return 0;
    return 100;
}

std::unique_ptr<Profile> TouchLandscapeProfile::create() { return std::make_unique<TouchLandscapeProfile>(); }

void TouchLandscapeProfile::attach(lv_obj_t* screen, const Strings& strings, ActionHandler on_action) {
    screen_ = screen;
    strings_ = &strings;
    painter_ = std::make_unique<Painter>(std::move(on_action));
    lv_obj_set_style_bg_color(screen_, lv_color_hex(kSurfaceCanvas), 0);
    lv_obj_set_style_bg_opa(screen_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen_, LV_OBJ_FLAG_SCROLLABLE);
}

const Picture* TouchLandscapeProfile::picture(const Thumbnail* source, int width, int height) {
    if (source == nullptr || source->empty()) return nullptr;
    if (!picture_ || picture_width_ != width || picture_height_ != height || picture_source_ != source->pixels()) {
        auto next = std::make_unique<Picture>();
        next->color = source->scaled(width, height);
        next->grey = next->color.greyscale();
        next->color_image = describe(next->color);
        next->grey_image = describe(next->grey);
        picture_source_ = source->pixels();
        picture_width_ = width;
        picture_height_ = height;
        // The widgets still point at the old picture until this frame is drawn.
        retired_ = std::move(picture_);
        picture_ = std::move(next);
    }
    return picture_.get();
}

const lv_image_dsc_t* TouchLandscapeProfile::row_picture(const ScreenView& view, const GcodeFile& file,
                                                         std::set<std::string>& shown) {
    if (view.row_pictures == nullptr) return nullptr;
    const std::string key = row_picture_key(file);
    const auto source = view.row_pictures->find(key);
    if (source == view.row_pictures->end() || source->second.empty()) return nullptr;
    shown.insert(key);
    auto [entry, added] = row_pictures_.try_emplace(key);
    if (added) {
        entry->second.color = source->second;
        entry->second.color_image = describe(entry->second.color);
    }
    return &entry->second.color_image;
}

void TouchLandscapeProfile::show_build(const BuildLog& log) {
    lv_display_t* display = lv_obj_get_display(screen_);
    painter_->begin(screen_);
    draw_build(*painter_, *strings_, log, lv_display_get_horizontal_resolution(display),
               lv_display_get_vertical_resolution(display));
    painter_->end();
}

void TouchLandscapeProfile::show(const ScreenView& view) {
    lv_display_t* display = lv_obj_get_display(screen_);
    painter_->begin(screen_);
    std::set<std::string> shown;
    const PictureSources pictures{
        [&](int width, int height) { return picture(view.thumbnail, width, height); },
        [&](const GcodeFile& file) { return row_picture(view, file, shown); },
    };
    Screen(*painter_, *strings_, view, pictures,
           lv_display_get_horizontal_resolution(display), lv_display_get_vertical_resolution(display))
        .draw();
    painter_->end();
    retired_.reset();
    for (auto it = row_pictures_.begin(); it != row_pictures_.end();) {
        it = shown.count(it->first) ? std::next(it) : row_pictures_.erase(it);
    }
}

} // namespace alabaster_screen::ui
