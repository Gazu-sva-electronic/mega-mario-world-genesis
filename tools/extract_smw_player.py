#!/usr/bin/env python3
"""Export small and big Mario pose graphics from GFX32 and the decomp pose tables."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DECOMP = ROOT / "smw"
GENESIS = ROOT / "genesis"
GFX_COUNT = 0x83      # kPlayerGFXRt_*Index: 0-$45 pequeño (y poses comunes), $46-$82 grande
POSE_XY_COUNT = 0x47  # poses 0-$46 ($46: Mario grande de pie al crecer)


def table(source: str, name: str, count: int) -> list[int]:
    match = re.search(re.escape(name) + r"\[\d+\]\s*=\s*\{([^}]*)\}", source, re.S)
    if not match:
        raise ValueError(f"Could not find source table {name}")
    values = [int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]+)", match.group(1))]
    if len(values) != count:
        raise ValueError(f"{name}: expected {count} values, found {len(values)}")
    return values


def snes_to_genesis(tile: bytes) -> bytes:
    """Convert one original 8x8 SNES 4bpp planar tile to SGDK packed pixels."""
    if len(tile) != 32:
        raise ValueError("SMW sprite tile must contain 32 SNES 4bpp bytes")
    result = bytearray()
    for y in range(8):
        p0 = tile[y * 2]
        p1 = tile[y * 2 + 1]
        p2 = tile[16 + y * 2]
        p3 = tile[17 + y * 2]
        for x in range(0, 8, 2):
            bit = 7 - x
            left = ((p0 >> bit) & 1) | (((p1 >> bit) & 1) << 1)
            left |= (((p2 >> bit) & 1) << 2) | (((p3 >> bit) & 1) << 3)
            right = ((p0 >> (bit - 1)) & 1) | (((p1 >> (bit - 1)) & 1) << 1)
            right |= (((p2 >> (bit - 1)) & 1) << 2) | (((p3 >> (bit - 1)) & 1) << 3)
            result.append((left << 4) | right)
    return bytes(result)


def pointer_offset(index: int) -> int:
    return ((index & 0xF7) << 6) | (0x4000 if index & 8 else 0)


def is_dynamic(tile: int) -> bool:
    """Teselas que UploadPlayerGFX sube cada cuadro: $00-$09 y $10-$19."""
    return tile < 0x20 and (tile & 0x0F) < 0x0A


def signed16(value: int) -> int:
    return value - 0x10000 if value & 0x8000 else value


def rgb333(color: int) -> int:
    red = color & 0x1F
    green = (color >> 5) & 0x1F
    blue = (color >> 10) & 0x1F
    return (((red * 7 + 15) // 31) << 1) | (((green * 7 + 15) // 31) << 5) | (((blue * 7 + 15) // 31) << 9)


def words(values: list[int], columns: int = 4) -> str:
    rows = []
    for start in range(0, len(values), columns):
        rows.append("    " + ", ".join(f"0x{v:08X}" for v in values[start : start + columns]) + ",")
    return "\n".join(rows)


def main() -> None:
    sys.path.insert(0, str(DECOMP / "assets"))
    import util  # pylint: disable=import-outside-toplevel
    import struct  # pylint: disable=import-outside-toplevel

    util.load_rom(str((DECOMP / "smw.sfc").resolve()))
    source = (DECOMP / "src" / "smw_00.c").read_text(encoding="utf-8")
    head = util.get_bytes(0xE00C, GFX_COUNT)
    body = util.get_bytes(0xE0CC, GFX_COUNT)
    tile_offsets = table(source, "kPlayerGFXRt_TilesIndex", 192)
    tiles = table(source, "kPlayerGFXRt_Tiles", 50)
    pose_x_index = table(source, "kPlayerGFXRt_PlayerXYDispIndexIndex", 70) + [0]  # $46: el byte siguiente en la ROM
    pose_xy_index = table(source, "kPlayerGFXRt_PlayerXYDispIndex", 28)
    x_disp = table(source, "kPlayerGFXRt_XDisp", 114)
    y_disp = table(source, "kPlayerGFXRt_YDisp", 114)
    gfx32 = bytes(util.decomp(0x80000 | util.get_word(0xB8D8), util.get_byte))
    vram = (GENESIS / "tools/emulators/hud/snes_vram_3600.bin").read_bytes()

    # Teselas 8x8 fijas de la VRAM de sprites ($0A-$0D, $1A, $1B, $20-$23, $30-$33, $7E): manos y pies
    # de algunas poses de Mario grande. Las $00-$09/$10-$19 son las que se suben cada cuadro.
    extra = sorted({t for g in range(GFX_COUNT) for t in tiles[tile_offsets[g] + 2:tile_offsets[g] + 4]
                    if t < 0x80 and not is_dynamic(t)})
    extra_words = []
    for t in extra:
        packed = snes_to_genesis(vram[0xC000 + t * 32:0xC000 + t * 32 + 32])
        extra_words += [int.from_bytes(packed[i:i + 4], "big") for i in range(0, 32, 4)]

    gfx_patterns: list[list[int]] = []
    gfx_parts: list[list[int]] = []
    for gfx in range(GFX_COUNT):
        snes_chunks = []
        for pointer in (head[gfx], body[gfx]):
            offset = pointer_offset(pointer)
            # SMW's 16x16 OAM pieces use SNES 8x8 tile indices laid out in
            # 16-tile rows: top row is n,n+1; bottom row is n+16,n+17.
            source_offsets = (offset, offset + 32, offset + 512, offset + 544)
            if source_offsets[-1] + 32 > len(gfx32):
                snes_chunks.append([bytes(32)] * 4)  # sin dibujo en GFX32 (capa...)
                continue
            snes_chunks.append([
                snes_to_genesis(gfx32[tile_offset : tile_offset + 32])
                for tile_offset in source_offsets
            ])
        # SNES 16x16 graphics are stored as TL, TR, BL, BR; the Genesis VDP wants TL, BL, TR, BR.
        chunks = []
        for piece in snes_chunks:
            chunks.extend((piece[0], piece[2], piece[1], piece[3]))
        packed = b"".join(chunks)
        gfx_patterns.append([int.from_bytes(packed[i : i + 4], "big") for i in range(0, len(packed), 4)])
        # kPlayerGFXRt_Tiles: piezas 0 y 1 de 16x16 (0 = cabeza, 2 = cuerpo), 2 y 3 de 8x8
        parts = []
        for part in range(4):
            t = tiles[tile_offsets[gfx] + part]
            if t & 0x80:
                parts.append(0xFF)
            elif part < 2:
                parts.append(t >> 1)
            elif is_dynamic(t):
                parts.append(0xFE)  # tesela subida: la de arriba a la izquierda del cuerpo
            else:
                parts.append(extra.index(t))
        gfx_parts.append(parts)

    # Desplazamientos por pose (no por gráfico): kPlayerGFXRt_PlayerXYDispIndex[facing | IndexIndex[pose]]
    pose_xy = []
    for pose in range(POSE_XY_COUNT):
        facings = []
        for facing in range(2):
            xy = pose_xy_index[pose_x_index[pose] + facing]
            facings.append([(signed16(x_disp[(xy + part * 2) >> 1]), signed16(y_disp[(xy + part * 2) >> 1]))
                            for part in range(4)])
        pose_xy.append(facings)

    # kPlayerGFXRt_PalettePointers: 0 normal, 6 fuego, 4-7 estrella. Los índices 1-5 de la paleta 8 del
    # SNES (blanco, negro, marrones) no vienen de la ROM sino de CGRAM $81-$85: se toman de la captura.
    cgram = struct.unpack("<256H", (GENESIS / "tools/emulators/snes_yi1_cgram_3600.bin").read_bytes())
    fixed = [0] + [rgb333(cgram[0x81 + i]) for i in range(5)]
    palettes = [fixed + [rgb333(c) for c in util.get_words(ptr, 10)]
                for ptr in (0xB2C8, 0xB2DC, 0xB2C8, 0xB2DC, 0xB2C8, 0xB2DC, 0xB2F0, 0xB304)]
    # La casilla 7 no la usa ningún dibujo de Mario: lleva el naranja de la moneda y la bola de fuego
    # (tools/extract_smw_items.py), que no caben en otra paleta
    for pal in palettes:
        pal[7] = 0x08E

    header = [
        "/* Generated by tools/extract_smw_player.py from GFX32 and the pose tables in smw/src/smw_00.c. */",
        "#ifndef SMW_PLAYER_H",
        "#define SMW_PLAYER_H",
        "#include <genesis.h>",
        f"#define SMW_PLAYER_GFX_COUNT {GFX_COUNT}     /* 0-$45 pequeño, $46-$82 grande y fuego */",
        f"#define SMW_PLAYER_POSE_XY_COUNT {POSE_XY_COUNT}",
        f"#define SMW_PLAYER_EXTRA_COUNT {len(extra)}",
        "#define SMW_PLAYER_PART_NONE 0xFF",
        "#define SMW_PLAYER_PART_BODY_TILE 0xFE",
        "extern const u32 smwPlayerPoseTiles[SMW_PLAYER_GFX_COUNT][64];",
        "extern const u8 smwPlayerGfxParts[SMW_PLAYER_GFX_COUNT][4];",
        "extern const s8 smwPlayerPoseXY[SMW_PLAYER_POSE_XY_COUNT][2][4][2];",
        "extern const u32 smwPlayerExtraTiles[SMW_PLAYER_EXTRA_COUNT * 8];",
        "extern const u16 smwPlayerPalettes[8][16];",
        "#define smwPlayerPalette (smwPlayerPalettes[0])",
        "#endif",
        "",
    ]
    c_source = ['#include "smw_player.h"', "", "const u32 smwPlayerPoseTiles[SMW_PLAYER_GFX_COUNT][64] = {"]
    for pattern in gfx_patterns:
        c_source.append("{")
        c_source.append(words(pattern))
        c_source.append("},")
    c_source += ["};", "", "const u8 smwPlayerGfxParts[SMW_PLAYER_GFX_COUNT][4] = {"]
    for i in range(0, GFX_COUNT, 4):
        c_source.append("    " + " ".join("{ " + ", ".join(f"0x{v:02X}" for v in p) + " }," for p in gfx_parts[i:i + 4]))
    c_source += ["};", "", "const s8 smwPlayerPoseXY[SMW_PLAYER_POSE_XY_COUNT][2][4][2] = {"]
    for facings in pose_xy:
        c_source.append("    { " + ", ".join("{ " + ", ".join(f"{{ {x}, {y} }}" for x, y in f) + " }" for f in facings) + " },")
    c_source += ["};", "", f"/* SNES tiles {', '.join(f'${t:02X}' for t in extra)} */",
                 "const u32 smwPlayerExtraTiles[SMW_PLAYER_EXTRA_COUNT * 8] = {", words(extra_words, 8), "};", "",
                 "const u16 smwPlayerPalettes[8][16] = {"]
    for pal in palettes:
        c_source.append("    { " + ", ".join(f"0x{color:03X}" for color in pal) + " },")
    c_source.extend(["};", ""])

    out = GENESIS / "src" / "generated"
    out.mkdir(parents=True, exist_ok=True)
    (GENESIS / "inc" / "smw_player.h").write_text("\n".join(header), encoding="utf-8")
    (out / "smw_player.c").write_text("\n".join(c_source), encoding="utf-8")
    print(f"Exported {GFX_COUNT} Mario graphics, {POSE_XY_COUNT} pose layouts, {len(extra)} extra tiles.")


if __name__ == "__main__":
    main()
