"""Build atlas lookups from game data/tex folders.

An optional metadata folder validates a prior extraction. Additional game builds
can be included with --additional-tex-dir. Generation reads the original files
and writes only the generated C++ lookup header.
"""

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
HG_PACKAGES = (
    "afp_gouka-onlyhg-hai", "afp_gouka-onlyhg-hai-red",
    *(f"afp_gouka-onlyhg-hai{i:02}" for i in range(1, 4)),
    "afp_onlyhg-hai04",
    *(f"afp_gouka-onlyhg-custom-hai-a-hai{i}" for i in range(1, 16)),
    *(f"afp_gouka-onlyhg-custom-hai-b-hai{i}" for i in range(1, 5)),
)
FACE = re.compile(r"[bckgr]?hai00-(bt0|b0|s[0-3])-([mps][1-9]|aka5[mps]|j[1-7])")
FORMATS = {0x13: 3, 0x1A: 8, 0x20: 1}
PIXEL_BYTES = {3: 2, 8: 1, 1: 4}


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
    if len(pixels) != width * height * PIXEL_BYTES[FORMATS[fmt]]:
        raise ValueError("TXDT texture dimensions do not match the payload")
    return FORMATS[fmt], width, height, pixels


def tile_mark(box, orientation, rank):
    left, top, right, bottom = box
    glyph = ("E", "S", "W", "N", "Wh", "G", "R")[int(rank[1]) - 1] if rank.startswith("j") else (
        "5" if rank.startswith("aka") else rank[1]
    )
    columns = {"N": 4, "W": 5, "Wh": 9}.get(glyph, 3)
    # HG faces have larger rectangles. Scale the anchors from the original
    # layout while retaining integer bitmap strokes and the same right edge.
    sizes = {"bt0": (52, 86), "b0": (52, 75), "s0": (36, 56),
             "s1": (48, 45), "s2": (36, 56), "s3": (48, 45)}
    hg_sizes = {"bt0": (62, 104), "b0": (62, 90), "s0": (44, 68),
                "s1": (58, 54), "s2": (44, 68), "s3": (58, 54)}
    original_width, original_height = sizes[orientation]
    width, height = right - left, bottom - top
    if (width, height) not in (sizes[orientation], hg_sizes[orientation]):
        raise ValueError(f"Unexpected tile size {orientation}: {width}x{height}")

    def dx(value):
        return (value * width + original_width // 2) // original_width

    def dy(value):
        return (value * height + original_height // 2) // original_height

    if orientation == "bt0":
        mark = (right - dx(4) - columns * 2, top + dy(22), 2, 0)
    elif orientation == "b0":
        mark = (right - dx(4) - columns * 2, top + dy(3), 2, 0)
    elif orientation == "s0":
        mark = (right - dx(3) - columns, top + dy(3), 1, 0)
    elif orientation == "s1":
        mark = (left + dx(3), top + dy(3), 1, 3)
    elif orientation == "s2":
        mark = (left + dx(3), top + dy(31), 1, 2)
    else:  # s3
        mark = (right - dx(8), top + dy(28) - columns, 1, 1)
    x, y, scale, rotation = mark
    w, h = ((5, columns) if rotation & 1 else (columns, 5))
    if not (left <= x <= right - w * scale and top <= y <= bottom - h * scale):
        raise ValueError(f"Glyph outside sprite {box}")
    return (*mark, glyph)


def archive_metadata(package):
    if package[:4] != b"TXP2":
        raise ValueError("Expected a big-endian TXP2")
    features, count, table, texture_names, region_count, regions, region_names = (
        struct.unpack_from(">7I", package, 20))
    if features & 0x1B != 0x1B:
        raise ValueError("TXP2 is missing texture or sprite mappings")

    def text(offset):
        end = package.index(0, offset)
        value = package[offset:end]
        if value and features & 0x20 and value[0] > 0x9F:
            value = bytes((byte + 128) & 255 for byte in value)
        return value.decode("ascii")

    def names(offset):
        magic, zero, _, _, length, _, entries = struct.unpack_from(">4s6I", package, offset)
        if magic != b"NAMP" or zero or length > 65535:
            raise ValueError("Invalid TXP2 name mapping")
        result = [None] * length
        for i in range(length):
            _, index, string = struct.unpack_from(">III", package, entries + i * 12)
            if index >= length or result[index] is not None:
                raise ValueError("Invalid TXP2 name index")
            result[index] = text(string)
        return result

    textures = names(texture_names)
    sprites = names(region_names)
    if len(textures) != count or len(sprites) != region_count:
        raise ValueError("TXP2 mapping count mismatch")
    texture_info = []
    for i in range(count):
        string, _, _ = struct.unpack_from(">III", package, table + i * 12)
        texture_info.append({"name": text(string)})
    result = []
    for i, name in enumerate(sprites):
        texture, left, top, right, bottom = struct.unpack_from(">5H", package, regions + i * 10)
        result.append({"name": name, "texture": textures[texture],
                       "box": [left // 2, top // 2, right // 2, bottom // 2]})
    return {"textures": texture_info, "regions": result}


def load_data(tex_dir, metadata_dir=None, *, layouts=None, atlases=None):
    layouts = [] if layouts is None else layouts
    atlases = {} if atlases is None else atlases
    for name in (*PACKAGES, *HG_PACKAGES):
        source = tex_dir / (name + ".bin")
        if not source.exists() or source.stat().st_size <= 1:
            continue
        package = source.read_bytes()
        if metadata_dir is None:
            data = archive_metadata(package)
        else:
            data = json.loads((metadata_dir / name / "metadata.json").read_text(encoding="utf8"))
        if "source_sha256" in data and hashlib.sha256(package).hexdigest() != data["source_sha256"]:
            raise ValueError(f"{name}: metadata and game archive differ")
        face_count = 0
        for index, texture in enumerate(data["textures"]):
            marks = []
            for region in data["regions"]:
                match = FACE.fullmatch(region["name"])
                if region["texture"] == texture["name"] and match:
                    marks.append(tile_mark(region["box"], *match.groups()))
            if not marks:
                continue
            face_count += len(marks)
            layout = tuple(sorted(marks))
            if layout not in layouts:
                layouts.append(layout)
            fmt, width, height, pixels = read_atlas(package, index)
            if "width" in texture and (width, height) != (texture["width"], texture["height"]):
                raise ValueError(f"{name}: wrong texture dimensions")
            key = fmt, width, height, zlib.crc32(pixels)
            if key in atlases and atlases[key][0] != layouts.index(layout):
                raise ValueError(f"{name}: conflicting layouts for the same texture")
            atlases[key] = layouts.index(layout), name
        if face_count != 222:
            raise ValueError(f"{name}: expected 222 tile faces, got {face_count}")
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
    parser.add_argument("metadata_dir", nargs="?", type=Path,
                        help="Optional extracted containers folder for hash validation")
    parser.add_argument("--additional-tex-dir", type=Path, action="append", default=[],
                        help="Include another game build's data/tex folder")
    parser.add_argument(
        "--output", type=Path,
        default=Path(__file__).resolve().parents[1] / "src" / "tiles_data.h",
    )
    args = parser.parse_args()
    layouts, atlases = load_data(args.tex_dir, args.metadata_dir)
    for tex_dir in args.additional_tex_dir:
        load_data(tex_dir, layouts=layouts, atlases=atlases)
    args.output.write_text("\n".join(generate(layouts, atlases)), encoding="utf8")
    print(f"{len(atlases)} atlases, {len(layouts)} layouts")
