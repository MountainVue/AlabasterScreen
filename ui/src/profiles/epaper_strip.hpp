#pragma once

#include "alabaster_screen/ui/profile.hpp"

namespace alabaster_screen::ui {

/**
 * Small landscape black-and-white e-paper: the 2.13" 250x122 and 212x104, the
 * 2.66" 296x152, the 2.9" 296x128 and their kind. One layout, sized at run
 * time from the panel.
 *
 * The approved mockup ("E-paper display — Pico touch panel proposal.html")
 * draws the 296x128 panel and stays the specification: at that size this
 * profile reproduces its coordinates exactly, and every other size follows
 * the rules on `Layout`. Change the mockup first, then this file.
 *
 * It redraws the whole screen on every show(). The panel driver compares
 * framebuffers and refreshes only what changed, so a rebuild costs nothing on
 * the glass, and the code reads top to bottom like the mockup does.
 */
class EpaperStripProfile final : public Profile {
public:
    static constexpr int kMinWidth = 200;
    static constexpr int kMaxWidth = 420;
    static constexpr int kMinHeight = 96;
    static constexpr int kMaxHeight = 180;

    static int fit(const DisplayInfo& display);
    static std::unique_ptr<Profile> create();

    void attach(lv_obj_t* screen, const Strings& strings, ActionHandler on_action) override;
    void show(const ScreenView& view) override;

private:
    lv_obj_t* screen_ = nullptr;
    const Strings* strings_ = nullptr;
    ActionHandler on_action_;
};

} // namespace alabaster_screen::ui
