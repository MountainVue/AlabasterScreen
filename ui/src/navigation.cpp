#include "alabaster_screen/ui/navigation.hpp"

#include "alabaster_screen/network.hpp"

namespace alabaster_screen::ui {

namespace {
constexpr std::size_t kMaxDigits = 3;
constexpr std::size_t kMaxNameBytes = 16;
constexpr std::size_t kMaxGcode = 200;

void go(Navigation& navigation, Page page) {
    open_page(navigation, page);
    navigation.overlay = Overlay::None;
    navigation.keypad.reset();
    navigation.preset_name.reset();
    navigation.typing.reset();
}

/** The keyboard has letters of two bytes. */
void drop_last_letter(std::string& text) {
    while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) text.pop_back();
    if (!text.empty()) text.pop_back();
}

} // namespace

bool works_without_klipper(Page page) { return page == Page::Power || page == Page::Network; }

Page parent(Page page) {
    switch (page) {
    case Page::Tune: return Page::Home;
    case Page::GraphFullscreen: return Page::Heat;
    case Page::Spools: return Page::Filament;
    case Page::FileDetails:
    case Page::Folders: return Page::Files;
    case Page::Files:
    case Page::Outputs:
    case Page::Macros:
    case Page::Settings:
    case Page::ZOffset:
    case Page::Updates:
    case Page::System:
    case Page::Power:
    case Page::Console:
    case Page::Network:
    case Page::BedScrews:
    case Page::InputShaper:
    case Page::Limits:
    case Page::Notices:
    case Page::History:
    case Page::Camera: return Page::More;
    case Page::BedScrewsPaper: return Page::BedScrews;
    case Page::ShaperAxis: return Page::InputShaper;
    case Page::NoticeDetails: return Page::Notices;
    case Page::PastPrint: return Page::History;
    case Page::MeshProfiles:
    case Page::MeshFullscreen: return Page::BedMesh;
    default: return page;
    }
}

void open_page(Navigation& navigation, Page page) {
    const bool in_side_bar = parent(page) == page && page != Page::Clock;
    if (in_side_bar) {
        navigation.history.clear();
    } else if (page != navigation.page) {
        navigation.history.push_back(navigation.page);
    }
    navigation.page = page;
}

void go_back(Navigation& navigation) {
    if (navigation.history.empty()) {
        navigation.page = parent(navigation.page);
        return;
    }
    navigation.page = navigation.history.back();
    navigation.history.pop_back();
}

Targets targets_of(const Command& command, const std::vector<Preset>& presets) {
    const auto place = static_cast<std::size_t>(command.argument);
    switch (command.action) {
    case Action::Preset:
        if (place >= presets.size()) return {};
        return {presets[place].extruder, presets[place].bed};
    case Action::Cooldown: return {0, 0};
    case Action::SetExtruderTarget: return {command.argument, std::nullopt};
    case Action::SetBedTarget: return {std::nullopt, command.argument};
    default: return {};
    }
}

Page page_under_clock(const Navigation& navigation) {
    if (navigation.page != Page::Clock) return navigation.page;
    return navigation.history.empty() ? Page::Home : navigation.history.back();
}

bool navigate(Navigation& navigation, Action action, int argument) {
    switch (action) {
    case Action::ShowPage:
        go(navigation, static_cast<Page>(argument));
        return true;
    case Action::Cancel: navigation.overlay = Overlay::ConfirmCancel; return true;
    case Action::PrintAgain: navigation.overlay = Overlay::ConfirmStart; return true;
    case Action::RepeatPastPrint: navigation.overlay = Overlay::ConfirmRepeatPastPrint; return true;
    case Action::RemovePastPrint: navigation.overlay = Overlay::ConfirmRemovePastPrint; return true;
    case Action::ConfirmRemovePastPrint:
    case Action::ConfirmDeleteFile:
        navigation.overlay = Overlay::None;
        go_back(navigation);
        return false;
    case Action::DismissNotice:
    case Action::ChooseSpool:
    case Action::LoadMesh: go_back(navigation); return false;
    case Action::OpenShaperAxis:
        navigation.choices.shaper_axis = static_cast<std::size_t>(argument);
        go(navigation, Page::ShaperAxis);
        return true;
    case Action::ChooseShaperStep: navigation.choices.shaper_step = static_cast<std::size_t>(argument); return true;
    case Action::AskMeasureShaper:
        navigation.choices.measure_axes = static_cast<ShaperAxes>(argument);
        navigation.overlay = Overlay::ConfirmMeasureShaper;
        return true;
    case Action::EmergencyStop:
        if (navigation.page == Page::Clock) go_back(navigation);
        navigation.overlay = Overlay::ConfirmEmergencyStop;
        return true;
    case Action::OpenClock:
        navigation.overlay = Overlay::None;
        open_page(navigation, Page::Clock);
        return true;
    case Action::CloseClock: go_back(navigation); return true;
    case Action::Back:
        if (navigation.overlay != Overlay::None) {
            navigation.overlay = Overlay::None;
        } else if (navigation.keypad) {
            navigation.keypad.reset();
        } else if (navigation.preset_name) {
            navigation.preset_name.reset();
        } else if (navigation.typing) {
            navigation.typing.reset();
        } else {
            go_back(navigation);
        }
        return true;
    case Action::EditTarget:
        navigation.keypad = Keypad{static_cast<HeaterId>(argument), {}, {}};
        return true;
    case Action::OpenLanguages: navigation.overlay = Overlay::Languages; return true;
    case Action::OpenHomeViews: navigation.overlay = Overlay::HomeViews; return true;
    case Action::EditPreset:
        navigation.keypad = Keypad{static_cast<HeaterId>(argument % 2), {}, static_cast<std::size_t>(argument / 2)};
        return true;
    case Action::AddPreset: navigation.preset_name.emplace(); return true;
    case Action::TypeKey:
        if (navigation.preset_name) {
            const std::string key = kNameKeys.at(static_cast<std::size_t>(argument));
            const bool leading_space = key == " " && navigation.preset_name->empty();
            if (!leading_space && navigation.preset_name->size() + key.size() <= kMaxNameBytes) {
                *navigation.preset_name += key;
            }
        }
        return true;
    case Action::DeleteKey:
        if (navigation.preset_name) drop_last_letter(*navigation.preset_name);
        return true;
    case Action::DeletePreset:
        navigation.choices.preset = static_cast<std::size_t>(argument);
        navigation.overlay = Overlay::ConfirmDeletePreset;
        return true;
    case Action::OpenPresets: navigation.overlay = Overlay::Presets; return true;
    case Action::Preset: navigation.overlay = Overlay::None; return false;
    case Action::Digit:
        if (navigation.keypad) {
            std::string& digits = navigation.keypad->digits;
            if (digits == "0") digits.clear();
            if (digits.size() < kMaxDigits) digits += static_cast<char>('0' + argument);
        }
        return true;
    case Action::DeleteDigit:
        if (navigation.keypad && !navigation.keypad->digits.empty()) navigation.keypad->digits.pop_back();
        return true;
    case Action::SetExtruderTarget:
    case Action::SetBedTarget: navigation.keypad.reset(); return false;
    case Action::ConfirmStart:
    case Action::ConfirmRepeatPastPrint:
    case Action::ConfirmCancel:
    case Action::PrintFile:
    case Action::ConfirmEmergencyStop: go(navigation, Page::Home); return false;
    case Action::ChooseJogStep: navigation.choices.jog_step = static_cast<std::size_t>(argument); return true;
    case Action::ChoosePaperStep: navigation.choices.paper_step = static_cast<std::size_t>(argument); return true;
    case Action::ChooseExtrudeLength:
        navigation.choices.extrude_length = static_cast<std::size_t>(argument);
        return true;
    case Action::ChangeFileOrder:
        navigation.choices.file_order =
            navigation.choices.file_order == FileOrder::Newest ? FileOrder::Name : FileOrder::Newest;
        navigation.choices.file_rows = kFileRows;
        return true;
    case Action::ShowMoreFiles: navigation.choices.file_rows += kFileRows; return true;
    case Action::DeleteFile: navigation.overlay = Overlay::ConfirmDeleteFile; return true;
    case Action::AskRestart:
        navigation.choices.restart = static_cast<Restart>(argument);
        navigation.overlay = Overlay::ConfirmRestart;
        return true;
    case Action::TypeGcode: navigation.typing.emplace(); return true;
    case Action::TypeCharacter:
        if (navigation.typing) {
            Typing& typing = *navigation.typing;
            const bool password = typing.purpose == Typing::Purpose::WifiPassword;
            if (typing.text.size() < (password ? kLongestWifiPassword : kMaxGcode)) {
                typing.text += static_cast<char>(argument);
            }
            typing.refused = false;
        }
        return true;
    case Action::DeleteCharacter:
        if (navigation.typing && !navigation.typing->text.empty()) {
            navigation.typing->text.pop_back();
            navigation.typing->refused = false;
        }
        return true;
    case Action::ChooseKeys:
        if (navigation.typing) navigation.typing->keys = static_cast<KeySet>(argument);
        return true;
    case Action::ShowNewest: ++navigation.choices.newest; return true;
    case Action::ForgetNetwork:
    case Action::ConfirmPowerOff:
    case Action::ConfirmTargets:
    case Action::ConfirmMeasureShaper:
    case Action::ConfirmRestart:
    case Action::ConfirmUpdate:
    case Action::ConfirmRunMacro: navigation.overlay = Overlay::None; return false;
    default: return false;
    }
}

} // namespace alabaster_screen::ui
