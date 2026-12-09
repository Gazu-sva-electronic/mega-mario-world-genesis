"""Exporta los objetos que salen de los bloques: champiñón ($74), flor de fuego ($75) y 1UP ($78), y
las bolas de fuego de Mario, el humo cuando chocan con una pared y la moneda en que convierten al Rex.

PowerUpAndItemDraw (smw/src/smw_01.c) los dibuja con una tesela de 16x16 de la VRAM de sprites,
kPowerUpAndItemGFXRt_PowerUpTiles: $24 el champiñón y el 1UP, $26 la flor. El color sale de la tabla
de propiedades $166E de cada sprite (ROM $07F3FE): paleta 4 el champiñón (rojo), 5 el 1UP y la flor.

Fuente: tools/emulators/hud/snes_vram_3600.bin y snes_cgram_3600.bin (nivel 105 en el SNES).

En la Genesis no quedan casillas libres para sus colores: se dibujan con la paleta 1 del nivel, que ya
tiene blanco, negro, el rojo de los números, los verdes del decorado y los naranjas del Rex. Cada color
va a la casilla más parecida. Exactos salvo dos rojos oscuros del champiñón ($008, $00A -> $02A) y dos
verdes del 1UP y la flor ($060 -> $080, $0A0 -> $0C0).

La bola de fuego (teselas $2C/$2D, paleta 10 del SNES) va también con la paleta 1: rojo y naranja
exactos, los dos amarillos ($06E, $0AE) -> $08E. La moneda ($E8 de 16x16, $EA/$FA de 8x8, paleta 10) va
con la paleta de Mario (3): blanco, negro y amarillo $0EE están en todas las de Mario y la casilla 7, que
los dibujos de Mario no usan, lleva su naranja $08E (tools/extract_smw_player.py). El humo
($60-$67, paleta 8) solo usa el blanco: paleta de Mario. La caja voladora usa los marrones $248, $4AC
y $6CE, que son las casillas 3-5 de Mario (iguales en la normal y en la de fuego).

Genera src/generated/smw_items.c e inc/smw_items.h.
Uso, desde genesis/: python tools/extract_smw_items.py
"""
import struct
from pathlib import Path

GENESIS = Path(__file__).resolve().parents[1]
SRC = GENESIS / "tools/emulators/hud"
# Paleta 1 de la Genesis en el nivel: decorado (1-9), Rex (10-14) y el rojo de los números (15)
GENESIS_PAL1 = [None, 0xEEE, 0xCA6, 0x0E0, 0x0C0, 0x000, 0x080, 0xA84, 0x640, 0x6AA,
                0xC44, 0xC66, 0xE88, 0x02A, 0x08E, 0x00E]
# Paleta de Mario: solo las casillas que tienen el mismo color en la normal y en la de fuego
GENESIS_PAL3 = [None, 0xEEE, 0x000, 0x248, 0x4AC, 0x6CE, None, 0x08E, None, None, None, None, None, None, None, 0x0EE]


def quad(t):
    """Un 16x16 del SNES en el orden de un sprite 2x2 de la Genesis."""
    return [t, t + 16, t + 1, t + 17]


ITEMS = [  # nombre, teselas SNES (orden Genesis), paleta SNES, paleta Genesis
    ("MUSHROOM", quad(0x24), 4, GENESIS_PAL1),
    ("FLOWER", quad(0x26), 5, GENESIS_PAL1),
    ("ONEUP", quad(0x24), 5, GENESIS_PAL1),
    ("FIREBALL", [0x2C, 0x2D], 2, GENESIS_PAL1),
    ("SMOKE", quad(0x60) + quad(0x62) + quad(0x64) + quad(0x66), 0, GENESIS_PAL3),
    ("COIN", quad(0xE8) + [0xEA, 0xFA], 2, GENESIS_PAL3),
    # La caja ? voladora ($83): caja $2A, usada $2E (paleta 8, los marrones de Mario) y las alas $5D
    # (8x8) y $C6 (16x16), paleta 11: blanco y los rosas del Rex de la paleta 1
    ("FLYBLOCK", quad(0x2A), 0, GENESIS_PAL3),
    ("FLYBLOCK_USED", quad(0x2E), 0, GENESIS_PAL3),
    ("WING_SMALL", [0x5D], 3, GENESIS_PAL1),
    ("WING_BIG", quad(0xC6), 3, GENESIS_PAL1),
    # Estrellitas del brillo (MExtSpr02_SmallStar): $66 y $6E, blancas
    ("STAR", [0x66, 0x6E], 3, GENESIS_PAL3),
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
    for name, tile_list, pal, gpal in ITEMS:
        tiles = [snes_tile(vram, t) for t in tile_list]
        first.append((name, len(words) // 8, len(tile_list)))
        used = sorted({c for t in tiles for r in t for c in r} - {0})
        remap, taken = {}, set()
        for c in used:
            want = gcolor(cg[0x80 + pal * 16 + c])
            best = min((s for s in range(1, 16) if gpal[s] is not None),
                       key=lambda s: (dist(gpal[s], want), s in taken))
            remap[c] = best
            taken.add(best)
            notes.append(f"{name} {c}: {want:03X} -> casilla {best} ({gpal[best]:03X})")
        for t in tiles:
            for r in t:
                w = 0
                for c in r:
                    w = (w << 4) | (remap[c] if c else 0)
                words.append(w)
    c = ["/* Generado por tools/extract_smw_items.py. No editar. */", '#include "smw_items.h"', "",
         "/* " + "\n * ".join(notes) + " */",
         "const u32 smwItemTiles[SMW_ITEM_TILE_COUNT * 8] = {"]
    for i in range(0, len(words), 8):
        c.append("    " + ", ".join(f"0x{w:08X}" for w in words[i:i + 8]) + ",")
    c += ["};", ""]
    h = ["/* Generado por tools/extract_smw_items.py. No editar. */", "#ifndef SMW_ITEMS_H", "#define SMW_ITEMS_H", "",
         "#include <genesis.h>", "", f"#define SMW_ITEM_TILE_COUNT {len(words) // 8}",
         "#define SMW_ITEM_PALETTE 1   /* champiñón, flor, 1UP y bola de fuego */",
         "#define SMW_EFFECT_PALETTE 3 /* humo y moneda: la de Mario */"]
    h += [f"#define SMW_ITEM_TILE_{name} {f}  /* {n} teselas */" for name, f, n in first]
    h += ["", "/* los de 16x16 en el orden de un sprite de 2x2 (columna a columna) */",
          "extern const u32 smwItemTiles[SMW_ITEM_TILE_COUNT * 8];", "", "#endif", ""]
    (GENESIS / "src/generated/smw_items.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_items.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print("\n".join(notes))


if __name__ == "__main__":
    main()
