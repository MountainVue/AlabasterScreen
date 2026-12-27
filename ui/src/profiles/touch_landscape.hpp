#pragma once

#include "touch/painter.hpp"

#include "alabaster_screen/ui/profile.hpp"

namespace alabaster_screen::ui {

/**
 * Landscape colour touchscreens from 800x480 up, in Alabaster's dark theme.
 *
 * docs/design/touch-landscape.html is the specification: at 800x480 this
 * profile reproduces its coordinates. Larger screens keep every size and give
 * the extra room to the cards. Change the mockup first, then this file.
 *
 * Only Home and Heat exist so far. Controls that lead to the other pages are
 * drawn disabled.
 */
class TouchLandscapeProfile final : public Profile {
public:
    static constexpr int kMinWidth = 800;
    static constexpr int kMinHeight = 480;

    static int fit(const DisplayInfo& display);
    static std::unique_ptr<Profile> create();

    void attach(lv_obj_t* screen, const Strings& strings, ActionHandler on_action) override;
    void show(const ScreenView& view) override;

    /** The thumbnail at the size a card shows it, kept until the picture or the size changes. */
    struct Picture {
        Thumbnail color;
        Thumbnail grey;
        lv_image_dsc_t color_image{};
        lv_image_dsc_t grey_image{};
    };

private:
    const Picture* picture(const Thumbnail* source, int width, int height);

    lv_obj_t* screen_ = nullptr;
    const Strings* strings_ = nullptr;
    std::unique_ptr<Painter> painter_;

    std::unique_ptr<Picture> picture_;
    std::unique_ptr<Picture> retired_;
    std::vector<std::uint8_t> picture_source_;
    int picture_width_ = 0;
    int picture_height_ = 0;
};

} // namespace alabaster_screen::ui
