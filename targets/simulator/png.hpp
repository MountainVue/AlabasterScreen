#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace alabaster_screen::simulator {

/**
 * Writes 8-bit RGB pixels as a PNG. Uncompressed, so it needs no zlib: the
 * simulator's frames are small and only ever looked at.
 */
bool write_png(const std::string& path, int width, int height, const std::vector<std::uint8_t>& rgb);

} // namespace alabaster_screen::simulator
