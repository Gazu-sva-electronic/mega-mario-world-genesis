"""Exporta las letras del final del nivel (capa 3 del SNES): MARIO, COURSE CLEAR!, la cuenta del tiempo
(reloj, x, =, números) y BONUS! con la estrella y los números grandes de las estrellas.

Las filas salen de smw_05.c: kCourseClearText, kGotBonusStarsText_Bonus (ShowCourseClearText y
DisplayCourseClearTextBonusStars) y kDisplayCourseClearTextBonusStars_DATA_05CD62 (los números grandes,
arriba y abajo). Las teselas, de la VRAM del SNES (capa 3 en la palabra $4000, 2 bpp).

En la Genesis se dibujan con sprites y la paleta 2, la misma que la barra de estado: sus colores ya
están en ella (los del nivel o las casillas 12-15 de la barra), igual que en tools/extract_smw_hud.py.

Genera src/generated/smw_goal.c e inc/smw_goal.h. Uso, desde genesis/: python tools/extract_smw_goal.py
"""
import re
import struct
from pathlib import Path

GENESIS = Path(__file__).resolve().parents[1]
SMW05 = GENESIS.parent / "smw/src/smw_05.c"
VRAM = GENESIS / "tools/emulators/hud/snes_vram_3600.bin"
CGRAM = GENESIS / "tools/emulators/hud/snes_cgram_3600.bin"
PALETTES = GENESIS / "src/generated/smw105_genesis_palettes.c"
HUD_SLOTS = {0xEA4: 12, 0x24C: 13, 0x4E4: 14, 0x6CE: 15}   # smwHudPaletteSlots
BG3_CHR = 0x4000 * 2


def c_array(src, name):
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
    src = SMW05.read_text(encoding="utf-8")
    vram = VRAM.read_bytes()
    cg = struct.unpack("<256H", CGRAM.read_bytes())
    pal = c_array(PALETTES.read_text(encoding="utf-8"), "smw105GenesisPalettes")[32:48]
    glyphs = {}  # tesela SNES -> paleta SNES de la capa 3
    for name in ("kCourseClearText[", "kGotBonusStarsText_Bonus["):
        d = c_array(src, name)
        i = 0
        while d[i] != 0xFF:
            n = ((d[i + 2] << 8) | d[i + 3]) + 1
            for k in range(i + 4, i + 4 + n, 2):
                if d[k] != 0xFC:
                    glyphs[d[k]] = (d[k + 1] >> 2) & 7
            i += 4 + n
    for t in range(10):
        glyphs[t] = 6                  # los números de la cuenta (como el resto de la fila)
    big = c_array(src, "kDisplayCourseClearTextBonusStars_DATA_05CD62[")
    for t in big:
        glyphs[t] = 6
    order = sorted(glyphs)
    words = []
    notes = set()
    for t in order:
        p = glyphs[t]
        cmap = [0]
        for c in (1, 2, 3):
            g = gcolor(cg[p * 4 + c])
            if g in HUD_SLOTS:
                cmap.append(HUD_SLOTS[g])
            elif g in pal[1:12]:
                cmap.append(pal.index(g, 1))
            else:
                raise SystemExit(f"color {g:03X} de la tesela {t:02X} sin casilla")
            notes.add(f"{g:03X} -> {cmap[-1]}")
        for row in snes_tile(vram, t):
            w = 0
            for v in row:
                w = (w << 4) | cmap[v]
            words.append(w)
    gof = [0xFF] * 256
    for k, t in enumerate(order):
        gof[t] = k
    c = ["/* Generado por tools/extract_smw_goal.py. No editar. */", '#include "smw_goal.h"', "",
         "/* colores: " + ", ".join(sorted(notes)) + " */",
         "const u32 smwGoalTiles[SMW_GOAL_TILE_COUNT * 8] = {"]
    for i in range(0, len(words), 8):
        c.append("    " + ", ".join(f"0x{w:08X}" for w in words[i:i + 8]) + ",")
    c += ["};", "", "/* tesela SNES de la capa 3 -> índice en smwGoalTiles (0xFF: vacía) */",
          "const u8 smwGoalGlyph[256] = {"]
    for r in range(0, 256, 16):
        c.append("    " + ", ".join(f"0x{v:02X}" for v in gof[r:r + 16]) + ",")
    c += ["};", "", "/* kDisplayCourseClearTextBonusStars_DATA_05CD62: por número, abajo y arriba */",
          "const u8 smwGoalBigDigits[20] = { " + ", ".join(f"0x{v:02X}" for v in big) + " };", "",
          "/* Spr07B_GoalTape_BonusStarNumbersDraw: x e y de cada estrella (kSpr07B_GoalTape_DATA_07F0C8 y",
          " * 07F134, $FF acaba el número) y dónde empieza cada número (07F1A0) */",
          "const u8 smwGoalStarX[108] = { " + ", ".join(f"0x{v:02X}" for v in c_array(src, "kSpr07B_GoalTape_DATA_07F0C8[")) + " };",
          "const u8 smwGoalStarY[108] = { " + ", ".join(f"0x{v:02X}" for v in c_array(src, "kSpr07B_GoalTape_DATA_07F134[")) + " };",
          "const u8 smwGoalStarFirst[10] = { " + ", ".join(f"0x{v:02X}" for v in c_array(src, "kSpr07B_GoalTape_DATA_07F1A0[")) + " };", ""]
    h = ["/* Generado por tools/extract_smw_goal.py. No editar. */", "#ifndef SMW_GOAL_H", "#define SMW_GOAL_H", "",
         "#include <genesis.h>", "", f"#define SMW_GOAL_TILE_COUNT {len(order)}", "#define SMW_GOAL_PALETTE 2", "",
         "extern const u32 smwGoalTiles[SMW_GOAL_TILE_COUNT * 8];", "extern const u8 smwGoalGlyph[256];",
         "extern const u8 smwGoalBigDigits[20];", "extern const u8 smwGoalStarX[108];",
         "extern const u8 smwGoalStarY[108];", "extern const u8 smwGoalStarFirst[10];", "", "#endif", ""]
    (GENESIS / "src/generated/smw_goal.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_goal.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print(len(order), "teselas;", ", ".join(sorted(notes)))


if __name__ == "__main__":
    main()
