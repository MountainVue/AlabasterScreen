#pragma once

#include "alabaster_screen/config.hpp"
#include "alabaster_screen/files.hpp"
#include "alabaster_screen/host.hpp"
#include "alabaster_screen/input_shaper.hpp"
#include "alabaster_screen/printer_state.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace alabaster_screen::ui {

enum class Action {
    Pause,
    Resume,
    Cancel,
    ConfirmCancel,
    PrintAgain,
    ConfirmStart,
    /** Takes the result of the last print off Home. */
    CloseResult,
    Back,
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
    ConfirmTargets,

    /** Argument: 2 x `Axis`, plus 1 to move forward. */
    Jog,
    /** Argument: a place in `kJogSteps`. */
    ChooseJogStep,
    /** Argument: a `HomeAxes`. */
    HomeAxes,
    MotorsOff,

    LoadFilament,
    UnloadFilament,
    Extrude,
    Retract,
    /** Argument: a place in `kExtrudeLengths`. */
    ChooseExtrudeLength,
    /** Argument: a place in the list of spools, or -1 for none. */
    ChooseSpool,

    /** Argument: 2 x `Dial`, plus 1 to turn it up. */
    TurnDial,
    KeepZOffset,
    /** Argument: 2 x the place in `PrinterState::outputs`, plus 1 to turn it up. */
    TurnOutput,
    /** Argument: a place in `PrinterState::outputs`. */
    ToggleOutput,

    /** Argument: a place in `sorted_files`. */
    OpenFile,
    /** Argument: a place in `Session::recent_files`. */
    OpenRecentFile,
    /** Argument: a place in `Folder::folders`, or -1 for the one above. */
    OpenFolder,
    ChangeFileOrder,
    ShowMoreFiles,
    PrintFile,
    DeleteFile,
    ConfirmDeleteFile,

    /** Argument: a place in `PrinterState::macros`. */
    RunMacro,
    ConfirmRunMacro,

    CalibrateMesh,
    /** Argument: a place in `BedMesh::profiles`, or -1 to use none. */
    LoadMesh,
    /** Argument: 1 for the 3D view, 0 for the flat one. */
    ChooseMeshView,

    StartZCalibration,
    /** Argument: 1 towards the bed, 0 away from it. */
    MovePaperTest,
    /** Argument: a place in `kPaperSteps`. */
    ChoosePaperStep,
    AcceptZ,
    AbortZ,
    SaveConfig,

    MeasureScrews,
    StartScrews,
    /** The screw was right as it was. */
    AcceptScrew,
    /** The screw was turned. */
    AdjustedScrew,
    AbortScrews,

    /** Argument: 0 for X, 1 for Y. */
    OpenShaperAxis,
    /** Argument: a `ShaperAxes`. */
    AskMeasureShaper,
    ConfirmMeasureShaper,
    /** Argument: a place in `kShaperTypes`. */
    ChooseShaper,
    /** Argument: 1 to turn it up. */
    TurnShaperFrequency,
    /** Argument: a place in `kShaperSteps`. */
    ChooseShaperStep,

    /** Argument: 2 x `Limit`, plus 1 to turn it up. */
    TurnLimit,
    /** Back to what `printer.cfg` says. */
    ResetLimits,

    /** Argument: a place in `Session::notices`. */
    OpenNotice,
    DismissNotice,

    /** Argument: a place in `PrintHistory::prints`. */
    OpenPastPrint,
    ShowMoreHistory,
    RepeatPastPrint,
    ConfirmRepeatPastPrint,
    RemovePastPrint,
    ConfirmRemovePastPrint,

    /** Opens the list of languages under its button. */
    OpenLanguages,
    /** Argument: a place in `languages()`. */
    ChooseLanguage,
    /** Argument: a place in `kRotations`. */
    ChooseRotation,
    ToggleStartupAnimation,
    /** Opens the list of what Home can show between prints. */
    OpenHomeViews,
    /** Argument: a `HomeView`. */
    ChooseHomeView,
    /** Argument: a place in `quick_controls`. */
    ToggleQuickControl,
    /** Argument: a place in `kClockMinutes`. */
    ChooseClockMinutes,
    /** Argument: a place in `kUpdateCheckDays`. */
    ChooseUpdateCheckDays,
    /** Argument: a place in `kUpdateInstallMinutes`. */
    ChooseUpdateInstallMinutes,
    /** Keeps what is being typed, but not an open question. */
    OpenClock,
    CloseClock,
    ToggleInvertZ,
    ToggleConfirmTemperature,
    /** Opens the keypad. Argument: 2 x the place of the preset, plus its `HeaterId`. */
    EditPreset,
    /** Argument: degrees, or -1 to leave the heater alone. */
    SetPresetTarget,
    /** Opens the keyboard for the name of a new preset. */
    AddPreset,
    /** Argument: a place in `kNameKeys`. */
    TypeKey,
    DeleteKey,
    /** Adds the preset with the typed name and opens the keypad for its temperatures. */
    SavePreset,
    /** Argument: the place of the preset. */
    DeletePreset,
    ConfirmDeletePreset,
    /** Opens the list of the presets that have no button of their own. */
    OpenPresets,
    /** Argument: a place in `kGraphMinutes`. */
    ChooseGraphMinutes,
    /** Argument: a place in `kGraphMaximums`. */
    ChooseGraphMaximum,
    ToggleGraphPower,
    /** Argument: a place in `temperature_objects`. */
    ToggleGraphLine,

    /** Argument: 1 for MountainVue's sources, 0 for the others. */
    CheckUpdates,
    /** Argument: a place in `Updates::sources`. */
    AskUpdate,
    ConfirmUpdate,

    /** Argument: a `Restart`. */
    AskRestart,
    ConfirmRestart,

    /** Argument: a place in the list of power devices. */
    TogglePower,
    ConfirmPowerOff,

    /** Opens the keyboard for a line of G-code. */
    TypeGcode,
    /** Opens it on a line that was sent before. Argument: its id in the `ConsoleLog`. */
    ReuseGcode,
    SendGcode,
    /** Scrolls the console to its last line. */
    ShowNewest,

    /** Argument: an ASCII character. */
    TypeCharacter,
    DeleteCharacter,
    /** Argument: a `KeySet`. */
    ChooseKeys,

    SearchNetworks,
    /** Argument: a place in `Network::wifi`. */
    ChooseNetwork,
    /** Connects to the chosen network, with the typed password if there is one. */
    JoinNetwork,
    ForgetNetwork,
};

/** Something a tap asks for. */
struct Command {
    Action action;
    int argument = 0;
    bool operator==(const Command& o) const { return action == o.action && argument == o.argument; }
};

enum class Overlay { None, ConfirmCancel, ConfirmStart, ConfirmRepeatPastPrint, ConfirmRemovePastPrint, ConfirmMeasureShaper, ConfirmEmergencyStop, ConfirmDeleteFile, ConfirmRunMacro, ConfirmDeletePreset, ConfirmUpdate, ConfirmRestart, ConfirmPowerOff, ConfirmTargets, ConfirmJoin, SavedNetwork, Languages, HomeViews, Presets };

enum class Page {
    Home,
    Heat,
    Move,
    Filament,
    /** In the side bar only when the printer has a bed mesh. */
    BedMesh,
    More,
    // Below one of the above.
    /** The temperature graph over the whole screen. */
    GraphFullscreen,
    Files,
    Tune,
    Spools,
    FileDetails,
    Folders,
    Outputs,
    Macros,
    Camera,
    MeshProfiles,
    /** The mesh over the whole screen. */
    MeshFullscreen,
    ZOffset,
    Settings,
    Updates,
    System,
    Power,
    Console,
    Network,
    BedScrews,
    /** With paper, on a printer whose Bed screws page measures with the probe. */
    BedScrewsPaper,
    InputShaper,
    ShaperAxis,
    Limits,
    Notices,
    NoticeDetails,
    History,
    PastPrint,
    /** Over the whole screen when nobody has touched it for a while. Opens by itself, never by a tap. */
    Clock,
};

/** These work without Klipper: it may be down for want of power, and the screen may need a network to reach it. */
bool works_without_klipper(Page page);

/** The page it belongs under. A page of the side bar is its own parent. */
Page parent(Page page);

enum class HomeAxes { All, XY, Z };

enum class Dial { Speed, Flow, PartFan, ZOffset };

inline constexpr std::array<double, 5> kJogSteps{0.1, 1, 10, 50, 100};
inline constexpr std::array<double, 5> kPaperSteps{0.01, 0.05, 0.1, 1, 5};
/** Hz. */
inline constexpr std::array<double, 3> kShaperSteps{0.1, 1, 5};
inline constexpr std::array<int, 4> kExtrudeLengths{5, 10, 25, 50};
inline constexpr int kFileRows = 50;
/** Degrees. */
inline constexpr std::array<int, 4> kRotations{0, 90, 180, 270};
/** 0: no clock. */
inline constexpr std::array<int, 5> kClockMinutes{0, 1, 5, 10, 30};
/** 0: only when asked. */
inline constexpr std::array<int, 5> kUpdateCheckDays{0, 1, 3, 7, 30};
inline constexpr std::array<int, 5> kUpdateInstallMinutes{0, 10, 30, 60, 120};

/** The keyboard, row by row; the space bar is the last. */
inline constexpr std::array<const char*, 42> kNameKeys{
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "+", //
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "Å", //
    "A", "S", "D", "F", "G", "H", "J", "K", "L", "Ø", "Æ", //
    "Z", "X", "C", "V", "B", "N", "M", "-", " "};

enum class HeaterId { Extruder, Bed };

/** A target temperature being typed. */
struct Keypad {
    HeaterId heater = HeaterId::Extruder;
    std::string digits;
    /** The place of the preset it is for; none: the heater itself. */
    std::optional<std::size_t> preset;
    /** The preset is being added, so the bed follows the hotend. */
    bool adding = false;
};

enum class KeySet { Lower, Upper, Symbols };

/** A line being typed on the keyboard with every printable ASCII character. */
struct Typing {
    enum class Purpose { Gcode, WifiPassword };
    Purpose purpose = Purpose::Gcode;
    std::string text;
    KeySet keys = KeySet::Upper;
    /** The network refused this password. */
    bool refused = false;
};

/** What the user picked on the pages, kept while they move between them. */
struct Choices {
    std::size_t jog_step = 2;
    std::size_t extrude_length = 2;
    std::size_t paper_step = 3;
    FileOrder file_order = FileOrder::Newest;
    int file_rows = kFileRows;
    /** The path of the file whose details are open. */
    std::string file;
    /** They were opened from Home, not from Files. */
    bool file_from_home = false;
    /** The macro a dialog asks about. */
    std::string macro;
    /** The place of the preset a dialog asks about. */
    std::size_t preset = 0;
    /** The update source a dialog asks about. */
    std::string update;
    /** What a dialog asks to restart. */
    Restart restart = Restart::Klipper;
    /** The power device a dialog asks about. */
    std::string power_device;
    /** The tap whose new targets a dialog asks about. */
    Command heating{Action::Cooldown};
    /** The Wi-Fi network a dialog or the keyboard is about. */
    std::string network;
    /** The axis whose shaper is open: 0 for X, 1 for Y. */
    std::size_t shaper_axis = 0;
    std::size_t shaper_step = 1;
    /** What a dialog asks to measure. */
    ShaperAxes measure_axes = ShaperAxes::Both;
    /** The id of the notice that is open. */
    std::string notice;
    /** The id of the past print that is open. */
    std::string past_print;
    /** Goes up when the console is to show its last line. */
    int newest = 0;
};

/** What the user is looking at, as opposed to what the printer is doing. */
struct Navigation {
    Page page = Page::Home;
    /** The pages Back leads to, the nearest one last. Starts over at a page of the side bar. */
    std::vector<Page> history;
    Overlay overlay = Overlay::None;
    std::optional<Keypad> keypad;
    /** The name being typed for a new preset. */
    std::optional<std::string> preset_name;
    std::optional<Typing> typing;
    Choices choices;
};

/** The targets a tap on a preset, Cooldown or the keypad's Set asks for. */
Targets targets_of(const Command& command, const std::vector<Preset>& presets);

/** Shows a page that Back leaves for the one shown now. */
void open_page(Navigation& navigation, Page page);

/** Shows the page the user came from, or the parent when there is none. */
void go_back(Navigation& navigation);

/** The page that is open, also while the clock covers it. */
Page page_under_clock(const Navigation& navigation);

/**
 * Moves around the screen in answer to an action. Returns true when that was
 * all the action asked for, false when it is also a command for the printer.
 */
bool navigate(Navigation& navigation, Action action, int argument);

} // namespace alabaster_screen::ui
