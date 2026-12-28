#include "touch/screen.hpp"

#include <array>
#include <string_view>

namespace alabaster_screen::ui {

namespace {

using KeyRows = std::array<std::string_view, 4>;

/** Between them, with `=`, `-`, `.` and the space bar, every printable ASCII character. */
KeyRows key_rows(KeySet keys) {
    switch (keys) {
    case KeySet::Lower: return {"1234567890", "qwertyuiop", "asdfghjkl_", "zxcvbnm"};
    case KeySet::Upper: return {"1234567890", "QWERTYUIOP", "ASDFGHJKL_", "ZXCVBNM"};
    case KeySet::Symbols: break;
    }
    return {"1234567890", "!\"#$%&'()*", "+,/:;<>?@\\", "[]^`{|}~"};
}

} // namespace

void Screen::keyboard(const Typing& typing) {
    constexpr int kFieldHeight = 52;
    constexpr int kBetween = 8;
    const bool password = typing.purpose == Typing::Purpose::WifiPassword;
    const std::string& text = typing.text;
    const Rect area = subpage(password ? format(t_(Text::PasswordFor), {{"name", view_.choices.network}})
                                       : std::string(t_(Text::SendGcode)));

    const Rect field{area.x, area.y, area.w, kFieldHeight};
    const int middle = field.y + field.h / 2;
    Painter::BoxStyle style{kSurfaceRaised, LV_OPA_COVER, kWhite, kSubtleBorder, 1, 8};
    if (typing.refused) {
        style.border = kCautionText;
        style.border_opacity = LV_OPA_COVER;
    }
    p_.box(field, style);
    const bool too_short = password && text.size() < kShortestWifiPassword;
    std::string note;
    if (typing.refused) note = t_(Text::WrongPassword);
    else if (too_short && !text.empty()) note = t_(Text::PasswordTooShort);
    const Face& note_face = typing.refused ? kTitle : kBody;
    const int note_width =
        note.empty() ? 0
                     : kGap + p_.text(field.right() - kInset, middle, note, note_face,
                                      {typing.refused ? kCautionText : kWhite,
                                       typing.refused ? std::uint8_t{LV_OPA_COVER} : kMutedText, Align::Right});
    if (text.empty()) {
        p_.box({field.x + kInset, middle - 13, 2, 26}, {kActionPrimary});
        p_.text(field.x + kInset + 8, middle, password ? t_(Text::Password) : "G-code", kTitle, muted());
    } else {
        // The end is what is being typed, so that is what stays in sight.
        const int room = field.w - 2 * kInset - note_width - 6;
        std::string shown = text;
        while (kValue.width(shown) > room) shown.erase(0, 1);
        const int width = p_.text(field.x + kInset, middle, shown, kValue);
        p_.box({field.x + kInset + width + 2, middle - 13, 2, 26}, {kActionPrimary});
    }

    const int keys_y = field.bottom() + kGap;
    const double step = (area.bottom() + kBetween - keys_y) / 5.0;
    const auto row = [&](int place, const std::vector<double>& shares) {
        const int top = keys_y + round(step * place);
        return cells(area.x, top, area.w, keys_y + round(step * (place + 1)) - kBetween - top, shares);
    };
    const auto key = [&](const Rect& r, char c) {
        button(r, {std::string(1, c), {Action::TypeCharacter, c}, nullptr, ButtonKind::Neutral, true, &kHeading});
    };
    const auto choose = [&](const Rect& r, const std::string& label, KeySet keys, const lv_image_dsc_t* icon,
                            ButtonKind kind) {
        button(r, {label, {Action::ChooseKeys, static_cast<int>(keys)}, icon, kind});
    };

    const KeyRows rows = key_rows(typing.keys);
    for (int i = 0; i < 3; ++i) {
        const std::string_view characters = rows[static_cast<std::size_t>(i)];
        const std::vector<Rect> places = row(i, std::vector<double>(characters.size(), 1.0));
        for (std::size_t j = 0; j < characters.size(); ++j) key(places[j], characters[j]);
    }

    const bool symbols = typing.keys == KeySet::Symbols;
    std::vector<double> shares(rows[3].size(), 1.0);
    if (!symbols) shares.insert(shares.begin(), 1.7);
    shares.push_back(symbols ? 2.0 : 1.5);
    const std::vector<Rect> fourth = row(3, shares);
    if (!symbols) {
        const bool upper = typing.keys == KeySet::Upper;
        choose(fourth.front(), t_(Text::Shift), upper ? KeySet::Lower : KeySet::Upper, &icon_up_24,
               upper ? ButtonKind::Primary : ButtonKind::Neutral);
    }
    for (std::size_t j = 0; j < rows[3].size(); ++j) key(fourth[j + (symbols ? 0 : 1)], rows[3][j]);
    button(fourth.back(), {t_(Text::DeleteDigit), {Action::DeleteCharacter}, nullptr, ButtonKind::Neutral, !text.empty()});

    const std::vector<Rect> last = row(4, {1.6, 1, 3.4, 1, 1, 2.2});
    const KeySet letters = password ? KeySet::Lower : KeySet::Upper;
    choose(last[0], symbols ? "ABC" : "#+?", symbols ? letters : KeySet::Symbols, nullptr, ButtonKind::Neutral);
    key(last[1], '=');
    button(last[2], {t_(Text::SpaceKey), {Action::TypeCharacter, ' '}});
    key(last[3], '-');
    key(last[4], '.');
    if (password) {
        button(last[5], {t_(Text::Connect), {Action::JoinNetwork}, nullptr, ButtonKind::Primary,
                         !too_short && !typing.refused});
    } else {
        const bool blank = text.find_first_not_of(' ') == std::string::npos;
        button(last[5], {t_(Text::Send), {Action::SendGcode}, nullptr, ButtonKind::Primary, can_send() && !blank});
    }
}

} // namespace alabaster_screen::ui
