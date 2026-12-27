#include "alabaster_screen/ui/navigation.hpp"

namespace alabaster_screen::ui {

namespace {
constexpr std::size_t kMaxDigits = 3;
}

bool navigate(Navigation& navigation, Action action, int argument) {
    switch (action) {
    case Action::ShowPage:
        navigation = {static_cast<Page>(argument), Overlay::None, std::nullopt};
        return true;
    case Action::Cancel: navigation.overlay = Overlay::ConfirmCancel; return true;
    case Action::PrintAgain: navigation.overlay = Overlay::ConfirmStart; return true;
    case Action::EmergencyStop: navigation.overlay = Overlay::ConfirmEmergencyStop; return true;
    case Action::Back:
        if (navigation.overlay != Overlay::None) {
            navigation.overlay = Overlay::None;
        } else {
            navigation.keypad.reset();
        }
        return true;
    case Action::EditTarget:
        navigation = {Page::Heat, Overlay::None, Keypad{static_cast<HeaterId>(argument), {}}};
        return true;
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
    case Action::ConfirmCancel:
    case Action::ConfirmEmergencyStop: navigation = {}; return false;
    default: return false;
    }
}

} // namespace alabaster_screen::ui
