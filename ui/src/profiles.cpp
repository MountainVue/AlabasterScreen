#include "alabaster_screen/ui/profile.hpp"

#include "profiles/epaper_strip.hpp"
#include "profiles/touch_landscape.hpp"

namespace alabaster_screen::ui {

const std::vector<ProfileInfo>& profiles() {
    static const std::vector<ProfileInfo> registry = {
        {"epaper-strip", "small landscape black-and-white e-paper, 200-420 x 96-180", &EpaperStripProfile::fit,
         &EpaperStripProfile::create},
        {"touch-landscape", "landscape colour touchscreen, 800x480 and up", &TouchLandscapeProfile::fit,
         &TouchLandscapeProfile::create},
    };
    return registry;
}

ProfileChoice choose_profile(const DisplayInfo& display, std::string_view requested) {
    const std::string size = std::to_string(display.width) + "x" + std::to_string(display.height);

    if (!requested.empty() && requested != "auto") {
        for (const auto& profile : profiles()) {
            if (requested == profile.id) {
                return {&profile, "selected in the config"};
            }
        }
        return {nullptr, "no profile named " + std::string(requested)};
    }

    const ProfileInfo* best = nullptr;
    int best_fit = 0;
    for (const auto& profile : profiles()) {
        const int fit = profile.fit(display);
        if (fit > best_fit) {
            best = &profile;
            best_fit = fit;
        }
    }
    if (best == nullptr) {
        return {nullptr, "no profile fits a " + size + " display"};
    }
    return {best, "detected " + size};
}

} // namespace alabaster_screen::ui
