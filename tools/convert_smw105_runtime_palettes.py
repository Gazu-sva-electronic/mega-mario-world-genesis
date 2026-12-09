#!/usr/bin/env python3
"""Build Genesis tile variants using the level's captured SNES CGRAM.

SNES permits eight BG palette selectors while the Genesis VDP has four. This
converter maps the level's selectors into three quantized BG palettes and
reindexes each referenced source pattern to the nearest color. Genesis palette
3 is reserved for Mario because SGDK sprites and plane tiles share CRAM.
"""

from __future__ import annotations

import argparse
import collections
import json
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_VRAM = ROOT / "genesis/tools/emulators/snes_yi1_vram_3600.bin"
DEFAULT_CGRAM = ROOT / "genesis/tools/emulators/snes_yi1_cgram_3600.bin"
DEFAULT_FG = ROOT / "genesis/src/generated/smw105_map16.bin"
DEFAULT_BG = ROOT / "genesis/src/generated/smw105_bg_map16.bin"
DEFAULT_PLAYER_C = ROOT / "genesis/src/generated/smw_player.c"
DEFAULT_OUT = ROOT / "genesis/src/generated"
TILE_BYTES = 32
BASE_TILE_COUNT = 0x400
# The Mega Drive has only four CRAM banks. Bank 3 is reserved for Mario's
# exact sprite palette, so SNES selectors are clustered into the other banks.
# Selectors 0/4/7 are the level sky/background colors in YI1; selector 3 is
# rare in this level and shares bank 1 after per-tile color quantization.
GENESIS_PALETTE_FOR_SNES = (0, 1, 2, 1, 0, 1, 2, 0)
SNES_BG1SC = 0x23  # smw/src/smw_00.c:SetStandardPPUSettings
SNES_BG2SC = 0x33
SNES_TILEMAP_BLOCK_BYTES = 0x800


def bgr555_to_rgb333(color: int) -> int:
    r, g, b = color & 31, (color >> 5) & 31, (color >> 10) & 31
    q = lambda value: (value * 7 + 15) // 31
    return (q(r) << 1) | (q(g) << 5) | (q(b) << 9)


def snes_pixels(tile: bytes) -> list[int]:
    result = []
    for y in range(8):
        for x in range(8):
            bit = 7 - x
            value = ((tile[y * 2] >> bit) & 1) | (((tile[y * 2 + 1] >> bit) & 1) << 1)
            value |= ((tile[16 + y * 2] >> bit) & 1) << 2
            value |= ((tile[17 + y * 2] >> bit) & 1) << 3
            result.append(value)
    return result


def packed_tile(pixels: list[int]) -> bytes:
    return bytes((pixels[i] << 4) | pixels[i + 1] for i in range(0, 64, 2))


def read_descriptors(path: Path) -> list[int]:
    raw = path.read_bytes()
    if len(raw) % 2:
        raise ValueError(f"Descriptor Map16 incompleto: {path}")
    # These binary tables are emitted big-endian by extract_smw105_assets.py.
    return list(struct.unpack(">" + "H" * (len(raw) // 2), raw))


def capture_64x64_tilemap(vram: bytes, bgsc: int) -> list[int]:
    # BGxSC is in 0x100-word steps. VRAM is exposed as bytes by libretro.
    base = (bgsc & 0xFC) << 9
    blocks = []
    for block in range(4):
        start = base + block * SNES_TILEMAP_BLOCK_BYTES
        end = start + SNES_TILEMAP_BLOCK_BYTES
        if end > len(vram):
            raise ValueError(f"Tilemap BGSC ${bgsc:02X} excede VRAM")
        blocks.append(struct.unpack("<1024H", vram[start:end]))
    result = [0] * (64 * 64)
    # SNES 64x64 mode stores four 32x32 screen blocks in TL, TR, BL, BR order.
    for y in range(64):
        for x in range(64):
            block = (y >> 5) * 2 + (x >> 5)
            result[y * 64 + x] = blocks[block][(y & 31) * 32 + (x & 31)]
    return result


def parse_player_palette(path: Path) -> list[int]:
    source = path.read_text(encoding="utf-8")
    marker = "const u16 smwPlayerPalette[16] = {"
    body = source.split(marker, 1)[1].split("};", 1)[0]
    values = [int(value, 16) for value in __import__("re").findall(r"0x([0-9A-Fa-f]+)", body)]
    if len(values) != 16:
        raise ValueError("No se pudieron leer los 16 colores de smwPlayerPalette")
    return values


def c_array(name: str, ctype: str, values: list[int], per_line: int = 8) -> str:
    rows = []
    for start in range(0, len(values), per_line):
        rows.append("    " + ", ".join(f"0x{x:08X}" if ctype == "u32" else f"0x{x:04X}" for x in values[start:start + per_line]) + ",")
    return f"const {ctype} {name}[{len(values)}] = {{\n" + "\n".join(rows) + "\n};\n"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vram", type=Path, default=DEFAULT_VRAM)
    parser.add_argument("--cgram", type=Path, default=DEFAULT_CGRAM)
    parser.add_argument("--foreground", type=Path, default=DEFAULT_FG)
    parser.add_argument("--background", type=Path, default=DEFAULT_BG)
    parser.add_argument("--player", type=Path, default=DEFAULT_PLAYER_C)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUT)
    args = parser.parse_args()

    vram = args.vram.read_bytes()
    raw_cgram = args.cgram.read_bytes()
    if len(vram) != 0x10000 or len(raw_cgram) != 512:
        raise ValueError("Se requieren VRAM de 65536 y CGRAM de 512 bytes")
    cgram = struct.unpack("<256H", raw_cgram)
    cgram_rgb = [bgr555_to_rgb333(color) for color in cgram]
    layer1 = capture_64x64_tilemap(vram, SNES_BG1SC)
    layer2 = capture_64x64_tilemap(vram, SNES_BG2SC)
    map16_fg = read_descriptors(args.foreground)
    map16_bg = read_descriptors(args.background)
    source_player = parse_player_palette(args.player)
    # smwPlayerPalette is already stored as Genesis RGB333 words.
    player_colors = source_player[1:16]

    # Weight colors by their actual frequency in the captured runtime maps.
    histograms = [collections.Counter() for _ in range(4)]
    pairs: set[tuple[int, int]] = set()
    for descriptors in (layer1, layer2):
        for descriptor in descriptors:
            tile = descriptor & 0x3FF
            palette = (descriptor >> 10) & 7
            if tile >= BASE_TILE_COUNT:
                continue
            pairs.add((tile, palette))
            tile_pixels = snes_pixels(vram[tile * TILE_BYTES:(tile + 1) * TILE_BYTES])
            hist = histograms[GENESIS_PALETTE_FOR_SNES[palette]]
            for pixel in tile_pixels:
                if pixel:
                    hist[cgram_rgb[palette * 16 + pixel]] += 1
    # Keep additional variants for Map16 entries that will be streamed as the
    # camera advances beyond the captured 64x64 tilemap window.
    for descriptor in (*map16_fg, *map16_bg):
        tile = descriptor & 0x3FF
        palette = (descriptor >> 10) & 7
        if tile < BASE_TILE_COUNT:
            pairs.add((tile, palette))

    # Assign one Genesis bank per pair of SNES selectors. Preserve sprite colors
    # in bank 3, then fill remaining slots with the most-used source colors.
    target_palettes: list[list[int]] = []
    for bank, hist in enumerate(histograms):
        # Bank 3 is shared by Genesis plane tiles and sprites. Keep the player's
        # exact color-index order because Player_init writes that CRAM range.
        must_keep = list(player_colors) if bank == 3 else []
        shared_color_one = cgram_rgb[1]
        if shared_color_one not in must_keep and bank != 3:
            must_keep.append(shared_color_one)
        if len(must_keep) > 15:
            raise ValueError("Player requiere más de 15 colores opacos en una paleta Genesis")
        palette = list(must_keep)
        ranked = sorted(hist, key=lambda color: (-hist[color], color))
        for color in ranked:
            if color not in palette and len(palette) < 15:
                palette.append(color)
        while len(palette) < 15:
            palette.append(palette[-1] if palette else 0)
        target_palettes.append(palette)

    def nearest(color: int, palette: list[int]) -> int:
        r, g, b = (color >> 1) & 7, (color >> 5) & 7, (color >> 9) & 7
        return min(range(15), key=lambda i: (
            2 * ((((palette[i] >> 1) & 7) - r) ** 2) +
            4 * ((((palette[i] >> 5) & 7) - g) ** 2) +
            ((((palette[i] >> 9) & 7) - b) ** 2), i)) + 1

    pair_list = sorted(pairs)
    lookup = [0xFFFF] * (8 * BASE_TILE_COUNT)
    variant_words: list[int] = []
    variants = bytearray()
    variant_indices: dict[bytes, int] = {}
    total_error = 0
    for tile, palette in pair_list:
        pixels = snes_pixels(vram[tile * TILE_BYTES:(tile + 1) * TILE_BYTES])
        out_pixels = []
        target = target_palettes[GENESIS_PALETTE_FOR_SNES[palette]]
        for pixel in pixels:
            if pixel == 0:
                out_pixels.append(0)
                continue
            color = cgram_rgb[palette * 16 + pixel]
            index = nearest(color, target)
            out_pixels.append(index)
            chosen = target[index - 1]
            dr = ((color >> 1) & 7) - ((chosen >> 1) & 7)
            dg = ((color >> 5) & 7) - ((chosen >> 5) & 7)
            db = ((color >> 9) & 7) - ((chosen >> 9) & 7)
            total_error += 2 * dr * dr + 4 * dg * dg + db * db
        packed = packed_tile(out_pixels)
        variant = variant_indices.get(packed)
        if variant is None:
            variant = len(variant_indices)
            variant_indices[packed] = variant
            variants.extend(packed)
            variant_words.extend(struct.unpack(">8I", packed))
        lookup[palette * BASE_TILE_COUNT + tile] = variant

    def make_runtime_map(descriptors: list[int]) -> list[int]:
        result = []
        for descriptor in descriptors:
            tile = descriptor & 0x3FF
            palette = (descriptor >> 10) & 7
            variant = lookup[palette * BASE_TILE_COUNT + tile]
            if variant == 0xFFFF:
                raise ValueError(f"Descriptor runtime sin variante: ${descriptor:04X}")
            genesis_tile = 272 + variant
            attr = GENESIS_PALETTE_FOR_SNES[palette] << 13
            if descriptor & 0x2000:
                attr |= 0x8000
            if descriptor & 0x8000:
                attr |= 0x1000
            if descriptor & 0x4000:
                attr |= 0x0800
            result.append(attr | genesis_tile)
        return result

    genesis_layer1 = make_runtime_map(layer1)
    genesis_layer2 = make_runtime_map(layer2)

    unique_variant_count = len(variant_words) // 8
    if unique_variant_count + 272 > 1536:
        raise ValueError(f"Banco Genesis alcanza el plano A: {unique_variant_count} variantes únicas")
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "smw105_palette_variants.bin").write_bytes(variants)
    c_source = ['#include "smw105_assets.h"', ""]
    c_source.append(c_array("smw105PaletteVariantTiles", "u32", variant_words, 4))
    c_source.append(c_array("smw105PaletteVariantLookup", "u16", lookup, 12))
    (args.output / "smw105_palette_variants.c").write_text("\n".join(c_source), encoding="utf-8")
    tilemap_c = ['#include "smw105_assets.h"', ""]
    tilemap_c.append(c_array("smw105RuntimeLayer1Map", "u16", genesis_layer1, 8))
    tilemap_c.append(c_array("smw105RuntimeLayer2Map", "u16", genesis_layer2, 8))
    (args.output / "smw105_runtime_tilemaps.c").write_text("\n".join(tilemap_c), encoding="utf-8")
    header_path = ROOT / "genesis/inc/smw105_assets.h"
    header = header_path.read_text(encoding="utf-8")
    declarations = (
        f"#define SMW105_PALETTE_VARIANT_COUNT {unique_variant_count}\n"
        "extern const u32 smw105PaletteVariantTiles[SMW105_PALETTE_VARIANT_COUNT * 8];\n"
        "extern const u16 smw105PaletteVariantLookup[8 * 1024];\n"
        "extern const u16 smw105GenesisPalettes[64];\n"
        "extern const u16 smw105RuntimeLayer1Map[64 * 64];\n"
        "extern const u16 smw105RuntimeLayer2Map[64 * 64];\n"
    )
    if "SMW105_PALETTE_VARIANT_COUNT" in header:
        header = header[:header.index("#define SMW105_PALETTE_VARIANT_COUNT")] + header[header.index("#endif", header.index("#define SMW105_PALETTE_VARIANT_COUNT")):]
    header_path.write_text(header.replace("#endif", declarations + "#endif", 1), encoding="utf-8")
    palette_c = ['#include "smw105_assets.h"', ""]
    palette_values = [value for palette in target_palettes for value in [0] + palette]
    palette_c.append(c_array("smw105GenesisPalettes", "u16", palette_values, 8))
    (args.output / "smw105_genesis_palettes.c").write_text("\n".join(palette_c), encoding="utf-8")
    (args.output / "smw105_palette_variants.json").write_text(json.dumps({
        "cgram": args.cgram.resolve().relative_to(ROOT).as_posix(),
        "runtime_vram_tilemaps": {
            "layer1_register": f"BG1SC=${SNES_BG1SC:02X}",
            "layer2_register": f"BG2SC=${SNES_BG2SC:02X}",
            "source": "smw/src/smw_00.c:SetStandardPPUSettings; captured SNES PPU VRAM",
            "screen_blocks": "four 32x32 blocks, top-left/top-right/bottom-left/bottom-right",
            "layer1_byte_base": f"0x{(SNES_BG1SC & 0xFC) << 9:04X}",
            "layer2_byte_base": f"0x{(SNES_BG2SC & 0xFC) << 9:04X}",
            "cells_per_layer": 4096,
        },
        "source_palette_selectors": list(GENESIS_PALETTE_FOR_SNES),
        "runtime_and_streamed_map16_pairs": len(pair_list),
        "variant_pairs": len(pair_list),
        "variant_tiles": unique_variant_count,
        "duplicate_variants_removed": len(pair_list) - unique_variant_count,
        "genesis_tile_end_exclusive": 272 + unique_variant_count,
        "player_palette_rgb333_indices_1_15": [f"{color:03X}" for color in player_colors],
        "palette_rgb333": [[f"{color:03X}" for color in palette] for palette in target_palettes],
        "weighted_squared_rgb333_error": total_error,
        "pixels_converted": sum(64 for _ in pair_list),
    }, indent=2) + "\n", encoding="utf-8")
    print(f"Generadas {len(pair_list)} variantes para los mapas SNES capturados; 4096 celdas por plano.")
    print(f"Fin del rango de tiles: {272 + unique_variant_count} / 2048; error RGB333 ponderado: {total_error}.")
    print("Bancos Genesis RGB333:")
    for bank, palette in enumerate(target_palettes):
        print(f"  {bank}: " + " ".join(f"{color:03X}" for color in palette))


if __name__ == "__main__":
    main()
