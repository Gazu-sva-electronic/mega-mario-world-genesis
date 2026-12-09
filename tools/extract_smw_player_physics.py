"""Copia del decomp las tablas de HandlePlayerPhysics y SetPlayerPose que usa src/core/player_smw.c.

Las tablas se leen tal cual de smw/src/smw_00.c (y WalkingPoseCount de la ROM, ROM $00DC78, como
hace smw/assets/compile_resources.py), sin escribirlas a mano: physics.c tenía copias con nombres
cambiados y una (velocidades máximas, DATA_00D535) incompleta.

Genera src/generated/smw_player_physics_tables.c e inc/smw_player_physics_tables.h.
Uso, desde genesis/: python tools/extract_smw_player_physics.py
"""
import re
import sys
from pathlib import Path

GENESIS = Path(__file__).resolve().parents[1]
DECOMP = GENESIS.parent / "smw"

TABLES = [  # nombre en el decomp, nombre en C, tipo
    ("kHandlePlayerPhysics_MarioAccel", "smwPhysMarioAccel", "u16"),
    ("kHandlePlayerPhysics_DATA_00D535", "smwPhysMaxSpeed", "u8"),
    ("kHandlePlayerPhysics_DATA_00D5C9", "smwPhysSlopeTargetSpeed", "u16"),
    ("kHandlePlayerPhysics_DATA_00D2CD", "smwPhysFriction", "u16"),
    ("kHandlePlayerPhysics_DATA_00D5EB", "smwPhysPMeterDelta", "u8"),
    ("kHandlePlayerPhysics_JumpHeightTable", "smwPhysJumpSpeed", "u8"),
    ("kHandlePlayerPhysics_DATA_00D7A5", "smwPhysGravity", "u8"),
    ("kHandlePlayerPhysics_DATA_00D7AF", "smwPhysMaxFallSpeed", "u8"),
    ("kSetPlayerPose_AnimationSpeedTable", "smwPoseAnimSpeed", "u8"),
    # Cuestas: el tileset 0 (hierba, el de YI1) y el 7 usan $E5C8 (smw_05.c:451); el resto $E55E
    ("kSlopeSteepness_e5c8", "smwSlopeSteepnessTileset0", "u8"),
]


def main() -> None:
    source = (DECOMP / "src" / "smw_00.c").read_text(encoding="utf-8")
    sys.path.insert(0, str(DECOMP / "assets"))
    import util  # pylint: disable=import-outside-toplevel
    util.load_rom(str((DECOMP / "smw.sfc").resolve()))

    out_h = ["/* Generado por tools/extract_smw_player_physics.py. No editar. */",
             "#ifndef SMW_PLAYER_PHYSICS_TABLES_H", "#define SMW_PLAYER_PHYSICS_TABLES_H", "",
             "#include <genesis.h>", ""]
    out_c = ["/* Generado por tools/extract_smw_player_physics.py desde smw/src/smw_00.c. No editar. */",
             '#include "smw_player_physics_tables.h"', ""]
    for decomp_name, c_name, ctype in TABLES:
        m = re.search(r"(?:static )?const uint(8|16) " + decomp_name + r"\[(\d+)\] = \{([^}]*)\}", source)
        if not m:
            raise SystemExit(f"No encuentro {decomp_name} en smw_00.c")
        values = [int(v.strip(), 0) for v in m.group(3).split(",") if v.strip()]
        if len(values) != int(m.group(2)):
            raise SystemExit(f"{decomp_name}: {len(values)} valores, se esperaban {m.group(2)}")
        width = 4 if ctype == "u16" else 2
        out_h.append(f"extern const {ctype} {c_name}[{len(values)}]; /* {decomp_name} */")
        rows = [", ".join(f"0x{v:0{width}X}" for v in values[i:i + 12]) for i in range(0, len(values), 12)]
        out_c.append(f"const {ctype} {c_name}[{len(values)}] = {{\n    " + ",\n    ".join(rows) + ",\n};\n")
    walking = list(util.get_bytes(0xDC78, 4))
    out_h.append("extern const u8 smwPoseWalkingCount[4]; /* kSetPlayerPose_WalkingPoseCount, ROM $00DC78 */")
    out_c.append("const u8 smwPoseWalkingCount[4] = { " + ", ".join(f"0x{v:02X}" for v in walking) + " };\n")
    out_h += ["", "#endif", ""]
    (GENESIS / "inc" / "smw_player_physics_tables.h").write_text("\n".join(out_h), encoding="utf-8", newline="\n")
    (GENESIS / "src" / "generated" / "smw_player_physics_tables.c").write_text("\n".join(out_c), encoding="utf-8", newline="\n")
    print(f"{len(TABLES) + 1} tablas generadas")


if __name__ == "__main__":
    main()
