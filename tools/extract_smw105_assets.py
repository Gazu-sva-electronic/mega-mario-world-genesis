#!/usr/bin/env python3
"""Convert the original level 105 GFX and palette tables for SGDK.

The file selection, SNES decompressor, and 3bpp-to-4bpp expansion follow
UploadGraphicsFiles in smw/src/smw_00.c. The expanded tiles are then packed for
Genesis. This exports source art; it does not infer Map16 placements or invent
replacement graphics.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DECOMP = ROOT / "smw"
GENESIS = ROOT / "genesis"


def source_fg_gfx_ids(tileset: int) -> list[int]:
    source = (DECOMP / "src" / "smw_00.c").read_text(encoding="utf-8")
    match = re.search(
        r"kUploadGraphicsFiles_FGAndBGGFXList\[104\]\s*=\s*\{([^}]*)\}",
        source,
        re.S,
    )
    if not match:
        raise ValueError("Could not find the decomp's FG/BG GFX selection table")
    values = [int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]+)", match.group(1))]
    if len(values) != 104:
        raise ValueError(f"Expected 104 source GFX IDs, found {len(values)}")

    # UploadGraphicsFiles fills arr[3-i] from the four entries, then uploads
    # arr[3], arr[2], arr[1], arr[0] to ascending VRAM slots. This leaves the
    # source table order aligned with tile ranges $000, $080, $100, and $180.
    source_entries = values[tileset * 4 : tileset * 4 + 4]
    return source_entries


def source_u8_table(source: str, name: str, expected_count: int) -> list[int]:
    start = source.index(name)
    body = source[source.index("{", start) + 1 : source.index("}", start)]
    values = [int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]+)", body)]
    if len(values) != expected_count:
        raise ValueError(f"Expected {expected_count} values in {name}, found {len(values)}")
    return values


def source_u16_table(source: str, name: str, expected_count: int) -> list[int]:
    start = source.index(name)
    body = source[source.index("{", start) + 1 : source.index("}", start)]
    values = [int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]+)", body)]
    if len(values) != expected_count:
        raise ValueError(f"Expected {expected_count} values in {name}, found {len(values)}")
    return values


def extract_map16(util, tileset: int, source_05: str) -> list[int]:
    """Follow InitializeMap16Pointers to resolve all 512 Map16 tile records."""
    tile_layout = source_u8_table(source_05, "kInitializeMap16Pointers_DATA_0581BB", 64)
    tileset_bases = source_u16_table(source_05, "kInitializeMap16Pointers_TilesetMap16Ptrs", 15)
    tileset_pointer = tileset_bases[tileset]
    shared_pointer = 0x8000
    result = []

    for tile_id in range(512):
        use_shared_table = tile_layout[tile_id >> 3] & (0x80 >> (tile_id & 7))
        pointer = shared_pointer if use_shared_table else tileset_pointer
        result.extend(util.get_words(0xD0000 + pointer, 4))
        if use_shared_table:
            shared_pointer += 8
        else:
            tileset_pointer += 8
    # Final de InitializeMap16Pointers (smw/src/smw_05.c:448): con los tilesets 0 y 7 los bloques
    # $1C4-$1C7 y $1EC-$1EF (tubo diagonal) toman su dibujo de $0D:8A70 en vez de las cuestas de tierra.
    if tileset in (0, 7):
        pointer = 0x8A70
        for first in (0x1C4, 0x1EC):
            for tile_id in range(first, first + 4):
                result[tile_id * 4:tile_id * 4 + 4] = util.get_words(0xD0000 + pointer, 4)
                pointer += 8
    return result


def extract_layer2_background(util, level_id: int) -> tuple[list[int], list[int], int]:
    """Decode and linearize the horizontal background Layer 2 data."""
    pointer = util.get_24(0x05E600 + level_id * 3)
    if (pointer >> 16) != 0xFF:
        raise ValueError(
            f"Layer 2 pointer {pointer:06X} is not the decomp's background-map format"
        )
    address = 0x0C0000 | (pointer & 0xFFFF)
    output = bytearray()
    cursor = address
    while util.get_word(cursor) != 0xFFFF:
        control = util.get_byte(cursor)
        cursor += 1
        count = (control & 0x7F) + 1
        if control & 0x80:
            value = util.get_byte(cursor)
            cursor += 1
            output.extend([value] * count)
        else:
            output.extend(util.get_bytes(cursor, count))
            cursor += count
        if len(output) > 32 * 27:
            raise ValueError("Layer 2 RLE stream exceeds the 32x27 level background")
    if len(output) != 32 * 27:
        raise ValueError(f"Layer 2 background expands to {len(output)} bytes, expected 864 (32x27 blocks)")
    # BufferBGTilemap's stream is not a conventional 32-wide row-major map.
    # The horizontal layout table (kLevelDataLayout_StdHoriz) advances by
    # $1B0 bytes for each 16-Map16-column screen: first screen 0, then screen 1.
    # Each screen stores 27 rows of 16 IDs, so transpose those two chunks into
    # the row-major 32x27 map consumed by the Genesis renderer.
    layer2_map = [0] * (32 * 27)
    for y in range(27):
        for x in range(32):
            screen = x >> 4
            screen_offset = screen * (16 * 27)
            layer2_map[y * 32 + x] = output[screen_offset + y * 16 + (x & 0x0F)]
    bg_map16 = util.get_words(0x0D9100, 512 * 4)
    if len(bg_map16) != 512 * 4:
        raise ValueError("Could not read all 512 background Map16 records")
    return layer2_map, bg_map16, address


def extract_layer2_scroll(util, source_05: str, level_id: int) -> tuple[int, int, int]:
    """Resolve the level's Layer 2 scroll mode and initial vertical offset."""
    horizontal = source_u8_table(source_05, "kLoadLevel_L2HorzScrollSettings", 8)
    vertical = source_u8_table(source_05, "kLoadLevel_L2VertScrollSettings", 8)
    layer1_initial_y = source_u8_table(source_05, "kLoadLevel_DATA_05D708", 4)
    layer2_initial_y = source_u8_table(source_05, "kLoadLevel_DATA_05D70C", 4)
    scroll_index = util.get_byte(0x05F000 + level_id) >> 4
    level_scroll = util.get_byte(0x05F400 + level_id)
    horizontal_mode = horizontal[scroll_index]
    vertical_mode = vertical[scroll_index]
    layer1_y = layer1_initial_y[(level_scroll & 0x0C) >> 2]
    layer2_y = layer2_initial_y[level_scroll & 3]
    if vertical_mode == 1:
        initial_layer2_y = layer1_y
    elif vertical_mode == 2:
        initial_layer2_y = layer1_y >> 1
    elif vertical_mode == 3:
        initial_layer2_y = layer1_y >> 3
    else:
        return horizontal_mode, vertical_mode, layer2_y
    return horizontal_mode, vertical_mode, layer2_y - initial_layer2_y


def convert_smw_3bpp_tile(tile: bytes, opaque_mask: bool) -> bytes:
    """Expand SMW's 24-byte upload format to a Genesis 4bpp tile.

    UploadGraphicsFiles_UploadGFXFile reads eight plane-0/1 words followed by
    eight plane-2 bytes. GFX $17 also synthesizes plane 3 for four tile ranges.
    """
    if len(tile) != 24:
        raise ValueError(f"SMW 3bpp tile must be 24 bytes, received {len(tile)}")
    result = bytearray()
    for y in range(8):
        plane01 = y * 2
        plane2 = tile[16 + y]
        # UploadGraphicsFiles synthesizes plane 3 as the union of planes
        # 0, 1, and 2 for the selected opaque-mask tiles in GFX $17.
        mask = tile[plane01] | tile[plane01 + 1] | plane2
        if not opaque_mask:
            mask = 0
        for x in range(0, 8, 2):
            bit = 7 - x
            pixel0 = ((tile[plane01] >> bit) & 1) | (((tile[plane01 + 1] >> bit) & 1) << 1)
            pixel0 |= ((plane2 >> bit) & 1) << 2
            pixel0 |= ((mask >> bit) & 1) << 3
            bit1 = bit - 1
            pixel1 = ((tile[plane01] >> bit1) & 1) | (((tile[plane01 + 1] >> bit1) & 1) << 1)
            pixel1 |= ((plane2 >> bit1) & 1) << 2
            pixel1 |= ((mask >> bit1) & 1) << 3
            result.append((pixel0 << 4) | pixel1)
    return bytes(result)


def snes_bgr555_to_genesis_rgb333(color: int) -> int:
    red5 = color & 0x1F
    green5 = (color >> 5) & 0x1F
    blue5 = (color >> 10) & 0x1F
    red3 = (red5 * 7 + 15) // 31
    green3 = (green5 * 7 + 15) // 31
    blue3 = (blue5 * 7 + 15) // 31
    return (red3 << 1) | (green3 << 5) | (blue3 << 9)


def c_array(name: str, c_type: str, values: list[int], formatter, columns: int = 8) -> str:
    rows = []
    for start in range(0, len(values), columns):
        rows.append("    " + ", ".join(formatter(v) for v in values[start : start + columns]) + ",")
    return f"const {c_type} {name}[{len(values)}] = {{\n" + "\n".join(rows) + "\n};\n"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=Path, default=DECOMP / "smw.sfc")
    parser.add_argument("--level", type=lambda value: int(value, 0), default=0x105)
    parser.add_argument("--output", type=Path, default=GENESIS / "src" / "generated")
    args = parser.parse_args()

    sys.path.insert(0, str(DECOMP / "assets"))
    import util  # pylint: disable=import-outside-toplevel

    util.load_rom(str(args.rom.resolve()))
    level_pointer = util.get_24(0x05E000 + args.level * 3)
    header = util.get_bytes(level_pointer, 5)
    tileset = header[4] & 0x0F
    gfx_ids = source_fg_gfx_ids(tileset)
    source_05 = (DECOMP / "src" / "smw_05.c").read_text(encoding="utf-8")
    map16_words = extract_map16(util, tileset, source_05)
    layer2_map, bg_map16_words, layer2_address = extract_layer2_background(util, args.level)
    layer2_hscroll, layer2_vscroll, layer2_y_offset = extract_layer2_scroll(util, source_05, args.level)

    gfx_lo = util.get_bytes(0xB992, 50)
    gfx_hi = util.get_bytes(0xB9C4, 50)
    gfx_bank = util.get_bytes(0xB9F6, 50)
    converted_tiles = bytearray()
    gfx_records = []
    upload_order = gfx_ids
    for slot, gfx_id in enumerate(upload_order):
        address = (gfx_bank[gfx_id] << 16) | (gfx_hi[gfx_id] << 8) | gfx_lo[gfx_id]
        planar = bytes(util.decomp(address, util.get_byte))
        if not planar or len(planar) != 128 * 24:
            raise ValueError(f"GFX {gfx_id:02X} should decode to 128 SMW 3bpp tiles, found {len(planar)} bytes")
        packed_tiles = []
        for tile_index in range(128):
            tile = planar[tile_index * 24 : (tile_index + 1) * 24]
            use_opaque_mask = gfx_id == 0x17 and (
                tile_index >= 0x7E or 0x6E <= tile_index < 0x70
            )
            packed_tiles.append(convert_smw_3bpp_tile(tile, use_opaque_mask))
        packed = b"".join(packed_tiles)
        if len(packed) > 128 * 32:
            raise ValueError(f"GFX {gfx_id:02X} exceeds the 128-tile slot assigned by the source")
        if slot and len(packed) // 32 != gfx_records[0][2] // 24:
            raise ValueError("The four source GFX files do not have matching decoded tile counts")
        converted_tiles.extend(packed)
        gfx_records.append((gfx_id, address, len(planar)))

    if len(converted_tiles) % 32:
        raise AssertionError("Converted graphics are not a whole number of Genesis tiles")

    palette_sources = {
        "smw105PaletteSky": (0x00B0A0, 16),
        "smw105PaletteBackground": (0x00B0B0, 96),
        "smw105PaletteForeground": (0x00B190, 96),
        "smw105PaletteObjects": (0x00B250, 60),
        "smw105PaletteSprites": (0x00B318, 84),
    }
    out = args.output
    out.mkdir(parents=True, exist_ok=True)
    (out / "smw105_gfx.bin").write_bytes(converted_tiles)
    (out / "smw105_map16.bin").write_bytes(
        b"".join(word.to_bytes(2, "big") for word in map16_words)
    )
    (out / "smw105_layer2_map.bin").write_bytes(bytes(layer2_map))
    (out / "smw105_bg_map16.bin").write_bytes(
        b"".join(word.to_bytes(2, "big") for word in bg_map16_words)
    )

    gfx_words = [int.from_bytes(converted_tiles[i : i + 4], "big") for i in range(0, len(converted_tiles), 4)]
    gfx_source = [
        '#include "smw105_assets.h"',
        "",
        c_array("smw105GfxTiles", "u32", gfx_words, lambda value: f"0x{value:08X}", 4),
    ]
    (out / "smw105_gfx.c").write_text("\n".join(gfx_source), encoding="utf-8")

    palette_source = ['#include "smw105_assets.h"', ""]
    palette_header = [
        "/* Generated from the decomp's level 105 source resources. */",
        "#ifndef SMW105_ASSETS_H",
        "#define SMW105_ASSETS_H",
        '#include <genesis.h>',
        f"#define SMW105_GFX_ID_COUNT {len(gfx_ids)}",
        f"#define SMW105_GFX_TILE_COUNT {len(converted_tiles) // 32}",
        f"#define SMW105_GFX_TILES_PER_FILE {gfx_records[0][2] // 24}",
        "#define SMW105_RUNTIME_GFX_TILE_COUNT 1024",
        "#define SMW105_MAP16_TILE_COUNT 512",
        f"#define SMW105_FG_PALETTE_SETTING {header[3] & 7}",
        f"#define SMW105_BG_PALETTE_SETTING {header[0] >> 5}",
        f"#define SMW105_BG_COLOR_SETTING {header[1] >> 5}",
        f"#define SMW105_SPRITE_PALETTE_SETTING {(header[3] & 0x38) >> 3}",
        "extern const u32 smw105GfxTiles[SMW105_GFX_TILE_COUNT * 8];",
        "extern const u16 smw105Map16[SMW105_MAP16_TILE_COUNT * 4];",
        "#define SMW105_LAYER2_WIDTH 32",
        "#define SMW105_LAYER2_HEIGHT 27",
        f"#define SMW105_LAYER2_HSCROLL {layer2_hscroll}",
        f"#define SMW105_LAYER2_VSCROLL {layer2_vscroll}",
        f"#define SMW105_LAYER2_Y_OFFSET {layer2_y_offset}",
        "extern const u8 smw105Layer2Map[SMW105_LAYER2_WIDTH * SMW105_LAYER2_HEIGHT];",
        "extern const u16 smw105BgMap16[512 * 4];",
    ]
    palette_metadata = []
    for name, (address, count) in palette_sources.items():
        colors = [snes_bgr555_to_genesis_rgb333(color) for color in util.get_words(address, count)]
        (out / f"{name}.bin").write_bytes(b"".join(color.to_bytes(2, "big") for color in colors))
        palette_header.append(f"extern const u16 {name}[{count}];")
        palette_source.append(c_array(name, "u16", colors, lambda value: f"0x{value:03X}", 8))
        palette_metadata.append((name, address, count))
    palette_header.extend(["#endif", ""])
    (out / "smw105_palettes.c").write_text("\n".join(palette_source), encoding="utf-8")
    map16_source = [
        '#include "smw105_assets.h"',
        "",
        c_array("smw105Map16", "u16", map16_words, lambda value: f"0x{value:04X}", 8),
    ]
    (out / "smw105_map16.c").write_text("\n".join(map16_source), encoding="utf-8")
    bg_source = [
        '#include "smw105_assets.h"',
        "",
        c_array("smw105Layer2Map", "u8", layer2_map, lambda value: f"0x{value:02X}", 16),
        c_array("smw105BgMap16", "u16", bg_map16_words, lambda value: f"0x{value:04X}", 8),
    ]
    (out / "smw105_bg.c").write_text("\n".join(bg_source), encoding="utf-8")
    (GENESIS / "inc" / "smw105_assets.h").write_text("\n".join(palette_header), encoding="utf-8")

    manifest = [
        "Level 105 assets converted from the supported US ROM using decomp source tables.",
        f"level_header={level_pointer:06X}:{header.hex()}",
        f"tileset={tileset}",
        f"fg_gfx_upload_slots={','.join(f'{i:02X}' for i in upload_order)}",
        f"genesis_gfx_tiles={len(converted_tiles) // 32} (source tiles only; {len(upload_order)} GFX slots preserve their SNES 128-tile spacing)",
        "map16_source=smw/src/smw_05.c:InitializeMap16Pointers",
        "map16_records=512; each record has four original SNES 8x8 tile descriptors",
        f"layer2_background=rom:{layer2_address:06X}; smw/src/smw_05.c:LoadSublevel+BufferBGTilemap RLE -> 32x27 row-major Map16 IDs; two 16x27 source chunks use kLevelDataLayout_StdHoriz stride 0x1B0",
        "background_map16_source=SMW ROM bank $0D:$9100 (kMap16Data_Backgrounds)",
        f"layer2_scroll=smw/src/smw_05.c:kLoadLevel_L2HorzScrollSettings={layer2_hscroll},kLoadLevel_L2VertScrollSettings={layer2_vscroll},initial_y_offset={layer2_y_offset}",
        "source_routine=smw/src/smw_00.c:UploadGraphicsFiles",
        "source_decoder=smw/assets/util.py:decomp",
        "tile_conversion=SMW 3bpp planar -> Genesis 4bpp packed; GFX $17 synthesized plane 3 follows UploadGraphicsFiles",
        "color_conversion=SNES BGR555 -> Genesis RGB333, 5-to-3 bit rounded quantization",
    ]
    manifest.extend(f"gfx_{gfx_id:02X}=rom:{address:06X},decoded:{length}" for gfx_id, address, length in gfx_records)
    manifest.extend(f"palette_{name}=rom:{address:06X},colors:{count}" for name, address, count in palette_metadata)
    (out / "manifest.txt").write_text("\n".join(manifest) + "\n", encoding="utf-8")

    print(f"Level {args.level:#05x}, tileset {tileset}: upload slots {upload_order} -> {len(converted_tiles) // 32} Genesis tiles")
    print(f"Converted source palettes: {', '.join(name.removeprefix('smw105Palette') for name in palette_sources)}")
    print(f"Original Map16 records: {len(map16_words) // 4}")
    print(f"Layer 2 background: ROM {layer2_address:06X}, {len(layer2_map)} Map16 IDs and {len(bg_map16_words) // 4} source descriptors")
    print(f"Layer 2 scroll: horizontal {layer2_hscroll}, vertical {layer2_vscroll}, Y offset {layer2_y_offset}")
    print(f"Output: {out}")


if __name__ == "__main__":
    main()
