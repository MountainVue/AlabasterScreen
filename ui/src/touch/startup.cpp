#include "profiles/touch_landscape.hpp"
#include "touch/startup_logo.hpp"

#include <algorithm>
#include <cmath>

namespace alabaster_screen::ui {
namespace {

constexpr int kWidth = 168;
constexpr int kHeight = 162;
constexpr int kGap = 30;
constexpr int kDuration = 2240;

const lv_image_dsc_t kMark = [] {
    lv_image_dsc_t image{};
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_RAW_ALPHA;
    image.header.w = kWidth;
    image.header.h = kHeight;
    image.data = kStartupLogo;
    image.data_size = sizeof(kStartupLogo);
    return image;
}();

lv_obj_t* clip(lv_obj_t* parent) {
    auto* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

void word(lv_obj_t* parent, const char* text, int x, Color color) {
    auto* label = lv_label_create(parent);
    lv_label_set_text_static(label, text);
    lv_obj_set_style_text_font(label, kHero.font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, x, 0);
}

double ease(int ms, int start, int end) {
    const double t = std::clamp(double(ms - start) / (end - start), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

void frame(void* target, int32_t ms) {
    auto* overlay = static_cast<lv_obj_t*>(target);
    auto* mark = lv_obj_get_child(overlay, 0);
    auto* name = lv_obj_get_child(overlay, 1);
    static const int width = kHero.width("AlabasterScreen");
    const int height = std::lround(kHeight * ease(ms, 0, 600));
    const double reveal = ease(ms, 720, 1480);
    const int shift = std::lround((width + kGap) * reveal / 2);

    // The lower edge stays fixed while the printer builds. Move the whole
    // mark left by half the space needed for the name and its gap.
    lv_obj_set_size(mark, kWidth, height);
    lv_obj_align(mark, LV_ALIGN_CENTER, -shift, (kHeight - height) / 2);
    const int visible = std::lround(width * reveal);
    const int gap = std::lround(kGap * std::min(1.0, 5 * reveal));
    lv_obj_set_size(name, visible, kHeight);
    lv_obj_align(name, LV_ALIGN_CENTER, kWidth / 2 + gap - shift + visible / 2, 0);
    if (ms > 2040) lv_obj_set_style_opa(overlay, std::lround(255 * (1 - ease(ms, 2040, kDuration))), 0);
}

} // namespace

TouchLandscapeProfile::~TouchLandscapeProfile() {
    if (startup_) lv_obj_delete(startup_);
}

void TouchLandscapeProfile::show_startup() {
    if (startup_) return;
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
    lv_image_set_src(image, &kMark);
    lv_obj_align(image, LV_ALIGN_BOTTOM_MID, 0, 0);
    auto* name = clip(startup_);
    word(name, "Alabaster", 0, kWhite);
    word(name, "Screen", kHero.width("Alabaster"), kSkyBlue);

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
