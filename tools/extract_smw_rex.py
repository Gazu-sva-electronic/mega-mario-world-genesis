"""Exporta el Rex (sprite $AB) de SMW para Genesis: dibujo, paleta y tablas de Spr0AB_Rex_Draw.

Dibujo: VRAM del SNES capturada en YI1 (tools/emulators/snes_yi1_vram_3600.bin). OBSEL=3
(smw_00.c:325) pone los sprites en $C000 y la segunda página (bit T de las propiedades $47/$07 de
kSpr0AB_Rex_Prop) en $E000. Las piezas de 16x16 son las teselas n, n+1, n+16, n+17.

Paleta: la del SNES es la 3 de sprites (CGRAM $B0). En la Genesis va en la paleta 1, cuyos índices
10-15 no los usa ningún bloque del nivel (ver convert_smw105_runtime_palettes.py): se reutilizan los
colores que ya están y los que faltan se ponen en esos huecos.

Genera src/generated/smw_rex.c e inc/smw_rex.h. Uso, desde genesis/: python tools/extract_smw_rex.py
"""
import re
import struct
from pathlib import Path

GENESIS = Path(__file__).resolve().parents[1]
DECOMP = GENESIS.parent / "smw"
VRAM = GENESIS / "tools/emulators/snes_yi1_vram_3600.bin"
CGRAM = GENESIS / "tools/emulators/snes_yi1_cgram_3600.bin"
GENESIS_PALETTES = GENESIS / "src/generated/smw105_genesis_palettes.c"
OBJ_PAGE1 = 0xE000
SNES_PALETTE = 0xB0
GENESIS_PALETTE = 1
FREE_SLOTS = range(10, 16)
TILES16 = [0x8A, 0xAA, 0xAC, 0x8C, 0xA8]
TILES8 = [0xA2, 0xB2]


def rgb333(color):
    q = lambda v: (v * 7 + 15) // 31
    return (q(color & 31) << 1) | (q((color >> 5) & 31) << 5) | (q((color >> 10) & 31) << 9)


def snes_tile(vram, tile):
    base = OBJ_PAGE1 + tile * 32
    data = vram[base:base + 32]
    rows = []
    for y in range(8):
        p0, p1, p2, p3 = data[y * 2], data[y * 2 + 1], data[16 + y * 2], data[17 + y * 2]
        rows.append([((p0 >> (7 - x)) & 1) | (((p1 >> (7 - x)) & 1) << 1) | (((p2 >> (7 - x)) & 1) << 2)
                     | (((p3 >> (7 - x)) & 1) << 3) for x in range(8)])
    return rows


def packed(rows, remap):
    out = []
    for row in rows:
        word = 0
        for pixel in row:
            word = (word << 4) | remap[pixel]
        out.append(word)
    return out


def decomp_table(source, name):
    m = re.search(r"static const uint8 " + name + r"\[(\d+)\] = \{([^}]*)\}", source)
    values = [int(v, 0) for v in m.group(2).split(",") if v.strip()]
    assert len(values) == int(m.group(1)), name
    return values


def main():
    vram = VRAM.read_bytes()
    cgram = struct.unpack("<256H", CGRAM.read_bytes())
    pal_src = re.search(r"\{([^}]*)\}", GENESIS_PALETTES.read_text(encoding="utf-8")).group(1)
    genesis = [int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]+", pal_src)]
    target = genesis[GENESIS_PALETTE * 16:GENESIS_PALETTE * 16 + 16]

    cells = [snes_tile(vram, t + d) for t in TILES16 for d in (0, 16, 1, 17)]  # columna a columna
    cells += [snes_tile(vram, t) for t in TILES8]
    used = sorted({p for cell in cells for row in cell for p in row} - {0})

    remap = {0: 0}
    slots = iter(FREE_SLOTS)
    extra = []
    for index in used:
        color = rgb333(cgram[SNES_PALETTE + index])
        if color in target[1:10]:
            remap[index] = target.index(color, 1)
        else:
            slot = next(slots)
            remap[index] = slot
            target[slot] = color
            extra.append((slot, color))
    for index in range(16):
        remap.setdefault(index, 0)

    source = (DECOMP / "src/smw_03.c").read_text(encoding="utf-8")
    tables = {name: decomp_table(source, "kSpr0AB_Rex_" + name) for name in ("XDisp", "YDisp", "Tiles", "XSpeed")}

    words = [w for cell in cells for w in packed(cell, remap)]
    cell_of = {t: i * 4 for i, t in enumerate(TILES16)}
    cell_of.update({t: len(TILES16) * 4 + i for i, t in enumerate(TILES8)})
    c = ['/* Generado por tools/extract_smw_rex.py. No editar. */', '#include "smw_rex.h"', '',
         f'const u32 smwRexTiles[SMW_REX_CELLS * 8] = {{']
    for i in range(0, len(words), 8):
        c.append('    ' + ', '.join(f'0x{w:08X}' for w in words[i:i + 8]) + ',')
    c += ['};', '',
          '/* Colores que el Rex añade a la paleta 1 de la Genesis: índice, color */',
          f'const u16 smwRexPaletteSlots[SMW_REX_PALETTE_SLOTS][2] = {{',
          '    ' + ', '.join(f'{{ {s}, 0x{col:03X} }}' for s, col in extra) + ',', '};', '']
    for name, values in tables.items():
        if name == "Tiles":
            c.append('/* kSpr0AB_Rex_Tiles convertida a la primera celda Genesis de cada pieza */')
            values = [cell_of[v] for v in values]
            c.append(f'const u8 smwRexTileCell[{len(values)}] = {{ ' + ', '.join(map(str, values)) + ' };')
            continue
        c.append(f'const s8 smwRex{name}[{len(values)}] = {{ ' + ', '.join(str(v - 256 if v > 127 else v) for v in values) + ' };')
    c.append('')
    h = ['/* Generado por tools/extract_smw_rex.py. No editar. */', '#ifndef SMW_REX_H', '#define SMW_REX_H', '',
         '#include <genesis.h>', '',
         f'#define SMW_REX_CELLS {len(cells)}',
         f'#define SMW_REX_SMALL_CELL_FIRST {len(TILES16) * 4} /* las piezas de 8x8 */',
         f'#define SMW_REX_GENESIS_PALETTE {GENESIS_PALETTE}',
         f'#define SMW_REX_PALETTE_SLOTS {len(extra)}', '',
         'extern const u32 smwRexTiles[SMW_REX_CELLS * 8];',
         'extern const u16 smwRexPaletteSlots[SMW_REX_PALETTE_SLOTS][2];',
         f'extern const s8 smwRexXDisp[{len(tables["XDisp"])}];',
         f'extern const s8 smwRexYDisp[{len(tables["YDisp"])}];',
         f'extern const u8 smwRexTileCell[{len(tables["Tiles"])}];',
         f'extern const s8 smwRexXSpeed[{len(tables["XSpeed"])}];', '', '#endif', '']
    (GENESIS / "src/generated/smw_rex.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_rex.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print("índices SNES usados", used, "->", [remap[i] for i in used], "colores nuevos", [(s, f"{col:03X}") for s, col in extra])


if __name__ == "__main__":
    main()
