#include "profiles/touch_landscape.hpp"

#include "touch/build.hpp"
#include "touch/screen.hpp"

#include <iterator>
#include <utility>

namespace alabaster_screen::ui {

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
    width = painter_->scale().length(width);
    height = painter_->scale().length(height);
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
    auto [entry, added] = file_pictures_.try_emplace(key);
    if (added) {
        entry->second.color = source->second;
        entry->second.color_image = describe(entry->second.color);
    }
    return &entry->second.color_image;
}

const lv_image_dsc_t* TouchLandscapeProfile::card_picture(const ScreenView& view, const GcodeFile& file, int width,
                                                          int height, std::set<std::string>& shown) {
    width = painter_->scale().length(width);
    height = painter_->scale().length(height);
    if (view.card_pictures == nullptr) return nullptr;
    const auto source = view.card_pictures->find(card_picture_key(file));
    if (source == view.card_pictures->end() || source->second.empty()) return nullptr;
    const std::string key = std::to_string(width) + "x" + std::to_string(height) + " " + source->first;
    shown.insert(key);
    auto [entry, added] = file_pictures_.try_emplace(key);
    if (added) {
        entry->second.color = source->second.scaled(width, height);
        entry->second.color_image = describe(entry->second.color);
    }
    return &entry->second.color_image;
}

DisplayInfo TouchLandscapeProfile::camera_size() const {
    const Scale scale = scale_of(screen_);
    const DisplayInfo room = Screen::camera_size(scale.width(), scale.height());
    return {scale.length(room.width), scale.length(room.height)};
}

int TouchLandscapeProfile::row_picture_size() const { return scale_of(screen_).length(kRowPicture); }

const lv_image_dsc_t* TouchLandscapeProfile::camera_picture(const ScreenView& view) {
    if (!view.camera || !view.camera->picture || view.camera->picture->empty()) return nullptr;
    if (!camera_frame_ || camera_frame_->picture != view.camera->picture) {
        auto next = std::make_unique<CameraFrame>();
        next->picture = view.camera->picture;
        next->image = describe(*next->picture);
        retired_camera_frame_ = std::move(camera_frame_);
        camera_frame_ = std::move(next);
    }
    return &camera_frame_->image;
}

const MeshPicture* TouchLandscapeProfile::mesh_picture(const PrinterState& state, int width, int height) {
    std::optional<MeshSurface> surface = mesh_surface(state);
    if (!surface) return nullptr;
    const Scale& scale = painter_->scale();
    if (!mesh_picture_ || mesh_picture_->pixels.width() != scale.length(width) || mesh_picture_->pixels.height() != scale.length(height) ||
        !(mesh_surface_ == *surface)) {
        auto next = std::make_unique<MeshPicture>(draw_mesh(*surface, width, height, scale.factor()));
        next->image = describe(next->pixels);
        mesh_surface_ = std::move(*surface);
        retired_mesh_ = std::move(mesh_picture_);
        mesh_picture_ = std::move(next);
    }
    return mesh_picture_.get();
}

void TouchLandscapeProfile::show_build(const BuildLog& log) {
    painter_->begin(screen_, strings_->code());
    draw_build(*painter_, *strings_, log);
    painter_->end();
}

void TouchLandscapeProfile::show(const ScreenView& view) {
    if (startup_ && (has_active_job(*view.state) || view.state->job == JobState::Error ||
                     view.availability == Availability::KlipperShutdown || view.availability == Availability::KlipperError)) {
        lv_obj_delete(startup_);
    }
    if (view.page != Page::Clock) {
        if (view.page != page_ && view.page != parent(page_)) painter_->forget_scrolling();
        page_ = view.page;
    }
    painter_->begin(screen_, strings_->code());
    std::set<std::string> shown;
    const PictureSources pictures{
        [&](int width, int height) { return picture(view.thumbnail, width, height); },
        [&](const GcodeFile& file) { return row_picture(view, file, shown); },
        [&](const GcodeFile& file, int width, int height) { return card_picture(view, file, width, height, shown); },
        [&](int width, int height) { return mesh_picture(*view.state, width, height); },
        [&] { return camera_picture(view); },
    };
    Screen(*painter_, *strings_, view, pictures).draw();
    painter_->end();
    retired_.reset();
    retired_mesh_.reset();
    retired_camera_frame_.reset();
    if (view.page != Page::Camera) camera_frame_.reset();
    for (auto it = file_pictures_.begin(); it != file_pictures_.end();) {
        it = shown.count(it->first) ? std::next(it) : file_pictures_.erase(it);
    }
}

} // namespace alabaster_screen::ui
