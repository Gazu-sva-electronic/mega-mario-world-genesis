#!/usr/bin/env python3
"""Export the fully expanded level-105 Map16 map from a decomp WRAM dump.

`LoadLevel` and the decomp object handlers have already decoded every level
object into blocks_map16_table_lo/hi. This reads that runtime result directly
instead of reimplementing each level-object handler in the Genesis renderer.
"""

from __future__ import annotations

import argparse
import json
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_WRAM = ROOT / "tools/emulators/snes_yi1_reference_repro/wram_video_3600.bin"
DEFAULT_OUT = ROOT / "src/generated"
SCREEN_BASE = 0xC800
SCREEN_STRIDE = 0x1B0  # kLevelDataLayout_StdHoriz: 16 Map16 columns x 27 rows
LOW_TABLE = 0xC800
HIGH_TABLE = 0x1C800
SCREENS = 20
SCREEN_WIDTH = 16
HEIGHT = 27


def c_array(values: list[int]) -> str:
    rows = []
    for start in range(0, len(values), 8):
        rows.append("    " + ", ".join(f"0x{v:04X}" for v in values[start:start + 8]) + ",")
    return (f"const u16 smw105RuntimeLevelMap16[SMW105_RUNTIME_MAP16_WIDTH * "
            f"SMW105_RUNTIME_MAP16_HEIGHT] = {{\n" + "\n".join(rows) + "\n};\n")


def extract(wram: bytes) -> list[int]:
    if len(wram) != 0x20000:
        raise ValueError(f"WRAM debe ser 128 KiB; tiene {len(wram)} bytes")
    result = [0] * (SCREENS * SCREEN_WIDTH * HEIGHT)
    for screen in range(SCREENS):
        screen_base = SCREEN_BASE + screen * SCREEN_STRIDE
        for y in range(HEIGHT):
            for x in range(SCREEN_WIDTH):
                address = screen_base + y * SCREEN_WIDTH + x
                low = wram[LOW_TABLE + address - SCREEN_BASE]
                high = wram[HIGH_TABLE + address - SCREEN_BASE]
                result[y * SCREENS * SCREEN_WIDTH + screen * SCREEN_WIDTH + x] = low | (high << 8)
    return result


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--wram", type=Path, default=DEFAULT_WRAM)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUT)
    args = parser.parse_args()

    values = extract(args.wram.read_bytes())
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "smw105_runtime_level_map16.bin").write_bytes(struct.pack(">" + "H" * len(values), *values))
    (args.output / "smw105_runtime_level_map16.c").write_text(
        '#include "smw105_runtime_level_map.h"\n\n' + c_array(values), encoding="utf-8")
    header = (
        "/* Generated from smw/src/smw_05.c Map16 WRAM layout after LoadLevel. */\n"
        "#ifndef SMW105_RUNTIME_LEVEL_MAP_H\n#define SMW105_RUNTIME_LEVEL_MAP_H\n"
        "#include <genesis.h>\n"
        f"#define SMW105_RUNTIME_MAP16_WIDTH {SCREENS * SCREEN_WIDTH}\n"
        f"#define SMW105_RUNTIME_MAP16_HEIGHT {HEIGHT}\n"
        "extern const u16 smw105RuntimeLevelMap16[SMW105_RUNTIME_MAP16_WIDTH * SMW105_RUNTIME_MAP16_HEIGHT];\n"
        "#endif\n"
    )
    (ROOT / "inc/smw105_runtime_level_map.h").write_text(header, encoding="utf-8")
    (args.output / "smw105_runtime_level_map16.json").write_text(json.dumps({
        "source": "decomp SNES WRAM after LoadLevel, blocks_map16_table_lo/hi",
        "wram_dump": args.wram.resolve().relative_to(ROOT).as_posix(),
        "source_files": ["smw/src/smw_05.c:InitializeMap16Pointers", "smw/src/smw_0d.c:level object handlers"],
        "low_table": f"0x{LOW_TABLE:05X}",
        "high_table": f"0x{HIGH_TABLE:05X}",
        "screen_base": f"0x{SCREEN_BASE:04X}",
        "screen_stride": f"0x{SCREEN_STRIDE:X}",
        "screens": SCREENS,
        "width_map16": SCREENS * SCREEN_WIDTH,
        "height_map16": HEIGHT,
        "empty_map16_id": "0x0025",
        "map16_ids_present": len(set(values)),
    }, indent=2) + "\n", encoding="utf-8")
    print(f"Extraídos {len(values)} Map16; {len(set(values))} IDs distintos, mapa {SCREENS * SCREEN_WIDTH}x{HEIGHT}.")


if __name__ == "__main__":
    main()
