#!/usr/bin/env python3
"""Compare the level-105 Genesis tile bank against captured SNES VRAM."""

from __future__ import annotations

import argparse
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def snes_pixel(tile: bytes, x: int, y: int) -> int:
    bit = 7 - x
    return ((tile[y * 2] >> bit) & 1) | (((tile[y * 2 + 1] >> bit) & 1) << 1) | \
           (((tile[16 + y * 2] >> bit) & 1) << 2) | (((tile[17 + y * 2] >> bit) & 1) << 3)


def genesis_pixel(tile: bytes, x: int, y: int) -> int:
    value = tile[y * 4 + x // 2]
    return value >> 4 if not (x & 1) else value & 15


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vram", type=Path, default=ROOT / "genesis/tools/emulators/snes_yi1_vram_3600.bin")
    parser.add_argument("--tiles", type=Path, default=ROOT / "genesis/src/generated/smw105_runtime_gfx_000_3ff.bin")
    parser.add_argument("--unique-tiles", type=Path, default=ROOT / "genesis/src/generated/smw105_runtime_gfx_unique.bin")
    parser.add_argument("--remap", type=Path, default=ROOT / "genesis/src/generated/smw105_runtime_tile_remap.bin")
    args = parser.parse_args()
    source = args.vram.read_bytes()
    converted = args.tiles.read_bytes()
    unique = args.unique_tiles.read_bytes()
    remap_bytes = args.remap.read_bytes()
    if len(source) != 0x10000 or len(converted) != 0x8000:
        raise ValueError(f"Tamaño inesperado: VRAM={len(source)} bytes, Genesis={len(converted)} bytes")
    if len(remap_bytes) != 0x800 or len(unique) % 32:
        raise ValueError(f"Tamaño inválido de optimización: tiles={len(unique)}, remap={len(remap_bytes)}")
    remap = [int.from_bytes(remap_bytes[i:i + 2], "big") for i in range(0, len(remap_bytes), 2)]
    if max(remap) >= len(unique) // 32:
        raise ValueError("El remap apunta fuera del banco Genesis optimizado")
    if len(set(unique[i:i + 32] for i in range(0, len(unique), 32))) != len(unique) // 32:
        raise ValueError("El banco optimizado contiene patrones duplicados")

    checked = 0
    for tile_id in range(0x400):
        snes = source[tile_id * 32:(tile_id + 1) * 32]
        genesis = converted[tile_id * 32:(tile_id + 1) * 32]
        for y in range(8):
            for x in range(8):
                expected = snes_pixel(snes, x, y)
                actual = genesis_pixel(genesis, x, y)
                if expected != actual:
                    raise ValueError(f"Tile ${tile_id:03X}, pixel ({x},{y}): SNES {expected:X} != Genesis {actual:X}")
                checked += 1
        optimized = unique[remap[tile_id] * 32:(remap[tile_id] + 1) * 32]
        if optimized != converted[tile_id * 32:(tile_id + 1) * 32]:
            raise ValueError(f"El remap optimizado no reconstruye el tile SNES ${tile_id:03X}")
    print(f"OK: {checked} píxeles verificados; 1024 índices remapean a {len(unique) // 32} patrones únicos, sin pérdida.")


if __name__ == "__main__":
    main()
