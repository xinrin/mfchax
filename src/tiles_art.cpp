#include "tiles_art.h"
#include "tiles_data.h"

#include <algorithm>
#include <array>
#include <limits>
#include <string_view>

namespace mfchax {
namespace {

constexpr std::uint32_t kArgb1555 = 3;
constexpr std::uint32_t kDxt5 = 8;
constexpr std::uint32_t kBgra8888 = 1;
using tile_data::TileMark;

constexpr auto kCrcTable = [] {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < table.size(); ++i) {
        auto crc = i;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0);
        table[i] = crc;
    }
    return table;
}();

std::uint32_t Crc32(std::span<const std::uint8_t> bytes) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (const auto byte : bytes)
        crc = (crc >> 8) ^ kCrcTable[(crc ^ byte) & 255];
    return crc ^ 0xFFFFFFFFu;
}

using Glyph = std::array<std::uint16_t, 5>;
constexpr std::array<std::string_view, 16> kLabels = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "E", "S", "W", "N", "Wh", "G", "R",
};
constexpr std::array<Glyph, kLabels.size()> kGlyphs = {{
    {2, 6, 2, 2, 7}, // 1
    {7, 1, 7, 4, 7}, // 2
    {7, 1, 3, 1, 7}, // 3
    {5, 5, 7, 1, 1}, // 4
    {7, 4, 7, 1, 7}, // 5
    {7, 4, 7, 5, 7}, // 6
    {7, 1, 2, 2, 2}, // 7
    {7, 5, 7, 5, 7}, // 8
    {7, 5, 7, 1, 7}, // 9
    {7, 4, 6, 4, 7}, // E
    {3, 4, 7, 1, 6}, // S
    {0b10001, 0b10001, 0b10101, 0b10101, 0b01010}, // W
    {9, 13, 11, 9, 9}, // N
    {0b100010100, 0b100010100, 0b101010110, 0b101010101, 0b010100101}, // Wh
    {7, 4, 5, 5, 7}, // G
    {6, 5, 6, 5, 5}, // R
}};

template <typename Callback>
void GlyphPixels(const TileMark& mark, Callback paint) {
    const auto label = std::ranges::find(kLabels, mark.label);
    if (label == kLabels.end())
        return;
    const auto& glyph = kGlyphs[label - kLabels.begin()];
    const int scale = mark.scale;
    int columns = 3;
    if (mark.label == "Wh")
        columns = 9;
    else if (mark.label == "W")
        columns = 5;
    else if (mark.label == "N")
        columns = 4;
    const int width = columns * scale;
    const int height = 5 * scale;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!(glyph[y / scale] & (1 << (columns - 1 - x / scale))))
                continue;
            switch (mark.rotation) {
                case 0: paint(mark.x + x, mark.y + y); break;
                case 1: paint(mark.x + height - 1 - y, mark.y + x); break;
                case 2: paint(mark.x + width - 1 - x, mark.y + height - 1 - y); break;
                case 3: paint(mark.x + y, mark.y + width - 1 - x); break;
            }
        }
    }
}

struct Rgb {
    int r, g, b;
};

constexpr Rgb kRed{181, 41, 41};
constexpr Rgb kBrightRed{255, 99, 82};

int Brightness(Rgb rgb) {
    return 3 * rgb.r + 6 * rgb.g + rgb.b;
}

std::uint16_t Read16(const std::uint8_t* bytes) {
    return static_cast<std::uint16_t>(bytes[0] | (bytes[1] << 8));
}

void Write16(std::uint8_t* bytes, std::uint16_t word) {
    bytes[0] = static_cast<std::uint8_t>(word);
    bytes[1] = static_cast<std::uint8_t>(word >> 8);
}

std::uint16_t Pack1555(Rgb rgb) {
    return static_cast<std::uint16_t>(((rgb.r >> 3) << 10) |
                                      ((rgb.g >> 3) << 5) | (rgb.b >> 3));
}

void Paint1555(std::uint8_t* pixels, std::uint32_t width, const TileMark& mark,
               std::uint16_t red) {
    GlyphPixels(mark, [&](int x, int y) {
        auto* pixel = pixels + 2 * (y * width + x);
        Write16(pixel, static_cast<std::uint16_t>((Read16(pixel) & 0x8000) | red));
    });
}

void Paint8888(std::uint8_t* pixels, std::uint32_t width, const TileMark& mark, Rgb red) {
    GlyphPixels(mark, [&](int x, int y) {
        auto* pixel = pixels + 4 * (y * width + x);
        pixel[0] = static_cast<std::uint8_t>(red.b);
        pixel[1] = static_cast<std::uint8_t>(red.g);
        pixel[2] = static_cast<std::uint8_t>(red.r);
    });
}

Rgb Unpack565(std::uint16_t word) {
    const auto r = (word >> 11) & 31;
    const auto g = (word >> 5) & 63;
    const auto b = word & 31;
    return {(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)};
}

std::uint16_t Pack565(Rgb rgb) {
    return static_cast<std::uint16_t>(((rgb.r >> 3) << 11) |
                                      ((rgb.g >> 2) << 5) | (rgb.b >> 3));
}

int ColorError(Rgb a, Rgb b) {
    const auto r = a.r - b.r;
    const auto g = a.g - b.g;
    const auto blue = a.b - b.b;
    return 3 * r * r + 6 * g * g + blue * blue;
}

Rgb Interpolate(Rgb a, Rgb b) {
    return {(2 * a.r + b.r) / 3, (2 * a.g + b.g) / 3, (2 * a.b + b.b) / 3};
}

std::array<Rgb, 4> ColorPalette(std::uint16_t first, std::uint16_t second) {
    // BC3 color blocks always interpolate four entries.
    const auto a = Unpack565(first);
    const auto b = Unpack565(second);
    return {a, b, Interpolate(a, b), Interpolate(b, a)};
}

Rgb SampleColor(const std::uint8_t* pixels, const tile_data::Atlas& atlas, int x, int y) {
    if (atlas.format == kBgra8888) {
        const auto* pixel = pixels + 4 * (y * atlas.width + x);
        return {pixel[2], pixel[1], pixel[0]};
    }
    if (atlas.format == kArgb1555) {
        const auto word = Read16(pixels + 2 * (y * atlas.width + x));
        return {((word >> 10) & 31) * 8, ((word >> 5) & 31) * 8, (word & 31) * 8};
    }
    const auto* color = pixels + 16 * ((y / 4) * (atlas.width / 4) + x / 4) + 8;
    const auto palette = ColorPalette(Read16(color), Read16(color + 2));
    return palette[(color[4 + y % 4] >> (2 * (x % 4))) & 3];
}

Rgb LabelTint(const std::uint8_t* pixels, const tile_data::Atlas& atlas) {
    // Use one tint for the whole set so dark pips and symbols cannot change individual labels.
    const auto dark = std::ranges::count_if(atlas.marks, [&](const auto& mark) {
        return Brightness(SampleColor(pixels, atlas, mark.x, mark.y)) < 1200;
    });
    return static_cast<std::size_t>(dark) > atlas.marks.size() / 2 ? kBrightRed : kRed;
}

void PaintDxt5Block(std::uint8_t* block, std::uint16_t mask, std::uint16_t red) {
    auto* color = block + 8; // The first eight bytes are alpha and remain intact.
    const auto old = ColorPalette(Read16(color), Read16(color + 2));
    std::array<Rgb, 16> original{};
    for (int i = 0; i < 16; ++i)
        original[i] = old[(color[4 + i / 4] >> (2 * (i % 4))) & 3];
    auto best_error = std::numeric_limits<int>::max();
    std::uint16_t best_background = 0;
    std::uint32_t best_indices = 0;
    // Keep red exact and try each original palette color as the second endpoint.
    for (const auto candidate : old) {
        const auto background = Pack565(candidate);
        const auto palette = ColorPalette(red, background);
        std::uint32_t indices = 0;
        int error = 0;
        for (int i = 0; i < 16; ++i) {
            if (mask & (1u << i))
                continue;
            auto pixel_error = std::numeric_limits<int>::max();
            std::uint32_t index = 0;
            for (std::uint32_t j = 0; j < palette.size(); ++j) {
                const auto diff = ColorError(original[i], palette[j]);
                if (diff < pixel_error) {
                    pixel_error = diff;
                    index = j;
                }
            }
            error += pixel_error;
            indices |= index << (2 * i);
        }
        if (error < best_error) {
            best_error = error;
            best_background = background;
            best_indices = indices;
        }
    }
    Write16(color, red);
    Write16(color + 2, best_background);
    for (int i = 0; i < 4; ++i)
        color[4 + i] = static_cast<std::uint8_t>(best_indices >> (8 * i));
}

void PaintDxt5(std::uint8_t* pixels, std::uint32_t width, const TileMark& mark,
               std::uint16_t red) {
    // At double scale, Wh is 18 pixels wide and can touch six blocks.
    std::array<std::array<std::uint16_t, 6>, 6> masks{};
    const auto left = mark.x / 4;
    const auto top = mark.y / 4;
    GlyphPixels(mark, [&](int x, int y) {
        masks[y / 4 - top][x / 4 - left] |= static_cast<std::uint16_t>(
            1u << (4 * (y % 4) + x % 4));
    });
    for (std::size_t y = 0; y < masks.size(); ++y) {
        for (std::size_t x = 0; x < masks[y].size(); ++x) {
            if (masks[y][x])
                PaintDxt5Block(pixels + 16 * ((top + y) * (width / 4) + left + x),
                               masks[y][x], red);
        }
    }
}

} // namespace

std::size_t TileAtlasSize(std::uint32_t format, std::uint32_t width, std::uint32_t height) {
    const auto known_shape = std::ranges::any_of(tile_data::kAtlases, [&](const auto& atlas) {
        return atlas.format == format && atlas.width == width && atlas.height == height;
    });
    if (!known_shape)
        return 0;
    const auto bytes_per_pixel = format == kBgra8888 ? 4 : (format == kArgb1555 ? 2 : 1);
    return std::size_t{width} * height * bytes_per_pixel;
}

bool PaintTileLabels(std::span<std::uint8_t> pixels, std::uint32_t format,
                     std::uint32_t width, std::uint32_t height) {
    const auto size = TileAtlasSize(format, width, height);
    if (!size || pixels.size() != size)
        return false;
    const auto crc = Crc32(pixels);
    for (const auto& atlas : tile_data::kAtlases) {
        if (atlas.format != format || atlas.width != width || atlas.height != height ||
            atlas.crc32 != crc)
            continue;
        const auto tint = LabelTint(pixels.data(), atlas);
        const auto red = format == kDxt5 ? Pack565(tint) : Pack1555(tint);
        for (const auto& mark : atlas.marks) {
            if (format == kDxt5)
                PaintDxt5(pixels.data(), width, mark, red);
            else if (format == kBgra8888)
                Paint8888(pixels.data(), width, mark, tint);
            else
                Paint1555(pixels.data(), width, mark, red);
        }
        return true;
    }
    return false;
}

} // namespace mfchax
