"""Exporta la animación del bloque giratorio (Map16 $048, teselas SNES $EA-$ED) para la Genesis.

El SNES la hace en HandleLevelTileAnimations (smw_05.c:1211): cuando (contador & 7) == 1 copia en la
VRAM (dirección de palabra $EA0) el dibujo número (contador & $18) >> 3, así que cambia cada 8
cuadros entre 4 dibujos.

Fuente: tools/emulators/snes_turnblock_anim.bin, las teselas $EA-$ED (4 x 32 bytes) de cada fase 0-3
sacadas de volcados de VRAM del SNES (snes_run.py --vdump en los cuadros 3608, 3616, 3624 y 3600,
con $14 = $66, $6E, $76 y $5E). La captura de VRAM con la que se hizo el nivel es la fase 3.

Los colores se pasan con la misma correspondencia que ya tiene la tesela convertida del nivel
(paleta SNES 6), sacada comparando la fase 3 con ella.

Genera src/generated/smw_turnblock_anim.c e inc/smw_turnblock_anim.h.
Uso, desde genesis/: python tools/extract_smw_turnblock_anim.py
"""
import re
from pathlib import Path

GENESIS = Path(__file__).resolve().parents[1]
ANIM = GENESIS / "tools/emulators/snes_turnblock_anim.bin"
VARIANTS = GENESIS / "src/generated/smw105_palette_variants.c"
SNES_PALETTE = 6
FIRST_TILE = 0xEA
TILES = 4
CAPTURED_PHASE = 3


def c_array(source, name):
    body = source[source.index(name):]
    body = body[body.index("{") + 1:body.index("}")]
    return [int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", body)]


def snes_pixels(data):
    rows = []
    for y in range(8):
        p0, p1, p2, p3 = data[y * 2], data[y * 2 + 1], data[16 + y * 2], data[17 + y * 2]
        rows.append([((p0 >> (7 - x)) & 1) | (((p1 >> (7 - x)) & 1) << 1) | (((p2 >> (7 - x)) & 1) << 2)
                     | (((p3 >> (7 - x)) & 1) << 3) for x in range(8)])
    return rows


def genesis_pixels(words):
    return [[(w >> (28 - 4 * x)) & 0xF for x in range(8)] for w in words]


def main():
    anim = ANIM.read_bytes()
    source = VARIANTS.read_text(encoding="utf-8")
    lookup = c_array(source, "smw105PaletteVariantLookup")
    tiles = c_array(source, "smw105PaletteVariantTiles")
    variants = [lookup[SNES_PALETTE * 1024 + FIRST_TILE + i] for i in range(TILES)]
    shared = [i for i, v in enumerate(lookup) if v in variants and not (
        i // 1024 == SNES_PALETTE and FIRST_TILE <= i % 1024 < FIRST_TILE + TILES)]
    if shared:
        raise SystemExit(f"las teselas del bloque comparten variante con otras: {shared[:8]}")

    remap = {}
    for i, v in enumerate(variants):
        snes = snes_pixels(anim[(CAPTURED_PHASE * TILES + i) * 32:][:32])
        gen = genesis_pixels(tiles[v * 8:v * 8 + 8])
        for y in range(8):
            for x in range(8):
                old = remap.setdefault(snes[y][x], gen[y][x])
                if old != gen[y][x]:
                    raise SystemExit(f"color {snes[y][x]} va a {old} y a {gen[y][x]}")

    words = []
    for phase in range(4):
        for i in range(TILES):
            for row in snes_pixels(anim[(phase * TILES + i) * 32:][:32]):
                missing = [p for p in row if p not in remap]
                if missing:
                    raise SystemExit(f"fase {phase}: color SNES {missing[0]} sin correspondencia")
                w = 0
                for p in row:
                    w = (w << 4) | remap[p]
                words.append(w)

    c = ['/* Generado por tools/extract_smw_turnblock_anim.py. No editar. */', '#include "smw_turnblock_anim.h"', '',
         f'const u16 smwTurnBlockAnimVariant[SMW_TURNBLOCK_ANIM_TILES] = {{ ' + ', '.join(map(str, variants)) + ' };', '',
         'const u32 smwTurnBlockAnimTiles[SMW_TURNBLOCK_ANIM_FRAMES * SMW_TURNBLOCK_ANIM_TILES * 8] = {']
    for i in range(0, len(words), 8):
        c.append('    ' + ', '.join(f'0x{w:08X}' for w in words[i:i + 8]) + ',')
    c += ['};', '']
    h = ['/* Generado por tools/extract_smw_turnblock_anim.py. No editar. */', '#ifndef SMW_TURNBLOCK_ANIM_H',
         '#define SMW_TURNBLOCK_ANIM_H', '', '#include <genesis.h>', '',
         '#define SMW_TURNBLOCK_ANIM_FRAMES 4', f'#define SMW_TURNBLOCK_ANIM_TILES {TILES}', '',
         '/* Variantes del nivel (desde TILE_BASE + 256) donde están las teselas SNES $EA-$ED */',
         'extern const u16 smwTurnBlockAnimVariant[SMW_TURNBLOCK_ANIM_TILES];',
         'extern const u32 smwTurnBlockAnimTiles[SMW_TURNBLOCK_ANIM_FRAMES * SMW_TURNBLOCK_ANIM_TILES * 8];', '',
         '#endif', '']
    (GENESIS / "src/generated/smw_turnblock_anim.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_turnblock_anim.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print("variantes", variants, "colores SNES->Genesis", remap)


if __name__ == "__main__":
    main()
