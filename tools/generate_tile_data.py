"""Build the atlas lookup from original TXP2 files and extracted metadata."""

import argparse
import hashlib
import json
import re
import struct
import zlib
from pathlib import Path


PACKAGES = (
    "afp_gouka-hai", "afp_gouka-hai-red", "afp_gouka-hai01",
    "afp_gouka-hai02", "afp_gouka-hai03", "afp_hai04", "afp_hai-party",
    *(f"afp_custom-hai-a-hai{i}" for i in range(1, 16)),
    *(f"afp_custom-hai-b-hai{i}" for i in range(1, 5)),
)
FACE = re.compile(r"[bckgr]?hai00-(bt0|b0|s[0-3])-([mps][1-9]|aka5[mps]|j[1-7])")
FORMATS = {0x13: 3, 0x1A: 8}


def decompress(data, size):
    # LZSS has a zero-filled 4 KiB ring and starts writing at 0xFEE.
    result = bytearray(4096)
    target = 4096 + size
    cursor = 0
    while len(result) < target:
        flags = data[cursor]
        cursor += 1
        for bit in range(8):
            if len(result) == target:
                break
            if flags & (1 << bit):
                result.append(data[cursor])
                cursor += 1
            else:
                low, high = data[cursor:cursor + 2]
                cursor += 2
                position = low | ((high & 0xF0) << 4)
                length = (high & 15) + 3
                distance = ((len(result) - 18 - position) & 4095) or 4096
                start = len(result) - distance
                chunk = result[start:start + min(distance, length)]
                result.extend((chunk * ((length + distance - 1) // distance))[:length])
    if len(result) != target or cursor != len(data):
        raise ValueError("Invalid LZSS length")
    return result[4096:]


def read_atlas(package, texture_index):
    magic, file_size, features, count, table = struct.unpack_from(">4s8xI4xIII", package)
    if magic != b"TXP2" or file_size != len(package) or features & 0x40005 != 5:
        raise ValueError("Expected a big-endian legacy TXP2")
    if texture_index >= count:
        raise ValueError("Texture index outside table")
    _, size, offset = struct.unpack_from(">III", package, table + 12 * texture_index)
    inflated, deflated = struct.unpack_from(">II", package, offset)
    payload = package[offset + 8:offset + size]
    if not 64 <= inflated <= 0x400800 or len(payload) != (deflated or inflated):
        raise ValueError("Invalid TXP2 texture length")
    raw = decompress(payload, inflated) if deflated else bytearray(payload)
    magic, declared, width, height, flags = struct.unpack_from(">4s8xIHHI", raw)
    fmt = flags & 255
    if magic != b"TXDT" or fmt not in FORMATS:
        raise ValueError("Unexpected TXDT format")
    pixels = raw[64:]
    if fmt == 0x1A:
        # afp_swap_texture changes each 16-bit word in the DXT5 payload.
        pixels[0::2], pixels[1::2] = pixels[1::2], pixels[0::2]
    if declared not in (len(raw), len(pixels)):
        raise ValueError("Unexpected TXDT declared length")
    if len(pixels) != width * height * (2 if fmt == 0x13 else 1):
        raise ValueError("TXDT texture dimensions do not match the payload")
    return FORMATS[fmt], width, height, pixels


def tile_mark(box, orientation, rank):
    left, top, right, bottom = box
    glyph = ("E", "S", "W", "N", "Wh", "G", "R")[int(rank[1]) - 1] if rank.startswith("j") else (
        "5" if rank.startswith("aka") else rank[1]
    )
    columns = {"N": 4, "W": 5, "Wh": 9}.get(glyph, 3)
    if orientation == "bt0":
        mark = (right - 4 - columns * 2, top + 22, 2, 0)
    elif orientation == "b0":
        mark = (right - 4 - columns * 2, top + 3, 2, 0)
    elif orientation == "s0":
        mark = (right - 3 - columns, top + 3, 1, 0)
    elif orientation == "s1":
        mark = (left + 3, top + 3, 1, 3)
    elif orientation == "s2":
        mark = (left + 3, top + 31, 1, 2)
    else:  # s3
        mark = (right - 8, top + 28 - columns, 1, 1)
    x, y, scale, rotation = mark
    w, h = ((5, columns) if rotation & 1 else (columns, 5))
    if not (left <= x <= right - w * scale and top <= y <= bottom - h * scale):
        raise ValueError(f"Glyph outside sprite {box}")
    return (*mark, glyph)


def load_data(tex_dir, metadata_dir):
    layouts = []
    atlases = {}
    for name in PACKAGES:
        data = json.loads((metadata_dir / name / "metadata.json").read_text(encoding="utf8"))
        package = (tex_dir / data["source"]).read_bytes()
        if hashlib.sha256(package).hexdigest() != data["source_sha256"]:
            raise ValueError(f"{name}: metadata and game archive differ")
        for index, texture in enumerate(data["textures"]):
            marks = []
            for region in data["regions"]:
                match = FACE.fullmatch(region["name"])
                if region["texture"] == texture["name"] and match:
                    marks.append(tile_mark(region["box"], *match.groups()))
            if not marks:
                continue
            if len(marks) < 6 * 34:
                raise ValueError(f"{name}: incomplete tile atlas")
            layout = tuple(sorted(marks))
            if layout not in layouts:
                layouts.append(layout)
            fmt, width, height, pixels = read_atlas(package, index)
            if (width, height) != (texture["width"], texture["height"]):
                raise ValueError(f"{name}: wrong texture dimensions")
            key = fmt, width, height, zlib.crc32(pixels)
            if key in atlases and atlases[key][0] != layouts.index(layout):
                raise ValueError(f"{name}: conflicting layouts for the same texture")
            atlases[key] = layouts.index(layout), name
    return layouts, atlases


def generate(layouts, atlases):
    yield "// Generated by tools/generate_tile_data.py."
    yield "#pragma once\n"
    yield "#include <cstdint>\n#include <span>\n#include <string_view>\n"
    yield "namespace mfchax::tile_data {\n"
    yield "struct TileMark {"
    yield "    std::uint16_t x, y;"
    yield "    std::uint8_t scale, rotation;"
    yield "    std::string_view label;"
    yield "};\n"
    yield "struct Atlas {"
    yield "    std::uint32_t format, width, height, crc32;"
    yield "    std::span<const TileMark> marks;"
    yield "};\n"
    for i, marks in enumerate(layouts):
        yield f"inline constexpr TileMark kLayout{i}[] = {{"
        for x, y, scale, rotation, glyph in marks:
            yield f'    {{{x}, {y}, {scale}, {rotation}, "{glyph}"}},'
        yield "};\n"
    yield "inline constexpr Atlas kAtlases[] = {"
    for (fmt, width, height, crc), (layout, name) in sorted(atlases.items()):
        yield f"    {{{fmt}, {width}, {height}, 0x{crc:08X}, kLayout{layout}}}, // {name}"
    yield "};\n"
    yield "} // namespace mfchax::tile_data\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tex_dir", type=Path, help="Game data/tex folder")
    parser.add_argument("metadata_dir", type=Path, help="Extracted containers folder")
    parser.add_argument(
        "--output", type=Path,
        default=Path(__file__).resolve().parents[1] / "src" / "tiles_data.h",
    )
    args = parser.parse_args()
    layouts, atlases = load_data(args.tex_dir, args.metadata_dir)
    args.output.write_text("\n".join(generate(layouts, atlases)), encoding="utf8")
    print(f"{len(atlases)} atlases, {len(layouts)} layouts")
