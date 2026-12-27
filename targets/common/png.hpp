#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace alabaster_screen {

/**
 * Writes 0x00RRGGBB pixels as a PNG. Uncompressed, so it needs no zlib: the
 * frames are small and only ever looked at.
 */
bool write_png(const std::string& path, int width, int height, const std::vector<std::uint32_t>& pixels);

} // namespace alabaster_screen
