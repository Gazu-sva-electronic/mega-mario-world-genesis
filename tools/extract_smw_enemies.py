"""Exporta los dibujos de los enemigos de Yoshi's Island 1 que no son el Rex.

Cada enemigo es una lista de teselas de sprite del SNES (las de 16x16 se dan por su tesela de arriba a
la izquierda y salen en el orden de un sprite 2x2 de la Genesis, columna a columna), la paleta de
sprite del SNES (0-7, CGRAM $80 + 16 * paleta) y la paleta de la Genesis con la que se dibujan.

En la Genesis no quedan casillas libres: cada color va a la casilla más parecida de una paleta que ya
está en pantalla (las del nivel o la de Mario, solo con las casillas que son iguales en la normal y
en la de fuego).

Fuente: tools/emulators/hud/snes_vram_3600.bin y snes_cgram_3600.bin (nivel 105 en el SNES). Las
teselas de la segunda página de sprites (bit 0 de las propiedades) se dan como $100 + tesela.

Genera src/generated/smw_enemies.c e inc/smw_enemies.h.
Uso, desde genesis/: python tools/extract_smw_enemies.py
"""
import re
import struct
from pathlib import Path

GENESIS = Path(__file__).resolve().parents[1]
SRC = GENESIS / "tools/emulators/hud"


def level_palette(n):
    src = (GENESIS / "src/generated/smw105_genesis_palettes.c").read_text(encoding="utf-8")
    body = src[src.index("{") + 1:src.index("}")]
    words = [int(w, 16) for w in re.findall(r"0x([0-9A-Fa-f]+)", body)]
    pal = [None] + words[n * 16 + 1:n * 16 + 16]
    return pal


PALETTES = {
    0: level_palette(0),
    # paleta 1 tal como queda en el nivel: decorado, Rex (10-14) y el rojo de los números (15)
    1: [None, 0xEEE, 0xCA6, 0x0E0, 0x0C0, 0x000, 0x080, 0xA84, 0x640, 0x6AA,
        0xC44, 0xC66, 0xE88, 0x02A, 0x08E, 0x00E],
    # la de Mario: solo las casillas iguales en la normal y en la de fuego (7 = naranja de la moneda)
    3: [None, 0xEEE, 0x000, 0x248, 0x4AC, 0x6CE, None, 0x08E, None, None, None, None, None, None, None, 0x0EE],
}


def quad(t):
    return [t, t + 16, t + 1, t + 17]


ENEMIES = [  # nombre, teselas SNES (orden Genesis), paleta SNES, paleta Genesis
    # Banzai Bill ($9F): Spr09F_BanzaiBill_Draw, 16 piezas de 16x16 con estas 12 distintas
    ("BANZAI", sum((quad(0x100 + t) for t in (0x80, 0x82, 0x84, 0x86, 0xA0, 0x88, 0xCE, 0xEE,
                                                0xC0, 0xC2, 0x8E, 0xAE)), []), 1, 0),
    # Jumping Piranha ($4F): cabeza $AC/$AE (16x16, paleta 4) y hojas $83, $C4, $C5 (8x8, paleta 5)
    ("PIRANHA_HEAD", quad(0xAC) + quad(0xAE), 4, None),
    ("PIRANHA_LEAF", [0x83, 0xC4, 0xC5], 5, None),
    # Koopa azul sin caparazón: deslizándose ($BD) $86, de pie $E0, andando $E0/$E2 (sprite $02) y
    # aplastado $EE (8x8, dos veces), paleta 3
    ("KOOPA", quad(0x86) + quad(0xE0) + quad(0xE2) + [0xEE], 3, None),
    # Cinta de la meta ($7B): $D4 y $D5 (8x8, propiedades $32: paleta 1)
    ("TAPE", [0xD4, 0xD5], 1, None),
    # La estrella de los números grandes de las estrellas de bonificación ($EF; en el SNES cambia de
    # paleta cada 2 cuadros)
    ("BIGSTAR", [0xEF], 0, None),
    # Bloque de mensaje ($B9): $C0, paleta 3 ($166E = $36)
    ("MSGBLOCK", quad(0xC0), 3, None),
]


def gcolor(c):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    q = lambda v: round((v * 255 // 31) * 7 / 255)
    return (q(b) << 9) | (q(g) << 5) | (q(r) << 1)


def dist(a, b):
    return sum((((a >> s) & 0xE) - ((b >> s) & 0xE)) ** 2 for s in (0, 4, 8))


def snes_tile(vram, t):
    d = vram[0xC000 + t * 32:][:32]
    rows = []
    for y in range(8):
        row = []
        for x in range(8):
            c = 0
            for p in range(2):
                c |= ((d[p * 16 + y * 2] >> (7 - x)) & 1) << (p * 2)
                c |= ((d[p * 16 + y * 2 + 1] >> (7 - x)) & 1) << (p * 2 + 1)
            row.append(c)
        rows.append(row)
    return rows


def main():
    vram = (SRC / "snes_vram_3600.bin").read_bytes()
    cg = struct.unpack("<256H", (SRC / "snes_cgram_3600.bin").read_bytes())
    words, notes, first = [], [], []
    for name, tile_list, pal, gpal_n in ENEMIES:
        tiles = [snes_tile(vram, t) for t in tile_list]
        if gpal_n is None:  # la paleta de la Genesis donde sus colores quedan más cerca
            cols = [gcolor(cg[0x80 + pal * 16 + c]) for c in sorted({c for t in tiles for r in t for c in r} - {0})]
            gpal_n = min(PALETTES, key=lambda n: sum(min(dist(PALETTES[n][s], w) for s in range(1, 16)
                                                        if PALETTES[n][s] is not None) for w in cols))
        gpal = PALETTES[gpal_n]
        first.append((name, len(words) // 8, len(tile_list), gpal_n))
        used = sorted({c for t in tiles for r in t for c in r} - {0})
        remap = {}
        for c in used:
            want = gcolor(cg[0x80 + pal * 16 + c])
            best = min((s for s in range(1, 16) if gpal[s] is not None), key=lambda s: dist(gpal[s], want))
            remap[c] = best
            notes.append(f"{name} {c}: {want:03X} -> casilla {best} ({gpal[best]:03X})")
        for t in tiles:
            for r in t:
                w = 0
                for c in r:
                    w = (w << 4) | (remap[c] if c else 0)
                words.append(w)
    c = ["/* Generado por tools/extract_smw_enemies.py. No editar. */", '#include "smw_enemies.h"', "",
         "/* " + "\n * ".join(notes) + " */",
         "const u32 smwEnemyTiles[SMW_ENEMY_TILE_COUNT * 8] = {"]
    for i in range(0, len(words), 8):
        c.append("    " + ", ".join(f"0x{w:08X}" for w in words[i:i + 8]) + ",")
    c += ["};", ""]
    h = ["/* Generado por tools/extract_smw_enemies.py. No editar. */", "#ifndef SMW_ENEMIES_H",
         "#define SMW_ENEMIES_H", "", "#include <genesis.h>", "",
         f"#define SMW_ENEMY_TILE_COUNT {len(words) // 8}"]
    for name, f, n, gp in first:
        h += [f"#define SMW_ENEMY_TILE_{name} {f}  /* {n} teselas */", f"#define SMW_ENEMY_PAL_{name} {gp}"]
    h += ["", "/* los de 16x16 en el orden de un sprite de 2x2 (columna a columna) */",
          "extern const u32 smwEnemyTiles[SMW_ENEMY_TILE_COUNT * 8];", "", "#endif", ""]
    (GENESIS / "src/generated/smw_enemies.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_enemies.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print("\n".join(notes))
    print(f"{len(words) // 8} teselas")


if __name__ == "__main__":
    main()
