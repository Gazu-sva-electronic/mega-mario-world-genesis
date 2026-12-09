"""Exporta la escena de la casa de Yoshi con el mensaje "Welcome!" (nivel de introducción del SNES).

Fuentes (tools/emulators/intro/, del recorrido Start, A, A sin más botones):
  snes_vram_760.bin / snes_cgram_760.bin: VRAM y colores con el mensaje abierto.
  snes_intro_700.png: la pantalla del SNES (para sacar a Mario, que no se mueve).
Capas del SNES (SetStandardPPUSettings): BG1 mapa $2000, BG2 $3000, 64x64, gráficos en 0; BG3 mapa
$5000, gráficos $4000, 2 bpp; capa 1 Y = $C0, capa 2 Y = $90, capa 3 = 0. Fondo liso (255,230,180).

El SNES enseña en la primera línea la línea 1 de cada capa (todo sale 1 px más arriba que la rejilla de
la barra de estado, que en la Genesis va en el window y no se puede mover). Como en el nivel, aquí se
dibuja todo con los desplazamientos de la RAM: la imagen queda 1 px más abajo que en el SNES, pero
todo igual respecto a la barra. Por eso las líneas de la caja y Mario van 1 más abajo.

La caja (DisplayMessage, smw_05.c:1029) crece 4 por cuadro hasta $50: ocupa x = 128-s..128+s y las
líneas 78-(s/2-1)..78+(s/2-1); dentro, las capas 1 y 2 y los sprites se tapan de negro y se ve la
capa 3 (el texto, que se sube con la caja en $4C).

En la Genesis: plano B = paisaje, plano A = la caja (un mapa por paso), window = barra de estado
(hud.c), Mario = un sprite. Paletas: 0 y 1 del paisaje, 2 la de la barra (sus casillas fijas) más
colores del paisaje, 3 la de Mario.

Genera src/generated/smw_intro.c e inc/smw_intro.h. Uso, desde genesis/: python tools/extract_smw_intro.py
"""
import re
import struct
from pathlib import Path

from PIL import Image

GENESIS = Path(__file__).resolve().parents[1]
SRC = GENESIS / "tools/emulators/intro"
BACKDROP = (255, 230, 180)
# Casillas fijas de la paleta 2 para la barra de estado (smw_hud.c): índice -> color
HUD_FIXED = {1: 0xEEE, 2: 0x48C, 4: 0x000, 12: 0xEA4, 13: 0x24C, 14: 0x4E4, 15: 0x6CE}
BOX_STEPS = 20          # s = 4, 8, ... $50
BOX_COLS = (5, 27)      # columnas de teselas que puede tocar la caja (x 40..215)
BOX_ROWS = (4, 15)      # filas (líneas 32..119)


def gcolor(rgb):
    r, g, b = (round(v * 7 / 255) for v in rgb)
    return (b << 9) | (g << 5) | (r << 1)


def rgb(c):
    return ((c & 31) * 255 // 31, ((c >> 5) & 31) * 255 // 31, ((c >> 10) & 31) * 255 // 31)


class Snes:
    def __init__(self, vram, cgram):
        self.v = vram
        self.cg = struct.unpack("<256H", cgram)

    def tile(self, chr_word, t, bpp):
        d = self.v[chr_word * 2 + t * 8 * bpp:][:8 * bpp]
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
        return out

    def layer(self, map_word, chr_word, bpp, sy):
        """256x224 de colores RGB o None (transparente); mapas de 64x64"""
        out = [[None] * 256 for _ in range(224)]
        cache = {}
        for y in range(224):
            Y = y + sy
            for x in range(256):
                tx, ty = (x >> 3) & 63, (Y >> 3) & 63
                scr = (tx >> 5) + ((ty >> 5) << 1)
                a = map_word * 2 + scr * 0x800 + ((ty & 31) * 32 + (tx & 31)) * 2
                e = struct.unpack("<H", self.v[a:a + 2])[0]
                t = e & 0x3FF
                if t not in cache:
                    cache[t] = self.tile(chr_word, t, bpp)
                px, py = x & 7, Y & 7
                if e & 0x4000:
                    px = 7 - px
                if e & 0x8000:
                    py = 7 - py
                c = cache[t][py][px]
                if c:
                    out[y][x] = rgb(self.cg[((e >> 10) & 7) * (1 << bpp) + c])
        return out


def c_array(src, name):
    b = src[src.index(name):]
    b = b[b.index("{") + 1:b.index("}")]
    return [int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", b)]


def box_inside(s, x, y):
    """y en la pantalla de la Genesis (= línea del SNES + 1)"""
    h = s // 2 - 1
    return 128 - s <= x <= 128 + s and 79 - h <= y <= 79 + h


def main():
    snes = Snes((SRC / "snes_vram_760.bin").read_bytes(), (SRC / "snes_cgram_760.bin").read_bytes())
    bg1 = snes.layer(0x2000, 0, 4, 0xC0)
    bg2 = snes.layer(0x3000, 0, 4, 0x90)
    bg3 = snes.layer(0x5000, 0x4000, 2, 0)
    # las mismas capas como las enseña el SNES, para recortar a Mario de su pantalla
    snes1 = snes.layer(0x2000, 0, 4, 0xC1)
    snes2 = snes.layer(0x3000, 0, 4, 0x91)
    picture = [[gcolor(bg1[y][x] or bg2[y][x] or BACKDROP) for x in range(256)] for y in range(224)]

    # Mario: lo que en la pantalla del SNES no es el paisaje (debajo de la caja y la barra)
    shot = Image.open(SRC / "snes_intro_700.png").convert("RGB").load()
    mario_px = {}
    for y in range(120, 224):
        for x in range(256):
            want = snes1[y][x] or snes2[y][x] or BACKDROP
            if max(abs(a - b) for a, b in zip(want, shot[x, y])) > 12:
                mario_px[(x, y + 1)] = gcolor(shot[x, y])
    mx0 = min(x for x, _ in mario_px) // 8 * 8
    my0 = min(y for _, y in mario_px)
    mw = (max(x for x, _ in mario_px) - mx0) // 8 + 1
    mh = (max(y for _, y in mario_px) - my0) // 8 + 1
    player_pal = c_array((GENESIS / "src/generated/smw_player.c").read_text(encoding="utf-8"), "smwPlayerPalette")
    mario_words = []
    for col in range(mw):
        for row in range(mh):
            for y in range(8):
                w = 0
                for x in range(8):
                    c = mario_px.get((mx0 + col * 8 + x, my0 + row * 8 + y))
                    w = (w << 4) | (0 if c is None else player_pal.index(c, 1))
                mario_words.append(w)

    # Caja: texto de la capa 3 (sin la barra, filas >= 5) sobre negro
    BLACK = 0x000
    def box_color(s, x, y, text):
        if not box_inside(s, x, y):
            return None
        if text and y >= 41 and bg3[y][x] is not None:
            return gcolor(bg3[y][x])
        return BLACK
    box_colors = {gcolor(bg3[y][x]) for y in range(41, 120) for x in range(40, 216) if bg3[y][x] is not None and box_inside(80, x, y)}
    assert box_colors <= set(HUD_FIXED.values()), box_colors

    # Paletas del paisaje: 0 y 1 libres (15 colores), 2 con las casillas fijas de la barra
    cells = [[tuple(picture[ty * 8 + y][tx * 8 + x] for y in range(8) for x in range(8)) for tx in range(32)] for ty in range(28)]
    pals = [set(), set(), set(HUD_FIXED.values())]
    sets = sorted({frozenset(c) for row in cells for c in row}, key=len, reverse=True)
    for s in sets:
        if any(s <= p for p in pals):
            continue
        fits = [p for p in pals if len(p | s) <= 15]
        assert fits, f"no caben los colores de una tesela: {len(s)}"
        min(fits, key=lambda p: len(p | s) - len(p)).update(s)
    palettes = []
    for i, p in enumerate(pals):
        if i == 2:
            slots = [None] * 16
            for k, v in HUD_FIXED.items():
                slots[k] = v
            free = [k for k in range(1, 16) if slots[k] is None]
            for v in sorted(p - set(HUD_FIXED.values())):
                slots[free.pop(0)] = v
        else:
            slots = [None] + sorted(p) + [None] * (15 - len(p))
        palettes.append(slots)

    tiles, index = [], {}
    def add(words):
        k = tuple(words)
        if k not in index:
            index[k] = len(tiles)
            tiles.append(k)
        return index[k]

    def encode(cell, pal):
        lut = {c: i for i, c in enumerate(palettes[pal]) if c is not None}
        return [int(''.join('%X' % (0 if cell[y * 8 + x] is None else lut[cell[y * 8 + x]]) for x in range(8)), 16) for y in range(8)]

    bg_map = []
    for row in cells:
        for cell in row:
            pal = next(i for i, p in enumerate(palettes) if set(cell) <= set(c for c in p if c is not None))
            bg_map.append((pal << 13) | add(encode(cell, pal)))
    bg_tiles = len(tiles)

    add([0] * 8)  # vacía, para las casillas sin caja
    box_maps = []
    for step in range(1, BOX_STEPS + 1):
        s = step * 4
        m = []
        for ty in range(*BOX_ROWS):
            for tx in range(*BOX_COLS):
                cell = tuple(box_color(s, tx * 8 + x, ty * 8 + y, step == BOX_STEPS) for y in range(8) for x in range(8))
                m.append(0 if all(c is None for c in cell) else 0x8000 | (2 << 13) | add(encode(cell, 2)))
        box_maps.append(m)

    flat = []
    for p in palettes:
        flat += [0 if c is None else c for c in p]
    flat += player_pal[:16]

    rows, cols = BOX_ROWS[1] - BOX_ROWS[0], BOX_COLS[1] - BOX_COLS[0]
    c = ['/* Generado por tools/extract_smw_intro.py. No editar. */', '#include "smw_intro.h"', '',
         'const u32 smwIntroTiles[SMW_INTRO_TILE_COUNT * 8] = {']
    for t in tiles:
        c.append('    ' + ', '.join(f'0x{w:08X}' for w in t) + ',')
    c += ['};', '', 'const u16 smwIntroPalette[64] = {']
    for i in range(0, 64, 16):
        c.append('    ' + ', '.join(f'0x{v:03X}' for v in flat[i:i + 16]) + ',')
    c += ['};', '', '/* Plano B: paleta << 13 | tesela (sin la base de VRAM) */', 'const u16 smwIntroBackgroundMap[32 * 28] = {']
    for i in range(0, len(bg_map), 16):
        c.append('    ' + ', '.join(f'0x{v:04X}' for v in bg_map[i:i + 16]) + ',')
    c += ['};', '', '/* Plano A: la caja en cada paso (s = 4 * (paso + 1)); 0 = vacía; sin la base de VRAM */',
          'const u16 smwIntroBoxMaps[SMW_INTRO_BOX_STEPS][SMW_INTRO_BOX_ROWS * SMW_INTRO_BOX_COLS] = {']
    for m in box_maps:
        c.append('    {')
        for i in range(0, len(m), cols):
            c.append('        ' + ', '.join(f'0x{v:04X}' for v in m[i:i + cols]) + ',')
        c.append('    },')
    c += ['};', '', 'const u32 smwIntroMarioTiles[SMW_INTRO_MARIO_W * SMW_INTRO_MARIO_H * 8] = {']
    for i in range(0, len(mario_words), 8):
        c.append('    ' + ', '.join(f'0x{w:08X}' for w in mario_words[i:i + 8]) + ',')
    c += ['};', '']
    h = ['/* Generado por tools/extract_smw_intro.py. No editar. */', '#ifndef SMW_INTRO_H', '#define SMW_INTRO_H', '',
         '#include <genesis.h>', '',
         f'#define SMW_INTRO_TILE_COUNT {len(tiles)}',
         f'#define SMW_INTRO_BOX_STEPS {BOX_STEPS}',
         f'#define SMW_INTRO_BOX_ROW {BOX_ROWS[0]}', f'#define SMW_INTRO_BOX_COL {BOX_COLS[0]}',
         f'#define SMW_INTRO_BOX_ROWS {rows}', f'#define SMW_INTRO_BOX_COLS {cols}',
         f'#define SMW_INTRO_MARIO_X {mx0}', f'#define SMW_INTRO_MARIO_Y {my0}',
         f'#define SMW_INTRO_MARIO_W {mw}', f'#define SMW_INTRO_MARIO_H {mh}', '',
         'extern const u32 smwIntroTiles[SMW_INTRO_TILE_COUNT * 8];',
         'extern const u16 smwIntroPalette[64];',
         'extern const u16 smwIntroBackgroundMap[32 * 28];',
         'extern const u16 smwIntroBoxMaps[SMW_INTRO_BOX_STEPS][SMW_INTRO_BOX_ROWS * SMW_INTRO_BOX_COLS];',
         'extern const u32 smwIntroMarioTiles[SMW_INTRO_MARIO_W * SMW_INTRO_MARIO_H * 8];', '', '#endif', '']
    (GENESIS / "src/generated/smw_intro.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_intro.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print(f"{len(tiles)} teselas ({bg_tiles} del paisaje), paletas {[sum(1 for v in p if v is not None) for p in palettes]}, "
          f"Mario {mw}x{mh} en ({mx0},{my0})")


if __name__ == "__main__":
    main()
