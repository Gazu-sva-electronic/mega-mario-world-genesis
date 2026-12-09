"""Exporta los números de puntos que suben (score sprites del SNES: 10 ... 8000 y 1UP).

ProcessScoreSprites_Sub (smw/src/smw_02.c) dibuja cada número con dos teselas 8x8 de sprite,
kProcessScoreSprites_LeftTiles[id] y RightTiles[id], con la paleta de sprite 4 (atributo $38). Los
ids 1-13 usan solo blanco, negro y rojo (1UP).

Fuente: tools/emulators/hud/snes_vram_3600.bin y snes_cgram_3600.bin (nivel 105 en el SNES): teselas
de sprite desde la palabra $6000 de la VRAM y colores $C0-$CF.

En la Genesis van con la paleta 1 del nivel: el blanco y el negro ya están en ella (casillas 1 y 5) y
el rojo se pone en la casilla 15, que el nivel no usa.

Genera src/generated/smw_score.c e inc/smw_score.h.
Uso, desde genesis/: python tools/extract_smw_score.py
"""
import re
import struct
from pathlib import Path

GENESIS = Path(__file__).resolve().parents[1]
SRC = GENESIS / "tools/emulators/hud"
DECOMP = GENESIS.parent / "smw/src/smw_02.c"
IDS = 14                        # 0 (nada) ... 13 (1UP)
SLOTS = {0xEEE: 1, 0x000: 5, 0x00E: 15}
RED_SLOT = 15


def gcolor(c):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    q = lambda v: round((v * 255 // 31) * 7 / 255)
    return (q(b) << 9) | (q(g) << 5) | (q(r) << 1)


def c_array(src, name):
    b = src[src.index(name):]
    b = b[b.index("{") + 1:b.index("}")]
    return [int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", b)]


def main():
    vram = (SRC / "snes_vram_3600.bin").read_bytes()
    cg = struct.unpack("<256H", (SRC / "snes_cgram_3600.bin").read_bytes())
    decomp = DECOMP.read_text(encoding="utf-8")
    left = c_array(decomp, "kProcessScoreSprites_LeftTiles[22]")[:IDS]
    right = c_array(decomp, "kProcessScoreSprites_RightTiles[22]")[:IDS]
    used = sorted({t for t in left[1:] + right[1:]})
    words = []
    for t in used:
        d = vram[0xC000 + t * 32:][:32]
        for y in range(8):
            w = 0
            for x in range(8):
                c = 0
                for p in range(2):
                    c |= ((d[p * 16 + y * 2] >> (7 - x)) & 1) << (p * 2)
                    c |= ((d[p * 16 + y * 2 + 1] >> (7 - x)) & 1) << (p * 2 + 1)
                slot = 0
                if c:
                    col = gcolor(cg[0xC0 + c])
                    if col not in SLOTS:
                        raise SystemExit(f"color {col:03X} de la tesela {t:02X} sin casilla")
                    slot = SLOTS[col]
                w = (w << 4) | slot
            words.append(w)
    li = [used.index(t) if t else 0 for t in left]
    ri = [used.index(t) if t else 0 for t in right]
    red = [k for k, v in SLOTS.items() if v == RED_SLOT][0]
    c = ['/* Generado por tools/extract_smw_score.py. No editar. */', '#include "smw_score.h"', '',
         'const u32 smwScoreTiles[SMW_SCORE_TILE_COUNT * 8] = {']
    for i in range(0, len(words), 8):
        c.append('    ' + ', '.join(f'0x{w:08X}' for w in words[i:i + 8]) + ',')
    c += ['};', '', '/* tesela de la izquierda y de la derecha de cada id (índices en smwScoreTiles) */',
          f'const u8 smwScoreLeft[SMW_SCORE_IDS] = {{ ' + ', '.join(map(str, li)) + ' };',
          f'const u8 smwScoreRight[SMW_SCORE_IDS] = {{ ' + ', '.join(map(str, ri)) + ' };', '']
    h = ['/* Generado por tools/extract_smw_score.py. No editar. */', '#ifndef SMW_SCORE_H', '#define SMW_SCORE_H', '',
         '#include <genesis.h>', '', f'#define SMW_SCORE_TILE_COUNT {len(used)}', f'#define SMW_SCORE_IDS {IDS}',
         '#define SMW_SCORE_PALETTE 1', f'#define SMW_SCORE_RED_SLOT {RED_SLOT}', f'#define SMW_SCORE_RED 0x{red:03X}', '',
         'extern const u32 smwScoreTiles[SMW_SCORE_TILE_COUNT * 8];',
         'extern const u8 smwScoreLeft[SMW_SCORE_IDS];', 'extern const u8 smwScoreRight[SMW_SCORE_IDS];', '', '#endif', '']
    (GENESIS / "src/generated/smw_score.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_score.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print(f"{len(used)} teselas: {[hex(t) for t in used]}")


if __name__ == "__main__":
    main()
