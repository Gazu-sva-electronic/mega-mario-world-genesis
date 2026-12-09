"""Exporta la barra de estado del SNES (capa 3) para la Genesis.

Fuente: volcados del SNES en el cuadro 3600 del recorrido walk_snes_first_level (tools/emulators/hud/):
snes_vram_3600.bin (VRAM: teselas de la capa 3 en la palabra $4000, 2 bpp) y snes_cgram_3600.bin
(colores). Las filas salen de smw_00.c: kStatusBarTilemap_TopRow / SecondRow / SomeRow
(InitializeStatusBarTilemap) y lo que UpdateStatusBarCounters escribe en cada casilla.

En la Genesis la barra va en el plano window (filas 0-3, fijo) y la fila 4 (el fondo de la caja de
reserva) en un sprite de 4x1 teselas, para no tapar la capa 1 debajo. Todos los colores van en la paleta
2: los que ya tiene el nivel se reutilizan y los demás van en sus casillas libres (12-15).

Genera src/generated/smw_hud.c e inc/smw_hud.h. Uso, desde genesis/: python tools/extract_smw_hud.py
"""
import re
import struct
from pathlib import Path

GENESIS = Path(__file__).resolve().parents[1]
SMW = GENESIS.parent / "smw/src/smw_00.c"
VRAM = GENESIS / "tools/emulators/hud/snes_vram_3600.bin"
CGRAM = GENESIS / "tools/emulators/hud/snes_cgram_3600.bin"
PALETTES = GENESIS / "src/generated/smw105_genesis_palettes.c"
GEN_PAL = 2
FREE_SLOTS = [12, 13, 14, 15]   # casillas de la paleta 2 que no usa ninguna tesela del nivel
BG3_CHR = 0x4000 * 2            # BG34NBA = 4


def c_array(src, name, typ=r"uint8|uint16"):
    b = src[src.index(name):]
    b = b[b.index("{") + 1:b.index("}")]
    return [int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", b)]


def gcolor(c):
    r, g, b = (c & 31) * 255 // 31, ((c >> 5) & 31) * 255 // 31, ((c >> 10) & 31) * 255 // 31
    r, g, b = (round(v * 7 / 255) for v in (r, g, b))
    return (b << 9) | (g << 5) | (r << 1)


def snes_tile(vram, t):
    d = vram[BG3_CHR + t * 16:][:16]
    return [[((d[y * 2] >> (7 - x)) & 1) | (((d[y * 2 + 1] >> (7 - x)) & 1) << 1) for x in range(8)] for y in range(8)]


def main():
    src = SMW.read_text(encoding="utf-8")
    second = c_array(src, "kStatusBarTilemap_SecondRow[")
    top = c_array(src, "kStatusBarTilemap_TopRow[")
    bottom = c_array(src, "kStatusBarTilemap_SomeRow[")
    bonus = c_array(src, "kUpdateStatusBarCounters_BonusStarCounterNumberTiles[")
    luigi = c_array(src, "kUpdateStatusBarCounters_DATA_008DF5[")
    vram = VRAM.read_bytes()
    cg = struct.unpack("<256H", CGRAM.read_bytes())
    pal = c_array(PALETTES.read_text(encoding="utf-8"), "smw105GenesisPalettes")[GEN_PAL * 16:GEN_PAL * 16 + 16]

    # casillas de misc_status_bar_tilemap: 0-27 fila 2 (columnas 2-29), 28-54 fila 3 (columnas 3-29)
    attrs = [second[i * 2 + 1] for i in range(55)]
    base = [second[i * 2] for i in range(55)]
    digits = list(range(10)) + [0xFC]
    cand = {i: {base[i]} for i in range(55)}
    for i in (26, 27, 29, 30, 44, 45, 46) + tuple(range(48, 54)):
        cand[i] |= set(digits)
    for i in (10, 11, 37, 38):
        cand[i] |= set(bonus) | {0xFC}
    for i in range(6, 10):
        cand[i] |= {0x2E, 0xFC}
    for i in range(5):
        cand[i] |= set(luigi)

    # colores: SNES (paleta capa 3, color 1-3) -> casilla de la paleta 2 de la Genesis
    slots = {}
    free = list(FREE_SLOTS)
    def slot_for(color):
        g = gcolor(color)
        if g in pal[1:12]:
            return pal.index(g, 1)
        if g not in slots:
            slots[g] = free.pop(0)
        return slots[g]

    tiles, index = [], {}   # (tesela SNES, paleta SNES) -> tesela Genesis
    def genesis_tile(t, p, flip=0):
        key = (t, p, flip)
        if key in index:
            return index[key]
        px = snes_tile(vram, t)
        if flip & 1:
            px = [row[::-1] for row in px]
        if flip & 2:
            px = px[::-1]
        cmap = [0] + [slot_for(cg[p * 4 + c]) for c in (1, 2, 3)]
        words = []
        for row in px:
            w = 0
            for v in row:
                w = (w << 4) | cmap[v]
            words.append(w)
        index[key] = len(tiles)
        tiles.append(words)
        return index[key]

    def attr(a, gt):
        # vhopppcc del SNES -> bits de la Genesis (prioridad, paleta, flips) + tesela, sin la base de VRAM
        return (0x8000 if a & 0x20 else 0) | (GEN_PAL << 13) | (0x1000 if a & 0x80 else 0) | (0x0800 if a & 0x40 else 0) | gt

    blank = genesis_tile(0xFC, 6)
    # tabla por casilla: para cada número de tesela posible, el atributo listo
    lookup = {}
    for i in range(55):
        p = (attrs[i] >> 2) & 7
        for t in sorted(cand[i]):
            lookup[(i, t)] = attr(attrs[i], genesis_tile(t, p))
    # filas fijas 1 y 4 (caja de reserva, columnas 14-17) y fila 4 en sprite con los flips ya hechos
    top_attrs = [attr(top[i * 2 + 1], genesis_tile(top[i * 2], (top[i * 2 + 1] >> 2) & 7)) for i in range(4)]
    sprite_first = len(tiles)
    for i in range(4):
        a = bottom[i * 2 + 1]
        t = bottom[i * 2]
        key = (t, (a >> 2) & 7, ((a >> 6) & 1) | ((a >> 7) << 1) | 4)
        px = snes_tile(vram, t)
        if a & 0x40:
            px = [row[::-1] for row in px]
        if a & 0x80:
            px = px[::-1]
        cmap = [0] + [slot_for(cg[((a >> 2) & 7) * 4 + c]) for c in (1, 2, 3)]
        tiles.append([int(''.join('%X' % cmap[v] for v in row), 16) for row in px])

    used_tiles = sorted({t for (_, t) in lookup})
    c = ['/* Generado por tools/extract_smw_hud.py. No editar. */', '#include "smw_hud.h"', '',
         f'const u32 smwHudTiles[SMW_HUD_TILE_COUNT * 8] = {{']
    for t in tiles:
        c.append('    ' + ', '.join(f'0x{w:08X}' for w in t) + ',')
    c += ['};', '']
    c += ['/* Casilla de misc_status_bar_tilemap: número de tesela SNES que tiene al empezar (fila 2: 0-27, fila 3: 28-54) */',
          'const u8 smwHudInitial[SMW_HUD_CELLS] = { ' + ', '.join(f'0x{v:02X}' for v in base) + ' };', '']
    # atributo por casilla y tesela: tabla compacta (casilla, tesela) -> atributo, buscada por casilla
    c += ['/* Por casilla: atributo Genesis (sin la base de VRAM) de cada tesela SNES que puede tener; 0 = no */',
          'const u16 smwHudCellAttr[SMW_HUD_CELLS][SMW_HUD_GLYPHS] = {']
    glyphs = used_tiles
    for i in range(55):
        c.append('    { ' + ', '.join(f'0x{lookup.get((i, t), 0):04X}' for t in glyphs) + ' },')
    c += ['};', '', 'const u8 smwHudGlyphOf[256] = {']
    gof = [0xFF] * 256
    for k, t in enumerate(glyphs):
        gof[t] = k
    for r in range(0, 256, 16):
        c.append('    ' + ', '.join(f'0x{v:02X}' for v in gof[r:r + 16]) + ',')
    c += ['};', '',
          'const u16 smwHudTopRow[4] = { ' + ', '.join(f'0x{v:04X}' for v in top_attrs) + ' };',
          f'const u16 smwHudPaletteSlots[SMW_HUD_PALETTE_SLOTS][2] = {{ ' + ', '.join(f'{{ {GEN_PAL * 16 + s}, 0x{g:03X} }}' for g, s in slots.items()) + ' };',
          'const u8 smwHudBonusDigits[20] = { ' + ', '.join(f'0x{v:02X}' for v in bonus) + ' };',
          'const u8 smwHudLuigiName[5] = { ' + ', '.join(f'0x{v:02X}' for v in luigi) + ' };', '']
    h = ['/* Generado por tools/extract_smw_hud.py. No editar. */', '#ifndef SMW_HUD_H', '#define SMW_HUD_H', '',
         '#include <genesis.h>', '',
         f'#define SMW_HUD_TILE_COUNT {len(tiles)}',
         f'#define SMW_HUD_BOX_SPRITE_TILE {sprite_first} /* 4 teselas: fondo de la caja de reserva (fila 4) */',
         '#define SMW_HUD_CELLS 55',
         f'#define SMW_HUD_GLYPHS {len(glyphs)}',
         f'#define SMW_HUD_PALETTE_SLOTS {len(slots)}',
         f'#define SMW_HUD_PALETTE {GEN_PAL}', '',
         'extern const u32 smwHudTiles[SMW_HUD_TILE_COUNT * 8];',
         'extern const u8 smwHudInitial[SMW_HUD_CELLS];',
         'extern const u16 smwHudCellAttr[SMW_HUD_CELLS][SMW_HUD_GLYPHS];',
         'extern const u8 smwHudGlyphOf[256];',
         'extern const u16 smwHudTopRow[4];',
         'extern const u16 smwHudPaletteSlots[SMW_HUD_PALETTE_SLOTS][2];',
         'extern const u8 smwHudBonusDigits[20];',
         'extern const u8 smwHudLuigiName[5];', '', '#endif', '']
    (GENESIS / "src/generated/smw_hud.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_hud.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print(f"{len(tiles)} teselas, {len(glyphs)} glifos, colores nuevos {[(s, hex(g)) for g, s in slots.items()]}")


if __name__ == "__main__":
    main()
