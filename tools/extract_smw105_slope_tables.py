#!/usr/bin/env python3
"""Copy the SMW grassland slope lookup tables into a Genesis C header."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT.parent / "smw" / "src" / "smw_00.c"
OUTPUT = ROOT / "src" / "generated" / "smw105_slope_tables.h"
NAMES = (
    "kSlopeSteepness_e55e",
    "kSlopeDataTables_ShapeOfSlope",
    "kSlopeDataTables_Player",
    "kSlopeDataTables_Player_StationaryYSpeed",
    "kSlopeDataTables_Player_TowardsPeakYSpeed",
    "kSlopeDataTables_Player_SnapToSlopeDistance",
    "kSlopeDataTables_SlopeType",
    "kGetPlayerLevelCollisionMap16ID_DATA_00E832",
    "kGetPlayerLevelCollisionMap16ID_DATA_00E89C",
)


def main() -> None:
    source = SOURCE.read_text(encoding="utf-8")
    arrays = []
    for name in NAMES:
        match = re.search(
            rf"(?:static const uint8|const uint16|const uint8)\s+{name}\[(\d+)\]\s*=\s*\{{([^}}]+)\}}",
            source,
            re.S,
        )
        if not match:
            raise SystemExit(f"No se encontró {name} en {SOURCE}")
        count = int(match.group(1))
        values = [int(value.strip(), 0) for value in match.group(2).split(",") if value.strip()]
        if len(values) != count:
            raise SystemExit(f"{name}: se esperaban {count} valores y se leyeron {len(values)}")
        arrays.append((name, count, values, "u16" if name.endswith("DATA_00E832") or name.endswith("DATA_00E89C") else "u8"))

    lines = [
        "/* Generated from smw/src/smw_00.c slope collision tables. */",
        "#ifndef SMW105_SLOPE_TABLES_H",
        "#define SMW105_SLOPE_TABLES_H",
        '#include "types.h"',
    ]
    for name, count, values, c_type in arrays:
        lines.append(f"static const {c_type} {name}[{count}] = {{")
        width = 8 if c_type == "u8" else 4
        per_line = 16 if c_type == "u8" else 8
        for offset in range(0, count, per_line):
            lines.append("    " + ", ".join(f"0x{value:0{width}X}" for value in values[offset : offset + per_line]) + ",")
        lines.append("};")
    lines.append("#endif")
    OUTPUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Extraídas las tablas fuente de pendientes: {OUTPUT}")


if __name__ == "__main__":
    main()
