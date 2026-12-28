#pragma once

#include "touch/painter.hpp"
#include "touch/screen.hpp"

#include "alabaster_screen/ui/profile.hpp"

#include <map>
#include <set>

namespace alabaster_screen::ui {

/**
 * Landscape colour touchscreens from 800x480 up, in Alabaster's dark theme.
 *
 * docs/design/touch-landscape.html is the specification: at 800x480 this
 * profile reproduces its coordinates. Other screens show the same at another
 * scale, and give the cards the extra room that other proportions leave. Change
 * the mockup first, then this file.
 *
 * The pages themselves are drawn by `Screen`, in ui/src/touch.
 */
class TouchLandscapeProfile final : public Profile {
public:
    static constexpr int kMinWidth = Scale::kMockupWidth;
    static constexpr int kMinHeight = Scale::kMockupHeight;

    static int fit(const DisplayInfo& display);
    static std::unique_ptr<Profile> create();

    void attach(lv_obj_t* screen, const Strings& strings, ActionHandler on_action) override;
    ~TouchLandscapeProfile() override;
    void show_startup() override;
    void show(const ScreenView& view) override;
    DisplayInfo camera_size() const override;
    int row_picture_size() const override;
    void show_build(const BuildLog& log) override;

private:
    const Picture* picture(const Thumbnail* source, int width, int height);
    const lv_image_dsc_t* row_picture(const ScreenView& view, const GcodeFile& file, std::set<std::string>& shown);
    const lv_image_dsc_t* card_picture(const ScreenView& view, const GcodeFile& file, int width, int height,
                                       std::set<std::string>& shown);
    const lv_image_dsc_t* camera_picture(const ScreenView& view);
    const MeshPicture* mesh_picture(const PrinterState& state, int width, int height);

    lv_obj_t* startup_ = nullptr;
    /** What `startup_` draws. */
    Picture startup_logo_;
    Mask startup_name_[2];
    lv_obj_t* screen_ = nullptr;
    const Strings* strings_ = nullptr;
    std::unique_ptr<Painter> painter_;
    Page page_ = Page::Home;

    std::unique_ptr<Picture> picture_;
    std::unique_ptr<Picture> retired_;
    std::vector<std::uint8_t> picture_source_;
    int picture_width_ = 0;
    int picture_height_ = 0;
    /** Those of the file list and of the cards on Home. */
    std::map<std::string, Picture> file_pictures_;

    std::unique_ptr<MeshPicture> mesh_picture_;
    std::unique_ptr<MeshPicture> retired_mesh_;
    MeshSurface mesh_surface_;

    struct CameraFrame {
        std::shared_ptr<const Thumbnail> picture;
        lv_image_dsc_t image{};
    };
    std::unique_ptr<CameraFrame> camera_frame_;
    std::unique_ptr<CameraFrame> retired_camera_frame_;
};

} // namespace alabaster_screen::ui
