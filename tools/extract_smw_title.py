"""Exporta "Nintendo Presents", la pantalla de título y los menús de SMW para la Genesis (modo H32,
256x224, igual que el SNES).

Fuente: capturas del SNES en tools/emulators/title/ (snes_run.py sobre ../smw/smw.sfc):
  presents.png       cuadro 100: "- Nintendo - Presents"
  title_layer3.png   cuadro 340: título con el círculo aún cerrado; solo se ve la capa 3 (logo,
                     marco de madera y "(c) 1990,1991 Nintendo")
  title_full.png     cuadro 403: círculo abierto del todo (capa 3 + paisaje)
  file_*.png         elegir partida: cursor en MARIO A/B/C/ERASE DATA (0-3) y apagado (off)
  players_*.png      1 PLAYER GAME / 2 PLAYER GAME (0-1) y cursor apagado (off)

Capas en la Genesis:
  plano A: la capa 3 del SNES (lo que se ve con el círculo cerrado) y los textos de los menús. Un
           píxel es de esta capa si se ve en title_layer3.png, si es negro en title_full.png (el
           paisaje nunca es negro puro) o si en un menú difiere de title_full.png.
  plano B: el paisaje (title_full.png); el círculo lo tapa con negro en tiempo de ejecución.

Genera src/generated/smw_title.c e inc/smw_title.h.
Uso, desde genesis/: python tools/extract_smw_title.py
"""
from pathlib import Path

from PIL import Image

GENESIS = Path(__file__).resolve().parents[1]
SRC = GENESIS / "tools/emulators/title"
W, H = 32, 28
BLACK = 0x000
OVERLAY_SCREENS = ["presents", "title", "file_off", "file_0", "file_1", "file_2", "file_3",
                   "players_off", "players_0", "players_1"]


# kUpdateHDMAWindowBuffer_CircleHDMAData (smw_00.c)
CIRCLE = [
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xfe, 0xfe, 0xfe, 0xfe,
    0xfd, 0xfd, 0xfd, 0xfd, 0xfc, 0xfc, 0xfc, 0xfb, 0xfb, 0xfb, 0xfa, 0xfa, 0xf9, 0xf9, 0xf8, 0xf8,
    0xf7, 0xf7, 0xf6, 0xf6, 0xf5, 0xf5, 0xf4, 0xf3, 0xf3, 0xf2, 0xf1, 0xf1, 0xf0, 0xef, 0xee, 0xee,
    0xed, 0xec, 0xeb, 0xea, 0xe9, 0xe9, 0xe8, 0xe7, 0xe6, 0xe5, 0xe4, 0xe3, 0xe2, 0xe1, 0xdf, 0xde,
    0xdd, 0xdc, 0xdb, 0xda, 0xd8, 0xd7, 0xd6, 0xd5, 0xd3, 0xd2, 0xd0, 0xcf, 0xcd, 0xcc, 0xca, 0xc9,
    0xc7, 0xc6, 0xc4, 0xc2, 0xc1, 0xbf, 0xbd, 0xbb, 0xb9, 0xb7, 0xb6, 0xb4, 0xb1, 0xaf, 0xad, 0xab,
    0xa9, 0xa7, 0xa4, 0xa2, 0x9f, 0x9d, 0x9a, 0x97, 0x95, 0x92, 0x8f, 0x8c, 0x89, 0x86, 0x82, 0x7f,
    0x7b, 0x78, 0x74, 0x70, 0x6c, 0x67, 0x63, 0x5e, 0x59, 0x53, 0x4d, 0x46, 0x3f, 0x37, 0x2d, 0x1f,
]
CIRCLE_STEPS = 0xEC // 4  # GameMode06: el radio crece de 4 en 4 hasta $EC


def circle_width(s, d):
    """UpdateHDMAWindowBuffer_00CC14: media anchura de la línea a d del centro, o None si va tapada"""
    if d >= s:
        return None
    return (CIRCLE[((d << 8) // s) >> 1] * s) >> 8


def gcolor(rgb):
    r, g, b = (round(v * 7 / 255) for v in rgb)
    return (b << 9) | (g << 5) | (r << 1)


def load(name):
    im = Image.open(SRC / f"{name}.png").convert("RGB")
    assert im.size == (256, 224), name
    return [[gcolor(im.getpixel((x, y))) for x in range(256)] for y in range(224)]


def cells(pixels):
    """Rejilla 32x28 de teselas; cada tesela, 64 colores (None = transparente)"""
    return [[tuple(pixels[ty * 8 + y][tx * 8 + x] for y in range(8) for x in range(8))
             for tx in range(W)] for ty in range(H)]


def main():
    full = load("title_full")
    layer3 = load("title_layer3")

    def overlay(state):
        out = []
        for y in range(224):
            row = []
            for x in range(256):
                own = state[y][x] if state is not None else full[y][x]
                is_ovl = layer3[y][x] != BLACK or full[y][x] == BLACK or (state is not None and state[y][x] != full[y][x])
                row.append(own if is_ovl else None)
            out.append(row)
        return out

    presents = load("presents")
    screens = {"presents": [[c if c != BLACK else None for c in row] for row in presents]}
    screens["title"] = overlay(None)
    for name in OVERLAY_SCREENS[2:]:
        screens[name] = overlay(load(name))
    # Lo que el logo/marco tapa siempre no hace falta en el paisaje: se rellena con un color vecino
    # de la misma tesela para no gastar colores del paisaje en el logo
    base = screens["title"]
    background = [row[:] for row in full]
    for ty in range(H):
        for tx in range(W):
            pts = [(tx * 8 + x, ty * 8 + y) for y in range(8) for x in range(8)]
            free = [background[y][x] for x, y in pts if base[y][x] is None]
            fill = max(set(free), key=free.count) if free else BLACK
            for x, y in pts:
                if base[y][x] is not None:
                    background[y][x] = fill

    # Paletas: 0 para el plano A (con transparente), 1-3 para el paisaje (todas con negro para el círculo)
    ovl_colors = sorted({c for s in screens.values() for row in s for c in row if c is not None})
    assert len(ovl_colors) <= 15, f"el plano A usa {len(ovl_colors)} colores"
    palettes = [[None] + ovl_colors]
    bg_tiles = cells(background)
    sets = sorted({frozenset(t) | {BLACK} for row in bg_tiles for t in row}, key=len, reverse=True)
    bg_pals = []
    for s in sets:
        for p in bg_pals:
            if s <= p:
                break
        else:
            fits = [p for p in bg_pals if len(p | s) <= 15]
            if fits:
                min(fits, key=lambda p: len(p | s) - len(p)).update(s)
            else:
                bg_pals.append(set(s))
    assert len(bg_pals) <= 3, f"el paisaje necesita {len(bg_pals)} paletas"
    for p in bg_pals:
        palettes.append([None] + sorted(p))

    tiles, tile_index = [], {}

    def add_tile(words):
        key = tuple(words)
        if key not in tile_index:
            tile_index[key] = len(tiles)
            tiles.append(key)
        return tile_index[key]

    def encode(cell, pal):
        lut = {c: i for i, c in enumerate(palettes[pal]) if c is not None}
        words = []
        for y in range(8):
            w = 0
            for x in range(8):
                c = cell[y * 8 + x]
                w = (w << 4) | (0 if c is None else lut[c])
            words.append(w)
        return words

    add_tile([0] * 8)  # tesela 0: vacía
    maps = {}
    for name in OVERLAY_SCREENS:
        m = []
        for row in cells(screens[name]):
            for cell in row:
                m.append(add_tile(encode(cell, 0)) if any(c is not None for c in cell) else 0)
        maps[name] = m
    bg_map = []
    for row in bg_tiles:
        for cell in row:
            pal = next(i for i, p in enumerate(palettes) if i and set(cell) <= set(p[1:]))
            bg_map.append((pal << 13) | add_tile(encode(cell, pal)))

    flat_pal = []
    black_index = []
    for p in palettes + [[None]] * (4 - len(palettes)):
        black_index.append(p.index(BLACK) if BLACK in p else 0)
        flat_pal += [0 if c is None else c for c in p] + [0] * (16 - len(p))

    c = ['/* Generado por tools/extract_smw_title.py. No editar. */', '#include "smw_title.h"', '',
         'const u32 smwTitleTiles[SMW_TITLE_TILE_COUNT * 8] = {']
    for t in tiles:
        c.append('    ' + ', '.join(f'0x{w:08X}' for w in t) + ',')
    c += ['};', '', 'const u16 smwTitlePalette[64] = {']
    for i in range(0, 64, 16):
        c.append('    ' + ', '.join(f'0x{v:03X}' for v in flat_pal[i:i + 16]) + ',')
    c += ['};', '', 'const u8 smwTitleBlackIndex[4] = { ' + ', '.join(map(str, black_index)) + ' };', '',
          '/* Plano A (paleta 0): índice de tesela por celda, una pantalla por SmwTitleScreen */',
          'const u16 smwTitleOverlayMaps[SMW_TITLE_SCREEN_COUNT][32 * 28] = {']
    for name in OVERLAY_SCREENS:
        c.append(f'    {{ /* {name} */')
        m = maps[name]
        for i in range(0, len(m), 16):
            c.append('        ' + ', '.join(str(v) for v in m[i:i + 16]) + ',')
        c.append('    },')
    c += ['};', '', '/* Plano B: paleta << 13 | tesela */', 'const u16 smwTitleBackgroundMap[32 * 28] = {']
    for i in range(0, len(bg_map), 16):
        c.append('    ' + ', '.join(f'0x{v:04X}' for v in bg_map[i:i + 16]) + ',')
    c += ['};', '']

    # El círculo (GameMode06) precalculado para cada radio 0, 4, ..., $EC: mapa del plano B ya con los
    # atributos VDP y las teselas del borde, con el paisaje tapado de negro fuera de la ventana de
    # cada línea (UpdateHDMAWindowBuffer_KeyholeEntry, centro 128,112)
    tile_base = 16                       # TILE_USER_INDEX de SGDK
    black_tile = tile_base + len(tiles)  # tesela negra (paleta 1)
    edge_base = black_tile + 1
    black_attr = (1 << 13) | black_tile
    step_tiles, step_start, step_maps, max_edges = [], [], [], 0
    for step in range(CIRCLE_STEPS + 1):
        rad = step * 4
        spans = [None] * 224
        for d in range(1, 113):
            w = circle_width(rad, d) if rad else None
            span = None if w is None else (max(0, 128 - w), min(255, 128 + w))
            spans[112 - d] = span
            spans[111 + d] = span
        step_start.append(len(step_tiles))
        m = []
        edges = 0
        for ty in range(H):
            for tx in range(W):
                src = bg_map[ty * W + tx]
                pal, idx = src >> 13, src & 0x1FFF
                x0, x1 = tx * 8, tx * 8 + 7
                lines = spans[ty * 8:ty * 8 + 8]
                if all(sp and sp[0] <= x0 and sp[1] >= x1 for sp in lines):
                    m.append((pal << 13) | (tile_base + idx))
                elif all(sp is None or sp[1] < x0 or sp[0] > x1 for sp in lines):
                    m.append(black_attr)
                else:
                    bk = palettes[pal].index(BLACK) * 0x11111111
                    out = []
                    for y, sp in enumerate(lines):
                        keep = 0
                        if sp and sp[0] <= x1 and sp[1] >= x0:
                            a, b = max(sp[0], x0) - x0, min(sp[1], x1) - x0
                            for px in range(a, b + 1):
                                keep |= 0xF << (28 - 4 * px)
                        out.append((tiles[idx][y] & keep) | (bk & ~keep & 0xFFFFFFFF))
                    step_tiles.append(tuple(out))
                    m.append((pal << 13) | (edge_base + edges))
                    edges += 1
        max_edges = max(max_edges, edges)
        step_maps.append(m)
    step_start.append(len(step_tiles))
    c += ['/* Círculo: teselas del borde de cada paso (desde smwTitleCircleTileStart[paso]) */',
          f'const u32 smwTitleCircleTiles[{len(step_tiles)} * 8] = {{']
    for t in step_tiles:
        c.append('    ' + ', '.join(f'0x{w:08X}' for w in t) + ',')
    c += ['};', '', f'const u16 smwTitleCircleTileStart[SMW_TITLE_CIRCLE_STEPS + 2] = {{ ' + ', '.join(map(str, step_start)) + ' };', '',
          '/* Círculo: mapa del plano B (atributos VDP listos) de cada paso; paso n = radio 4*n */',
          'const u16 smwTitleCircleMaps[SMW_TITLE_CIRCLE_STEPS + 1][32 * 28] = {']
    for m in step_maps:
        c.append('    {')
        for i in range(0, len(m), 16):
            c.append('        ' + ', '.join(f'0x{v:04X}' for v in m[i:i + 16]) + ',')
        c.append('    },')
    c += ['};', '']

    enum = ',\n    '.join('SMW_TITLE_' + n.upper() for n in OVERLAY_SCREENS)
    h = ['/* Generado por tools/extract_smw_title.py. No editar. */', '#ifndef SMW_TITLE_H', '#define SMW_TITLE_H', '',
         '#include <genesis.h>', '', f'#define SMW_TITLE_TILE_COUNT {len(tiles)}',
         f'#define SMW_TITLE_SCREEN_COUNT {len(OVERLAY_SCREENS)}',
         f'#define SMW_TITLE_CIRCLE_STEPS {CIRCLE_STEPS} /* pasos del círculo: radio 4*n, n = 0..STEPS */',
         '#define SMW_TITLE_TILE_BASE 16 /* TILE_USER_INDEX: los mapas del círculo ya lo llevan sumado */',
         '#define SMW_TITLE_BLACK_TILE (SMW_TITLE_TILE_BASE + SMW_TITLE_TILE_COUNT)',
         '#define SMW_TITLE_EDGE_TILE_BASE (SMW_TITLE_BLACK_TILE + 1)', '',
         f'typedef enum {{\n    {enum}\n}} SmwTitleScreen;', '',
         'extern const u32 smwTitleTiles[SMW_TITLE_TILE_COUNT * 8];',
         'extern const u16 smwTitlePalette[64];',
         '/* Índice del negro en cada paleta (para tapar el paisaje fuera del círculo) */',
         'extern const u8 smwTitleBlackIndex[4];',
         'extern const u16 smwTitleOverlayMaps[SMW_TITLE_SCREEN_COUNT][32 * 28];',
         'extern const u16 smwTitleBackgroundMap[32 * 28];',
         'extern const u32 smwTitleCircleTiles[];',
         'extern const u16 smwTitleCircleTileStart[SMW_TITLE_CIRCLE_STEPS + 2];',
         'extern const u16 smwTitleCircleMaps[SMW_TITLE_CIRCLE_STEPS + 1][32 * 28];', '', '#endif', '']
    (GENESIS / "src/generated/smw_title.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_title.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print(f"círculo: {len(step_tiles)} teselas de borde (máximo {max_edges} por paso)")
    print(f"{len(tiles)} teselas, paletas: plano A {len(ovl_colors)} colores, paisaje {[len(p) for p in bg_pals]}")


if __name__ == "__main__":
    main()
