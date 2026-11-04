#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace mfchax {

std::size_t TileAtlasSize(std::uint32_t format, std::uint32_t width, std::uint32_t height);
bool PaintTileLabels(std::span<std::uint8_t> pixels, std::uint32_t format,
                     std::uint32_t width, std::uint32_t height);

} // namespace mfchax
