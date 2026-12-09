#!/usr/bin/env python3
"""Check converted SMW tile pixels, palette quantization and asset integrity."""

from __future__ import annotations

import argparse
import hashlib
import json
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_ASSETS = ROOT / "genesis" / "assets" / "smw_graphics"


def file_bytes(base: Path, record: dict) -> bytes:
    data = (base / record["file"]).read_bytes()
    if len(data) != record["bytes"]:
        raise ValueError(f"{record['file']}: tamaño no coincide con manifest")
    if hashlib.sha256(data).hexdigest() != record["sha256"]:
        raise ValueError(f"{record['file']}: SHA-256 no coincide con manifest")
    return data


def source_pixel(tile: bytes, bpp: int, x: int, y: int) -> int:
    bit = 7 - x
    value = ((tile[y * 2] >> bit) & 1) | (((tile[y * 2 + 1] >> bit) & 1) << 1)
    if bpp == 3:
        value |= ((tile[16 + y] >> bit) & 1) << 2
    return value


def genesis_pixel(tile: bytes, x: int, y: int) -> int:
    packed = tile[y * 4 + x // 2]
    return (packed >> 4) & 15 if x % 2 == 0 else packed & 15


def expected_rgb333(color: int) -> int:
    r, g, b = color & 31, color >> 5 & 31, color >> 10 & 31
    return (((b * 7 + 15) // 31) << 9) | (((g * 7 + 15) // 31) << 5) | (((r * 7 + 15) // 31) << 1)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--assets", type=Path, default=DEFAULT_ASSETS)
    args = parser.parse_args()
    base = args.assets.resolve()
    manifest = json.loads((base / "manifest.json").read_text(encoding="utf-8"))
    checked_files = 0
    checked_tiles = 0

    for record in manifest["gfx_files"]:
        source_path = base / "gfx" / record["source"]["file"]
        genesis_path = base / "gfx" / record["genesis"]["file"]
        source = file_bytes(source_path.parent, record["source"])
        converted = file_bytes(genesis_path.parent, record["genesis"])
        bpp = int(record["source_format"].split()[1].removesuffix("bpp"))
        bytes_per_tile = 24 if bpp == 3 else 16
        count = record["tiles"]
        if len(source) != count * bytes_per_tile or len(converted) != count * 32:
            raise ValueError(f"GFX {record['id']:02X}: bytes por tile/cantidad inválidos")
        for t in range(count):
            src_tile = source[t * bytes_per_tile:(t + 1) * bytes_per_tile]
            dst_tile = converted[t * 32:(t + 1) * 32]
            synthesize_plane3 = bpp == 3 and record["id"] in (1, 23) and (t >= 0x7E or 0x6E <= t < 0x70)
            for y in range(8):
                for x in range(8):
                    expected = source_pixel(src_tile, bpp, x, y)
                    if synthesize_plane3:
                        # Matches the decomp's OR of all three source planes.
                        bit = 7 - x
                        mask = ((src_tile[y * 2] | src_tile[y * 2 + 1] | src_tile[16 + y]) >> bit) & 1
                        expected |= mask << 3
                    actual = genesis_pixel(dst_tile, x, y)
                    if actual != expected:
                        raise ValueError(f"GFX {record['id']:02X} tile {t} pixel ({x},{y}): {actual:X} != {expected:X}")
            checked_tiles += 1
        checked_files += 2

    for palette in manifest["palettes"]:
        src_rec = palette["source_snes_bgr555"]
        dst_rec = palette["genesis_rgb333"]
        src = file_bytes(base / "palettes", src_rec)
        dst = file_bytes(base / "palettes", dst_rec)
        colors = palette["colors"]
        if len(src) != colors * 2 or len(dst) != colors * 2:
            raise ValueError(f"Paleta {palette['name']}: tamaño inválido")
        for i in range(colors):
            snes = struct.unpack_from("<H", src, i * 2)[0]
            genesis = struct.unpack_from(">H", dst, i * 2)[0]
            if genesis != expected_rgb333(snes):
                raise ValueError(f"Paleta {palette['name']} color {i}: conversión RGB333 incorrecta")
        checked_files += 2

    for category in ("stripe_image_streams_snes_native", "layer3_image_streams_snes_stripe_commands"):
        for record in manifest[category]:
            file_bytes(base / ("stripe" if category.startswith("stripe") else "layer3"), record)
            checked_files += 1
    for record in manifest["gfx32_gfx33_special_source_blocks"]:
        file_bytes(base / "gfx", record)
        checked_files += 1

    if len(manifest["upload_sets"]) != 52:
        raise ValueError("El manifiesto no contiene las 52 selecciones fuente")
    print(f"OK: {checked_files} archivos íntegros; {checked_tiles} tiles verificados pixel a pixel; "
          f"{sum(p['colors'] for p in manifest['palettes'])} colores RGB333 verificados.")
    print("OK: los archivos GFX y las 52 selecciones derivan del manifiesto generado desde las tablas del decomp.")


if __name__ == "__main__":
    main()
