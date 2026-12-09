"""Extrae el color parpadeante amarillo de SMW (monedas, bloques ?, monedas Yoshi) para Genesis.

En el SNES, el color CGRAM $64 (paleta 6, índice 4) no es fijo: cada cuadro
UploadLevelAnimations_YellowFlash (smw/src/smw_00.c) escribe en él la palabra
kGlobalPalettes_Flashing[(counter_local_frames & 0x1C) >> 2] (ROM $00B60C,
ver smw/assets/compile_resources.py). La captura CGRAM usada para las paletas
de Genesis solo guarda el valor de reserva del espejo en WRAM (magenta), así que
los píxeles de ese color salían magenta.

Este script convierte los 8 tonos a RGB333 con el mismo redondeo que
convert_smw105_runtime_palettes.py y localiza en qué color de qué paleta Genesis
quedó el valor de reserva, para que el juego lo anime igual que el SNES.

Genera src/generated/smw_flashing_palette.c e inc/smw_flashing_palette.h.
Uso, desde genesis/: python tools/extract_smw_flashing_palette.py
"""
import json
import struct
import sys
from pathlib import Path

GENESIS = Path(__file__).resolve().parents[1]
DECOMP = GENESIS.parent / "smw"
CGRAM = GENESIS / "tools" / "emulators" / "snes_yi1_cgram_3600.bin"
VARIANTS = GENESIS / "src" / "generated" / "smw105_palette_variants.json"
FLASH_CGRAM_INDEX = 0x64
FLASH_ROM_ADDRESS = 0x00B60C
FLASH_STEPS = 8


def bgr555_to_rgb333(color: int) -> int:
    r, g, b = color & 31, (color >> 5) & 31, (color >> 10) & 31
    q = lambda value: (value * 7 + 15) // 31
    return (q(r) << 1) | (q(g) << 5) | (q(b) << 9)


def main() -> None:
    sys.path.insert(0, str(DECOMP / "assets"))
    import util  # pylint: disable=import-outside-toplevel

    util.load_rom(str((DECOMP / "smw.sfc").resolve()))
    flashing = [bgr555_to_rgb333(c) for c in util.get_words(FLASH_ROM_ADDRESS, FLASH_STEPS)]

    cgram = struct.unpack("<256H", CGRAM.read_bytes())
    placeholder = bgr555_to_rgb333(cgram[FLASH_CGRAM_INDEX])
    manifest = json.loads(VARIANTS.read_text(encoding="utf-8"))
    snes_palette = FLASH_CGRAM_INDEX // 16
    genesis_palette = manifest["source_palette_selectors"][snes_palette]
    colors = [int(c, 16) for c in manifest["palette_rgb333"][genesis_palette]]
    if placeholder not in colors:
        raise SystemExit(f"El color de reserva {placeholder:03X} no está en la paleta Genesis {genesis_palette}")
    index = genesis_palette * 16 + colors.index(placeholder) + 1  # palette_rgb333 omite el índice 0

    header = GENESIS / "inc" / "smw_flashing_palette.h"
    header.write_text(
        "/* Generado por tools/extract_smw_flashing_palette.py. No editar. */\n"
        "#ifndef SMW_FLASHING_PALETTE_H\n#define SMW_FLASHING_PALETTE_H\n\n"
        "#include <genesis.h>\n\n"
        f"/* CRAM que ocupa el color SNES ${FLASH_CGRAM_INDEX:02X} (paleta Genesis {genesis_palette}). */\n"
        f"#define SMW_FLASH_CRAM_INDEX {index}\n"
        f"#define SMW_FLASH_STEPS {FLASH_STEPS}\n\n"
        "extern const u16 smwFlashingYellow[SMW_FLASH_STEPS];\n\n#endif\n",
        encoding="utf-8", newline="\n")
    source = GENESIS / "src" / "generated" / "smw_flashing_palette.c"
    source.write_text(
        "/* Generado por tools/extract_smw_flashing_palette.py. No editar.\n"
        f" * kGlobalPalettes_Flashing (ROM ${FLASH_ROM_ADDRESS:06X}), BGR555 -> RGB333. */\n"
        "#include \"smw_flashing_palette.h\"\n\n"
        "const u16 smwFlashingYellow[SMW_FLASH_STEPS] = {\n    "
        + ", ".join(f"0x{c:04X}" for c in flashing) + ",\n};\n",
        encoding="utf-8", newline="\n")
    print(f"Color de reserva {placeholder:03X} -> CRAM {index}; tonos: "
          + " ".join(f"{c:03X}" for c in flashing))


if __name__ == "__main__":
    main()
