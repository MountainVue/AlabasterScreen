#pragma once

#include <cstdint>

/** Alabaster's dark theme: `src/themes/palette.css` and the dark block of `packs/alabaster.css`. */
namespace alabaster_screen::ui::theme {

using Color = std::uint32_t; // 0xRRGGBB

/** CSS `color-mix(in srgb, a percent%, b)`. */
constexpr Color mix(Color a, int percent, Color b) {
    Color result = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const Color ca = (a >> shift) & 0xFF, cb = (b >> shift) & 0xFF;
        result |= ((ca * static_cast<Color>(percent) + cb * static_cast<Color>(100 - percent) + 50) / 100) << shift;
    }
    return result;
}

constexpr std::uint8_t opacity(int percent) { return static_cast<std::uint8_t>((percent * 255 + 50) / 100); }

inline constexpr Color kBlack = 0x000000;
inline constexpr Color kWhite = 0xFFFFFF;
inline constexpr Color kOrange = 0xE69F00;
inline constexpr Color kSkyBlue = 0x56B4E9;
inline constexpr Color kGreen = 0x009E73;
inline constexpr Color kBlue = 0x0072B2;
inline constexpr Color kVermillion = 0xD55E00;
inline constexpr Color kPurple = 0xCC79A7;
inline constexpr Color kYellow = 0xF0E442;

inline constexpr Color kSurfaceCanvas = mix(kBlack, 94, kBlue);
inline constexpr Color kSurfaceRaised = mix(kBlack, 88, kSkyBlue);
inline constexpr Color kSurfaceSoft = mix(kBlack, 84, kWhite);
inline constexpr Color kActionPrimary = kSkyBlue;
inline constexpr Color kActionOnPrimary = kBlack;
inline constexpr Color kDangerText = mix(kVermillion, 60, kWhite);
inline constexpr Color kDangerBorder = mix(kVermillion, 90, kWhite);
inline constexpr Color kDangerStrong = mix(kVermillion, 88, kBlack);
inline constexpr Color kCautionText = mix(kOrange, 95, kWhite);

inline constexpr std::uint8_t kMutedText = opacity(66);
inline constexpr std::uint8_t kSubtleBorder = opacity(16);
inline constexpr int kPressedVeil = 11; // percent white laid over a pressed control

} // namespace alabaster_screen::ui::theme
