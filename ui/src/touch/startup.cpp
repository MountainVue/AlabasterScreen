#include "profiles/touch_landscape.hpp"
#include "touch/startup_logo.hpp"

#include <algorithm>
#include <cmath>

namespace alabaster_screen::ui {
namespace {

// In layout units, like all sizes here.
constexpr int kWidth = 168;
constexpr int kHeight = 162;
constexpr int kGap = 30;
constexpr int kDuration = 2240;

lv_obj_t* clip(lv_obj_t* parent) {
    auto* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

/** The image reads `mask` for as long as it lives. */
void word(lv_obj_t* parent, Mask& mask, const char* text, double x, Color color, double factor) {
    const std::vector<TextLine> line{{text, x * factor, 0}};
    mask = draw_text(line, kHero, factor);
    auto* image = lv_image_create(parent);
    lv_image_set_src(image, &mask.image);
    lv_obj_set_style_image_recolor(image, lv_color_hex(color), 0);
    lv_obj_set_style_image_recolor_opa(image, LV_OPA_COVER, 0);
    lv_obj_align(image, LV_ALIGN_LEFT_MID, text_area(line, kHero, factor).x1, 0);
}

double ease(int ms, int start, int end) {
    const double t = std::clamp(double(ms - start) / (end - start), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

void frame(void* target, int32_t ms) {
    auto* overlay = static_cast<lv_obj_t*>(target);
    auto* mark = lv_obj_get_child(overlay, 0);
    auto* name = lv_obj_get_child(overlay, 1);
    const double factor = scale_of(overlay).factor();
    const auto px = [&](double units) { return static_cast<int>(std::lround(units * factor)); };
    static const int width = kHero.width("AlabasterScreen");
    const double height = kHeight * ease(ms, 0, 600);
    const double reveal = ease(ms, 720, 1480);
    const double shift = (width + kGap) * reveal / 2;

    // The lower edge stays fixed while the printer builds. Move the whole
    // mark left by half the space needed for the name and its gap.
    lv_obj_set_size(mark, px(kWidth), px(height));
    lv_obj_align(mark, LV_ALIGN_CENTER, px(-shift), px((kHeight - height) / 2));
    const double visible = width * reveal;
    const double gap = kGap * std::min(1.0, 5 * reveal);
    lv_obj_set_size(name, px(visible), px(kHeight));
    lv_obj_align(name, LV_ALIGN_CENTER, px(kWidth / 2.0 + gap - shift + visible / 2), 0);
    if (ms > 2040) lv_obj_set_style_opa(overlay, std::lround(255 * (1 - ease(ms, 2040, kDuration))), 0);
}

} // namespace

TouchLandscapeProfile::~TouchLandscapeProfile() {
    if (startup_) lv_obj_delete(startup_);
}

void TouchLandscapeProfile::show_startup() {
    if (startup_) return;
    const double factor = scale_of(screen_).factor();
    startup_logo_.color = Thumbnail::decode_png(kStartupLogo, sizeof kStartupLogo)
                              .scaled(static_cast<int>(std::lround(kWidth * factor)), static_cast<int>(std::lround(kHeight * factor)));
    startup_logo_.color_image = describe(startup_logo_.color);
    // Keep the live screen updating underneath. A tap dismisses the logo
    // without operating the control behind it.
    startup_ = clip(lv_display_get_layer_top(lv_obj_get_display(screen_)));
    lv_obj_null_on_delete(&startup_);
    lv_obj_set_size(startup_, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(startup_, lv_color_hex(kSurfaceCanvas), 0);
    lv_obj_set_style_bg_opa(startup_, LV_OPA_COVER, 0);
    lv_obj_add_flag(startup_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(startup_, [](lv_event_t* e) { lv_obj_delete(lv_event_get_target_obj(e)); },
                        LV_EVENT_CLICKED, nullptr);

    auto* image = lv_image_create(clip(startup_));
    lv_image_set_src(image, &startup_logo_.color_image);
    lv_obj_align(image, LV_ALIGN_BOTTOM_MID, 0, 0);
    auto* name = clip(startup_);
    word(name, startup_name_[0], "Alabaster", 0, kWhite, factor);
    word(name, startup_name_[1], "Screen", kHero.width("Alabaster"), kSkyBlue, factor);

    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, startup_);
    lv_anim_set_values(&anim, 0, kDuration);
    lv_anim_set_duration(&anim, kDuration);
    lv_anim_set_exec_cb(&anim, frame);
    lv_anim_set_completed_cb(&anim, [](lv_anim_t* a) { lv_obj_delete(static_cast<lv_obj_t*>(a->var)); });
    lv_anim_start(&anim);
}

} // namespace alabaster_screen::ui
