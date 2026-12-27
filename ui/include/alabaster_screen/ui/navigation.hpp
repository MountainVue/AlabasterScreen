#pragma once

#include <optional>
#include <string>

namespace alabaster_screen::ui {

enum class Action {
    Pause,
    Resume,
    Cancel,
    ConfirmCancel,
    PrintAgain,
    ConfirmStart,
    Back,
    Clear,
    Preset,
    Cooldown,
    FirmwareRestart,
    RestartKlipper,
    EmergencyStop,
    ConfirmEmergencyStop,
    /** Argument: a `Page`. */
    ShowPage,
    /** Opens the keypad. Argument: a `HeaterId`. */
    EditTarget,
    /** Argument: 0-9. */
    Digit,
    DeleteDigit,
    /** Argument: degrees, 0 to turn the heater off. */
    SetExtruderTarget,
    SetBedTarget,
};

enum class Overlay { None, ConfirmCancel, ConfirmStart, ConfirmEmergencyStop };

enum class Page { Home, Heat, Move, Filament, Files, More };

enum class HeaterId { Extruder, Bed };

/** A target temperature being typed. */
struct Keypad {
    HeaterId heater = HeaterId::Extruder;
    std::string digits;
};

/** What the user is looking at, as opposed to what the printer is doing. */
struct Navigation {
    Page page = Page::Home;
    Overlay overlay = Overlay::None;
    std::optional<Keypad> keypad;
};

/**
 * Moves around the screen in answer to an action. Returns true when that was
 * all the action asked for, false when it is also a command for the printer.
 */
bool navigate(Navigation& navigation, Action action, int argument);

} // namespace alabaster_screen::ui
