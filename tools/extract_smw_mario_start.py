"""Exporta el letrero "MARIO START !" que el SNES enseña antes de cada intento (GameMode11).

Fuente: captura del SNES tools/emulators/snes_mario_start.png (pantalla de 256x224, frame 4280 del
recorrido de prueba). Se recorta a teselas de 8x8 alineadas (14x2) en orden por columnas, como las
quieren los sprites de la Genesis de 4x2 teselas, con su paleta de 5 colores.

Genera src/generated/smw_mario_start.c e inc/smw_mario_start.h.
Uso, desde genesis/: python tools/extract_smw_mario_start.py
"""
from pathlib import Path

from PIL import Image

GENESIS = Path(__file__).resolve().parents[1]
SRC = GENESIS / "tools/emulators/snes_mario_start.png"


def genesis_color(rgb):
    r, g, b = (round(v * 7 / 255) for v in rgb)
    return (b << 9) | (g << 5) | (r << 1)


def main():
    im = Image.open(SRC).convert("RGB")
    px = im.load()
    pts = [(x, y) for y in range(im.height) for x in range(im.width) if px[x, y] != (0, 0, 0)]
    x0 = min(x for x, _ in pts) // 8 * 8
    y0 = min(y for _, y in pts) // 8 * 8
    cols = (max(x for x, _ in pts) - x0) // 8 + 1
    rows = (max(y for _, y in pts) - y0) // 8 + 1
    colors = sorted({px[x, y] for x, y in pts})
    index = {c: i + 1 for i, c in enumerate(colors)}

    words = []
    for col in range(cols):
        for row in range(rows):
            for y in range(8):
                w = 0
                for x in range(8):
                    w = (w << 4) | index.get(px[x0 + col * 8 + x, y0 + row * 8 + y], 0)
                words.append(w)
    pal = [0] + [genesis_color(c) for c in colors]

    c = ['/* Generado por tools/extract_smw_mario_start.py. No editar. */', '#include "smw_mario_start.h"', '',
         'const u32 smwMarioStartTiles[SMW_MARIO_START_COLS * SMW_MARIO_START_ROWS * 8] = {']
    for i in range(0, len(words), 8):
        c.append('    ' + ', '.join(f'0x{w:08X}' for w in words[i:i + 8]) + ',')
    c += ['};', '', f'const u16 smwMarioStartPalette[{len(pal)}] = {{ ' + ', '.join(f'0x{v:03X}' for v in pal) + ' };', '']
    h = ['/* Generado por tools/extract_smw_mario_start.py. No editar. */', '#ifndef SMW_MARIO_START_H',
         '#define SMW_MARIO_START_H', '', '#include <genesis.h>', '',
         f'#define SMW_MARIO_START_COLS {cols}', f'#define SMW_MARIO_START_ROWS {rows}',
         f'#define SMW_MARIO_START_SNES_X {x0} /* posición en la pantalla de 256 px del SNES */',
         f'#define SMW_MARIO_START_Y {y0}', f'#define SMW_MARIO_START_COLORS {len(pal)}', '',
         'extern const u32 smwMarioStartTiles[SMW_MARIO_START_COLS * SMW_MARIO_START_ROWS * 8];',
         'extern const u16 smwMarioStartPalette[SMW_MARIO_START_COLORS];', '', '#endif', '']
    (GENESIS / "src/generated/smw_mario_start.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_mario_start.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print(f"{cols}x{rows} teselas en ({x0},{y0}), {len(colors)} colores")


if __name__ == "__main__":
    main()
