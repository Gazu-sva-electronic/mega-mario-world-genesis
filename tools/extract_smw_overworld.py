"""Exporta el mapa de la isla de Yoshi (overworld del SNES) para la Genesis.

Fuentes (tools/emulators/overworld/, del recorrido de walk_snes_first_level.py / sn_ow.py):
  snes_vram_3000.bin: VRAM con el mapa (Mario en la casa de Yoshi); snes_cgram_3000.bin: colores
  (copia de $0703; los de Mario, que el SNES copia de la ROM, salen de las capturas).
  snes_bgchr_phaseNN.bin: los gráficos de fondo (bytes 0-$7FFF) en cada fase de la animación del agua
  y los letreros. OwTileAnimations cambia cada 8 cuadros y se repite cada 128: la fase que se ve es
  ((counter_global_frames - 1) >> 3) & 15.
  snes_l3map_yi1.bin: mapa de la capa 3 con el nombre "YOSHI'S ISLAND 1" (Mario en YI1).
  snes_ow_2239.png / snes_ow_2247.png: las dos poses del retrato (sub_485A7: PlayerDraw andando).
  snes_paths.json: posiciones $1F17/$1F19 cuadro a cuadro al ir de la casa a YI1 y al volver, y la
  marcha de entrada (OwProcess0C_IntroMarch).

Capas: BG1 mapa $2000 y BG2 $3000 (64x64, gráficos en 0, desplazamiento X $FFEF, Y $FFD8); BG3 mapa
$5000, gráficos $4000, 2 bpp, sin desplazar; BG3 con prioridad por encima de todo. El SNES enseña en la
línea 0 la línea 1 de cada capa: el plano se dibuja con los desplazamientos de la RAM (así las casillas
coinciden con las de la capa 3) y la Genesis lo sube 1 px (desplazamiento vertical 1): la pantalla queda
igual que la del SNES, y los sprites van en su Y de la OAM.
sub_485A7 pone detrás del retrato 16 sprites de la tesela $7E (color crema) en x 24-55, y 7-38: van
metidos en el fondo.

En la Genesis (H32): plano B = todo el fondo (un mapa por fase), sprites = Mario en el mapa (paleta 2),
el humo de la chimenea (paleta 2) y el retrato (paleta 3: sus amarillos no son los de los niveles). Paletas 0 y 1
para el fondo.

Genera src/generated/smw_overworld.c e inc/smw_overworld.h.
Uso, desde genesis/: python tools/extract_smw_overworld.py
"""
import json
import random
import re
import struct
from pathlib import Path

from PIL import Image

GENESIS = Path(__file__).resolve().parents[1]
SRC = GENESIS / "tools/emulators/overworld"
DECOMP = GENESIS.parent / "smw/src/smw_04.c"
SCROLL_X, SCROLL_Y = 0xFFEF, 0xFFD8
PHASES = 16
ROWS = 29                    # con el desplazamiento de 1 px se ven 29 filas del plano
HEIGHT = ROWS * 8
CREAM = 183                  # CGRAM del color de la tesela $7E con la paleta 3 de sprites
BOX = (24, 8, 56, 40)        # x0, y0, x1, y1 en el plano de los 16 sprites de sub_485A7 (pantalla 7-38)
PORTRAIT = (30, 6)           # sprites 122/123 (16x16 cada uno)
LIVES_DIGIT = 0x22           # LoadOverworldLifeCounter: entrada = $39 << 8 | (dígito + $22)
SPRITE_PAL_MARIO = 2         # paleta de sprite de Mario en el mapa (kOwSpriteTilemap, $24xx)
SPRITE_PAL_SMOKE = 0         # OWSpr07_Smoke: $30xx
SMOKE_TILES = (0x28, 0x5F)
BLACK = 0x000
FLASH_CG = 0x6D              # puntos de los niveles: kGlobalPalettes_Flashing[(contador & $1C) >> 2]
FLASH = 0x1000               # marca para ese color (no es un color de la Genesis)


def gcolor(rgb):
    r, g, b = (round(v * 7 / 255) for v in rgb)
    return (b << 9) | (g << 5) | (r << 1)


def rgb(c):
    return ((c & 31) * 255 // 31, ((c >> 5) & 31) * 255 // 31, ((c >> 10) & 31) * 255 // 31)


def c_array(src, name):
    b = src[src.index(name):]
    b = b[b.index("{") + 1:b.index("}")]
    return [int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", b)]


class Snes:
    def __init__(self, vram, cgram):
        self.v = vram
        self.cg = struct.unpack("<256H", cgram)
        self.cache = {}

    def tile(self, chr_word, t, bpp):
        key = (chr_word, t, bpp)
        if key not in self.cache:
            d = self.v[(chr_word * 2 + t * 8 * bpp) & 0xFFFF:][:8 * bpp]
            out = []
            for y in range(8):
                row = []
                for x in range(8):
                    c = 0
                    for p in range(bpp // 2):
                        c |= ((d[p * 16 + y * 2] >> (7 - x)) & 1) << (p * 2)
                        c |= ((d[p * 16 + y * 2 + 1] >> (7 - x)) & 1) << (p * 2 + 1)
                    row.append(c)
                out.append(row)
            self.cache[key] = out
        return self.cache[key]

    def entry(self, map_word, tx, ty):
        scr = (tx >> 5) + ((ty >> 5) << 1)
        a = map_word * 2 + scr * 0x800 + ((ty & 31) * 32 + (tx & 31)) * 2
        return struct.unpack("<H", self.v[a:a + 2])[0]

    def layer(self, map_word, chr_word, bpp, sx, sy, override=None):
        """HEIGHT filas de (índice CGRAM, prioridad) o None; override: {(tx, ty): entrada}"""
        out = [[None] * 256 for _ in range(HEIGHT)]
        for y in range(HEIGHT):
            Y = (y + sy) & 511
            for x in range(256):
                X = (x + sx) & 511
                tx, ty = X >> 3, Y >> 3
                e = (override or {}).get((tx, ty))
                if e is None:
                    e = self.entry(map_word, tx, ty)
                px, py = X & 7, Y & 7
                if e & 0x4000:
                    px = 7 - px
                if e & 0x8000:
                    py = 7 - py
                c = self.tile(chr_word, e & 0x3FF, bpp)[py][px]
                if c:
                    out[y][x] = (((e >> 10) & 7) * (1 << bpp) + c, (e >> 13) & 1)
        return out

    def sprite16(self, entries, pal_override=None):
        """kOwSpriteTilemap: 4 teselas 8x8 (arriba izq, arriba der, abajo izq, abajo der) -> 16x16"""
        img = [[None] * 16 for _ in range(16)]
        for i, e in enumerate(entries):
            t = e & 0x1FF
            pal = (e >> 9) & 7
            tile = self.tile(0x6000 + (0x1000 if t & 0x100 else 0), t & 0xFF, 4)
            for y in range(8):
                for x in range(8):
                    u = 7 - x if e & 0x4000 else x
                    v = 7 - y if e & 0x8000 else y
                    c = tile[v][u]
                    if c:
                        img[(i >> 1) * 8 + y][(i & 1) * 8 + x] = 128 + pal * 16 + c
        return img


def compose(snes, l3_override=None):
    sy = SCROLL_Y & 511
    l1 = snes.layer(0x2000, 0, 4, SCROLL_X & 511, sy)
    l2 = snes.layer(0x3000, 0, 4, SCROLL_X & 511, sy)
    l3 = snes.layer(0x5000, 0x4000, 2, 0, 0, l3_override)
    pic, high = [], []
    for y in range(HEIGHT):
        row, hrow = [], []
        for x in range(256):
            box = (CREAM, 3) if BOX[0] <= x < BOX[2] and BOX[1] <= y < BOX[3] else None
            order = [(l3[y][x], 1), (box, 3), (l1[y][x], 1), (l2[y][x], 1), (l1[y][x], 0), (l2[y][x], 0), (l3[y][x], 0)]
            c, hi = 0, False
            for e, pr in order:
                if e is not None and e[1] == pr:
                    c = e[0]
                    hi = pr == 1  # capa con prioridad alta: taparía a los sprites
                    break
            row.append(FLASH if c == FLASH_CG else gcolor(rgb(snes.cg[c])))
            hrow.append(hi)
        pic.append(row)
        high.append(hrow)
    return pic, high


def cells_of(pic):
    return [tuple(pic[ty * 8 + y][tx * 8 + x] for y in range(8) for x in range(8)) for ty in range(ROWS) for tx in range(32)]


def main():
    vram = bytearray((SRC / "snes_vram_3000.bin").read_bytes())
    cgram = (SRC / "snes_cgram_3000.bin").read_bytes()
    decomp = DECOMP.read_text(encoding="utf-8")
    paths = json.loads((SRC / "snes_paths.json").read_text())

    # Fondo en cada fase
    phase_cells, high_any = [], None
    for p in range(PHASES):
        vram[:0x8000] = (SRC / f"snes_bgchr_phase{p:02d}.bin").read_bytes()
        pic, high = compose(Snes(bytes(vram), cgram))
        phase_cells.append(cells_of(pic))
        if high_any is None:
            high_any = high
    snes = Snes(bytes(vram), cgram)

    # Nombre del nivel (capa 3, fila 4) y vidas: casillas que cambian, con sus variantes
    l3_yi1 = (SRC / "snes_l3map_yi1.bin").read_bytes()
    over_yi1 = {}
    for ty in range(32):
        for tx in range(32):
            e = struct.unpack("<H", l3_yi1[(ty * 32 + tx) * 2:][:2])[0]
            if e != snes.entry(0x5000, tx, ty):
                over_yi1[(tx, ty)] = e
    names = [cells_of(compose(snes)[0]), cells_of(compose(snes, over_yi1)[0])]  # misma fase en los dos
    name_cells = sorted({i for i in range(32 * ROWS) if names[0][i] != names[1][i]})
    lives_at = [(tx, ty) for ty in range(ROWS) for tx in range(32)
                if snes.entry(0x5000, tx, ty) & 0xFF == LIVES_DIGIT + 5 and snes.entry(0x5000, tx, ty) >> 8 == 0x39]
    assert len(lives_at) == 1, lives_at
    (ltx, lty), = lives_at
    lives_entry = snes.entry(0x5000, ltx, lty)
    blank_entry = snes.entry(0x5000, ltx + 1, lty)
    lives0, lives1 = [], []   # casilla de las decenas (o unidades) y la siguiente
    for d in range(10):
        e = (lives_entry & 0xFF00) | (LIVES_DIGIT + d)  # atributo $39 como en el SNES
        lives0.append(cells_of(compose(snes, {(ltx, lty): e})[0])[lty * 32 + ltx])
        lives1.append(cells_of(compose(snes, {(ltx + 1, lty): e})[0])[lty * 32 + ltx + 1])
    lives1.append(names[0][lty * 32 + ltx + 1])
    for p in range(PHASES):
        for i in name_cells + [lty * 32 + ltx, lty * 32 + ltx + 1]:
            assert phase_cells[p][i] == names[0][i], ("las casillas del nombre no se animan", p, i % 32, i // 32)

    # Mario en el mapa: 24 animaciones x 4 cuadros (kOwSpriteTilemap); el humo
    tilemap = c_array(decomp, "kOwSpriteTilemap[192]")
    mario_imgs, mario_pose = [], []
    for k in range(48):
        img = snes.sprite16(tilemap[k * 4:k * 4 + 4])
        key = tuple(tuple(r) for r in img)
        if key not in [tuple(tuple(r) for r in m) for m in mario_imgs]:
            mario_imgs.append(img)
        mario_pose.append([tuple(tuple(r) for r in m) for m in mario_imgs].index(key))
    smoke = []
    for t in SMOKE_TILES:
        tile = snes.tile(0x6000, t, 4)
        smoke.append([[128 + SPRITE_PAL_SMOKE * 16 + c if c else None for c in row] for row in tile])

    # Nada del fondo con prioridad alta donde se dibujan Mario y el humo (los sprites van encima)
    def screen(pos):
        return pos[0] - (SCROLL_X - 0x10000) - 8, pos[1] - (SCROLL_Y - 0x10000) - 14
    spots = [screen(p) for p in paths["yh_to_yi1"] + paths["yi1_to_yh"]] + [screen((0x68, y)) for y in paths["march"]]
    for sx, sy in spots + [(121, 146 - 32)]:
        for y in range(sy + 1, sy + 33):          # Y de la OAM -> línea del plano
            for x in range(sx - 2, sx + 18):
                if 0 <= x < 256 and 0 <= y < HEIGHT and high_any[y][x]:
                    raise SystemExit(f"fondo con prioridad alta bajo un sprite en ({x},{y})")

    # Retrato: dos poses 16x32 sacadas de la pantalla del SNES (todo lo que no es crema)
    # (sus colores no son los de Mario en los niveles: llevan su propia paleta, la 3)
    cream = rgb(snes.cg[CREAM])
    portrait, portrait_pal = [], [None]  # casilla 0 transparente; el negro va en otra
    for name in ("snes_ow_2247.png", "snes_ow_2239.png"):
        shot = Image.open(SRC / name).convert("RGB").load()
        img = []
        for y in range(32):
            row = []
            for x in range(16):
                c = shot[PORTRAIT[0] + x, PORTRAIT[1] + y]
                if max(abs(a - b) for a, b in zip(c, cream)) <= 12:
                    row.append(None)
                    continue
                if gcolor(c) not in portrait_pal:
                    portrait_pal.append(gcolor(c))
                row.append(portrait_pal.index(gcolor(c), 1))
            img.append(row)
        portrait.append(img)

    # Paletas: 0 y 1 para el fondo; 2 para Mario en el mapa y el humo. El negro va en la casilla 0
    # (transparente): el plano B es el de abajo y el color de fondo de la Genesis es ese negro. Los
    # demás colores (22) se reparten en dos paletas de 15 probando varios órdenes.
    all_cells = [c for cells in phase_cells for c in cells] + names[1] + lives0 + lives1
    sets = sorted({frozenset(c) - {BLACK} for c in all_cells}, key=len, reverse=True)
    pals = None
    for attempt in range(2000):
        order = sets if attempt == 0 else random.Random(attempt).sample(sets, len(sets))
        trial = [set(), set()]
        for st in order:
            if any(st <= q for q in trial):
                continue
            fits = [q for q in trial if len(q | st) <= 15]
            if not fits:
                break
            min(fits, key=lambda q: (len(q | st) - len(q), len(q))).update(st)
        else:
            pals = trial
            break
    assert pals, "no caben los colores del fondo en dos paletas"
    bg_pals = [[BLACK] + sorted(q) + [0] * (15 - len(q)) for q in pals]
    flash_cram = [i * 16 + p.index(FLASH) for i, p in enumerate(bg_pals) if FLASH in pals[i]]
    flash_reserve = c_array((GENESIS / "src/generated/smw_flashing_palette.c").read_text(encoding="utf-8"), "smwFlashingYellow")[1]
    assert len(portrait_pal) <= 16, len(portrait_pal)
    portrait_pal = [v or 0 for v in portrait_pal] + [0] * (16 - len(portrait_pal))
    spr_colors = sorted({gcolor(rgb(snes.cg[c])) for img in mario_imgs + smoke for row in img for c in row if c is not None})
    assert len(spr_colors) <= 15, spr_colors
    spr_pal = [0] + spr_colors + [0] * (15 - len(spr_colors))

    tiles, index = [], {}

    def add(words):
        k = tuple(words)
        if k not in index:
            index[k] = len(tiles)
            tiles.append(k)
        return index[k]

    def bg_entry(cell):
        pal = next(i for i, q in enumerate(pals) if set(cell) - {BLACK} <= q)
        lut = {c: i for i, c in enumerate(bg_pals[pal]) if i and c in pals[pal]}
        lut[BLACK] = 0
        words = [int(''.join('%X' % lut[cell[y * 8 + x]] for x in range(8)), 16) for y in range(8)]
        return (pal << 13) | add(words)

    maps = [[bg_entry(c) for c in cells] for cells in phase_cells]
    name_maps = [[bg_entry(names[n][i]) for i in name_cells] for n in range(2)]
    lives0_map = [bg_entry(c) for c in lives0]
    lives1_map = [bg_entry(c) for c in lives1]
    bg_tiles = len(tiles)

    def sprite_words(img, w, h, colour):
        out = []
        for col in range(w):
            for row in range(h):
                for y in range(8):
                    v = 0
                    for x in range(8):
                        c = img[row * 8 + y][col * 8 + x]
                        v = (v << 4) | (0 if c is None else colour(c))
                    out.append(v)
        return out

    spr_lut = lambda c: spr_pal.index(gcolor(rgb(snes.cg[c])), 1)
    mario_words = [sprite_words(m, 2, 2, spr_lut) for m in mario_imgs]
    smoke_words = [sprite_words(s, 1, 1, spr_lut) for s in smoke]
    portrait_words = [sprite_words(p, 2, 4, lambda c: c) for p in portrait]

    def arr(name, ctype, values, per=16, fmt="0x{:04X}"):
        out = [f"const {ctype} {name} = {{"]
        for i in range(0, len(values), per):
            out.append("    " + ", ".join(fmt.format(v) for v in values[i:i + per]) + ",")
        return out + ["};", ""]

    flat = lambda ll: [v for l in ll for v in l]
    smoke_dx = c_array(decomp, "kOWSpr07_Smoke_DATA_04FC26[16]")
    smoke_dy = c_array(decomp, "kOWSpr07_Smoke_DATA_04FC36[16]")
    walk = [paths["yh_to_yi1"], paths["yi1_to_yh"]]
    c = ['/* Generado por tools/extract_smw_overworld.py. No editar. */', '#include "smw_overworld.h"', '']
    c += arr("smwOwTiles[SMW_OW_TILE_COUNT * 8]", "u32", flat(tiles), 8, "0x{:08X}")
    c += ['/* el color que parpadea (CGRAM $6D) va con el primer tono de smwFlashingYellow */']
    c += arr("smwOwPalette[32]", "u16", [flash_reserve if v == FLASH else v for v in flat(bg_pals)], 16, "0x{:03X}")
    c += arr("smwOwFlashCram[SMW_OW_FLASH_COUNT]", "u8", flash_cram, 16, "{}")
    c += arr("smwOwSpritePalette[16]", "u16", spr_pal, 16, "0x{:03X}")
    c += arr("smwOwPortraitPalette[16]", "u16", portrait_pal, 16, "0x{:03X}")
    c += ['/* Plano B en cada fase de la animación: paleta << 13 | tesela (sin la base de VRAM) */']
    c += arr("smwOwMaps[SMW_OW_PHASES][32 * SMW_OW_ROWS]", "u16", flat(maps))
    c += arr("smwOwNameCells[SMW_OW_NAME_CELLS]", "u16", name_cells, 16, "{}")
    c += ['/* 0 = YOSHI\'S HOUSE, 1 = YOSHI\'S ISLAND 1 */']
    c += arr("smwOwNameMaps[2][SMW_OW_NAME_CELLS]", "u16", flat(name_maps))
    c += arr("smwOwLivesFirst[10]", "u16", lives0_map)
    c += ['/* dígitos 0-9 y, en la 10, la casilla sin dígito */']
    c += arr("smwOwLivesSecond[11]", "u16", lives1_map)
    c += arr("smwOwMarioTiles[SMW_OW_MARIO_IMAGES * 4 * 8]", "u32", flat(mario_words), 8, "0x{:08X}")
    c += ['/* imagen de cada (animación $1F13 / 2) * 4 + cuadro ((contador & $18) >> 3) */']
    c += arr("smwOwMarioPose[48]", "u8", mario_pose, 16, "{}")
    c += arr("smwOwSmokeTiles[2 * 8]", "u32", flat(smoke_words), 8, "0x{:08X}")
    c += arr("smwOwPortraitTiles[2 * 8 * 8]", "u32", flat(portrait_words), 8, "0x{:08X}")
    c += arr("smwOwSmokeDx[16]", "u8", smoke_dx, 16, "{}")
    c += arr("smwOwSmokeDy[16]", "u8", smoke_dy, 16, "0x{:02X}")
    c += ['/* $1F17/$1F19 cuadro a cuadro: 0 = de la casa de Yoshi a YI1, 1 = de YI1 a la casa */']
    c += arr("smwOwWalk[2][SMW_OW_WALK_FRAMES][2]", "u8", flat(flat(walk)), 16, "{}")
    c += arr("smwOwMarch[SMW_OW_MARCH_FRAMES]", "u8", paths["march"], 16, "{}")
    h = ['/* Generado por tools/extract_smw_overworld.py. No editar. */', '#ifndef SMW_OVERWORLD_H', '#define SMW_OVERWORLD_H', '',
         '#include <genesis.h>', '',
         f'#define SMW_OW_TILE_COUNT {len(tiles)}', f'#define SMW_OW_PHASES {PHASES}', f'#define SMW_OW_ROWS {ROWS}',
         f'#define SMW_OW_NAME_CELLS {len(name_cells)}', f'#define SMW_OW_LIVES_CELL {lty * 32 + ltx}',
         f'#define SMW_OW_MARIO_IMAGES {len(mario_imgs)}',
         f'#define SMW_OW_WALK_FRAMES {len(walk[0])}', f'#define SMW_OW_MARCH_FRAMES {len(paths["march"])}',
         f'#define SMW_OW_SCROLL_X {SCROLL_X - 0x10000}', f'#define SMW_OW_SCROLL_Y {SCROLL_Y - 0x10000}',
         f'#define SMW_OW_PORTRAIT_X {PORTRAIT[0]}', f'#define SMW_OW_PORTRAIT_Y {PORTRAIT[1]}',
         f'#define SMW_OW_SMOKE_TILE0 {SMOKE_TILES[0]}', f'#define SMW_OW_FLASH_COUNT {len(flash_cram)}', '',
         '/* CRAM de las casillas del color que parpadea (puntos de los niveles) */',
         'extern const u8 smwOwFlashCram[SMW_OW_FLASH_COUNT];',
         'extern const u32 smwOwTiles[SMW_OW_TILE_COUNT * 8];', 'extern const u16 smwOwPalette[32];',
         'extern const u16 smwOwSpritePalette[16];', 'extern const u16 smwOwPortraitPalette[16];', 'extern const u16 smwOwMaps[SMW_OW_PHASES][32 * SMW_OW_ROWS];',
         'extern const u16 smwOwNameCells[SMW_OW_NAME_CELLS];', 'extern const u16 smwOwNameMaps[2][SMW_OW_NAME_CELLS];',
         'extern const u16 smwOwLivesFirst[10];', 'extern const u16 smwOwLivesSecond[11];',
         'extern const u32 smwOwMarioTiles[SMW_OW_MARIO_IMAGES * 4 * 8];', 'extern const u8 smwOwMarioPose[48];',
         'extern const u32 smwOwSmokeTiles[2 * 8];', 'extern const u32 smwOwPortraitTiles[2 * 8 * 8];',
         'extern const u8 smwOwSmokeDx[16];', 'extern const u8 smwOwSmokeDy[16];',
         'extern const u8 smwOwWalk[2][SMW_OW_WALK_FRAMES][2];', 'extern const u8 smwOwMarch[SMW_OW_MARCH_FRAMES];', '',
         '#endif', '']
    (GENESIS / "src/generated/smw_overworld.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_overworld.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print(f"{len(tiles)} teselas ({bg_tiles} de fondo), paletas {[len(p) for p in pals]} + sprites {len(spr_colors)}, "
          f"{len(mario_imgs)} imágenes de Mario, nombre {len(name_cells)} casillas, vidas en {ltx},{lty}")


if __name__ == "__main__":
    main()
