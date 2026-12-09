"""Exporta los mensajes de los bloques de mensaje de Yoshi's Island 1 ($B9) y sus letras.

DisplayMessage (smw/src/smw_05.c, 05b10c): cada mensaje son 8 filas de 18 letras desde
kDisplayMessage_DATA_05A5D9 (en la ROM, $05A5D9) a partir de kDisplayMessage_DATA_05A5A7[n]; una letra
con el bit 7 acaba la fila (el resto, $1F). Atributo $39: paleta 6 de la capa 3 y teselas $100 + letra.
YI1 es el nivel $29 del mapa: mensaje 1 -> n = 5, mensaje 2 -> n = 11 (kDisplayMessage_DATA_05A590).

En la Genesis van con sprites y la paleta 2 (como el texto de la meta): negro -> 4, $EA4 -> 12,
blanco -> 1. Las letras de fondo negro ya tapan; el borde de la caja usa la letra $1F (todo negro).

Fuente de las letras: tools/emulators/hud/snes_vram_3600.bin (capa 3 en la palabra $4000).
Genera src/generated/smw_message.c e inc/smw_message.h.
Uso, desde genesis/: python tools/extract_smw_message.py
"""
import re
import struct
from pathlib import Path

GENESIS = Path(__file__).resolve().parents[1]
SMW05 = GENESIS.parent / "smw/src/smw_05.c"
ROM = GENESIS.parent / "smw/smw.sfc"
VRAM = GENESIS / "tools/emulators/hud/snes_vram_3600.bin"
CGRAM = GENESIS / "tools/emulators/hud/snes_cgram_3600.bin"
TEXT_BASE = 5 * 0x8000 + 0x25D9   # $05A5D9 en la ROM (LoROM, sin cabecera)
MESSAGES = (5, 11)
SLOT = {0x000: 4, 0xEA4: 12, 0xEEE: 1}
BG3_CHR = 0x4000 * 2


def gcolor(c):
    r, g, b = (c & 31) * 255 // 31, ((c >> 5) & 31) * 255 // 31, ((c >> 10) & 31) * 255 // 31
    r, g, b = (round(v * 7 / 255) for v in (r, g, b))
    return (b << 9) | (g << 5) | (r << 1)


def main():
    src = SMW05.read_text(encoding="utf-8")
    m = re.search(r"kDisplayMessage_DATA_05A5A7\[\d+\] = \{([^}]*)\}", src)
    starts = [int(v, 0) for v in re.findall(r"0x[0-9a-fA-F]+|\b\d+\b", m.group(1))]
    rom = ROM.read_bytes()
    vram = VRAM.read_bytes()
    cg = struct.unpack("<256H", CGRAM.read_bytes())
    cmap = [0] + [SLOT[gcolor(cg[6 * 4 + c])] for c in (1, 2, 3)]
    texts = []
    for n in MESSAGES:
        p = starts[n]
        cells = []
        for _ in range(8):
            last = 0
            for _ in range(18):
                ch = 0x1F
                if not last & 0x80:
                    last = rom[TEXT_BASE + p]
                    ch = last & 0x7F
                    p += 1
                cells.append(ch)
        texts.append(cells)
    used = sorted({c for t in texts for c in t} | {0x1F})
    words = []
    for ch in used:
        d = vram[BG3_CHR + (0x100 + ch) * 16:][:16]
        for y in range(8):
            w = 0
            for x in range(8):
                v = ((d[y * 2] >> (7 - x)) & 1) | (((d[y * 2 + 1] >> (7 - x)) & 1) << 1)
                w = (w << 4) | cmap[v]
            words.append(w)
    c = ["/* Generado por tools/extract_smw_message.py. No editar. */", '#include "smw_message.h"', "",
         "const u32 smwMessageTiles[SMW_MESSAGE_TILE_COUNT * 8] = {"]
    for i in range(0, len(words), 8):
        c.append("    " + ", ".join(f"0x{w:08X}" for w in words[i:i + 8]) + ",")
    c += ["};", "", "/* por mensaje: 8 filas de 18 letras (índices en smwMessageTiles) */",
          "const u8 smwMessageText[SMW_MESSAGE_COUNT][144] = {"]
    for t in texts:
        c.append("    { " + ", ".join(str(used.index(ch)) for ch in t) + " },")
    c += ["};", ""]
    h = ["/* Generado por tools/extract_smw_message.py. No editar. */", "#ifndef SMW_MESSAGE_H",
         "#define SMW_MESSAGE_H", "", "#include <genesis.h>", "",
         f"#define SMW_MESSAGE_TILE_COUNT {len(used)}", f"#define SMW_MESSAGE_COUNT {len(texts)}",
         f"#define SMW_MESSAGE_BLANK {used.index(0x1F)}  /* la letra $1F: todo negro */",
         "#define SMW_MESSAGE_PALETTE 2", "",
         "extern const u32 smwMessageTiles[SMW_MESSAGE_TILE_COUNT * 8];",
         "extern const u8 smwMessageText[SMW_MESSAGE_COUNT][144];", "", "#endif", ""]
    (GENESIS / "src/generated/smw_message.c").write_text("\n".join(c), encoding="utf-8", newline="\n")
    (GENESIS / "inc/smw_message.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    print(len(used), "letras")


if __name__ == "__main__":
    main()
