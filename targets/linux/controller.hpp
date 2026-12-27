#pragma once

#include "alabaster_screen/config.hpp"
#include "alabaster_screen/session.hpp"
#include "alabaster_screen/text.hpp"
#include "alabaster_screen/ui/profile.hpp"

#include <ctime>
#include <functional>
#include <future>
#include <optional>
#include <string>

namespace alabaster_screen::app {

/**
 * Joins the session, the navigation and the profile: turns what the printer
 * reports into a ScreenView, and taps into navigation or commands.
 */
class Controller {
public:
    /** Starts fetching a file from the `gcodes` folder. */
    using Fetch = std::function<std::future<std::optional<std::string>>(const std::string& path)>;

    Controller(Session& session, const PrinterEntry& printer, std::vector<Preset> presets, const Strings& strings,
               ui::Profile& profile, Fetch fetch);

    void on_action(ui::Action action, int argument);

    /** Call from the main loop with the current time; redraws when something changed. */
    void tick(std::time_t now);

private:
    void command(ui::Action action, int argument);
    CommandResult track(ui::Action action);
    void drop_stale_dialogs();
    void update_thumbnail();
    std::optional<int> active_preset() const;
    void show(std::time_t now);

    Session& session_;
    PrinterEntry printer_;
    std::vector<Preset> presets_;
    const Strings& strings_;
    ui::Profile& profile_;
    Fetch fetch_;

    ui::Navigation navigation_;
    std::optional<ui::Action> pending_;
    unsigned command_id_ = 0;
    std::string notice_;
    std::time_t notice_until_ = 0;
    std::time_t now_ = 0;
    bool dirty_ = true;

    std::string thumbnail_path_;
    std::future<std::optional<std::string>> thumbnail_download_;
    ui::Thumbnail thumbnail_;
};

} // namespace alabaster_screen::app
