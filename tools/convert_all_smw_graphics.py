#!/usr/bin/env python3
"""Extract and convert the vanilla SMW graphics catalogue for SGDK.

The source tables and upload conversion are read from the decomp. Output files
are data assets, not linked into the game automatically: level-specific
selection, tilemaps, palette slots and special graphics routines still belong
to the native Genesis renderer.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DECOMP = ROOT / "smw"
DEFAULT_OUT = ROOT / "genesis" / "assets" / "smw_graphics"

PALETTES = {
    "sky": (0x00B0A0, 16), "background": (0x00B0B0, 96),
    "layer3": (0x00B170, 16), "foreground": (0x00B190, 96),
    "objects": (0x00B250, 60), "player": (0x00B2C8, 40),
    "sprites": (0x00B318, 84), "yoshi_berry": (0x00B674, 21),
    "flashing": (0x00B60C, 16), "overworld_objects": (0x00B528, 42),
    "overworld_sprites": (0x00B57C, 56), "overworld_b5ec": (0x00B5EC, 16),
    "overworld_areas": (0x00B3D8, 168),
    "overworld_areas_passed": (0x00B732, 168), "bowser": (0x00B69E, 56),
    "layer3_smasher": (0x00B66C, 4),
}


def table(source: str, name: str, size: int) -> list[int]:
    match = re.search(rf"{re.escape(name)}\[{size}\]\s*=\s*\{{(.*?)\}}", source, re.S)
    if not match:
        raise ValueError(f"No se encontró {name}[{size}] en el decomp")
    values = [int(x, 16) for x in re.findall(r"0x([0-9a-f]+)", match.group(1), re.I)]
    if len(values) != size:
        raise ValueError(f"{name}: se esperaban {size} valores, hay {len(values)}")
    return values


def convert_tile(tile: bytes, opaque_mask: bool) -> bytes:
    """Apply UploadGraphicsFiles_UploadGFXFile then pack Genesis pixel nibbles."""
    if len(tile) != 24:
        raise ValueError(f"Tile 3bpp inválido: {len(tile)} bytes")
    out = bytearray()
    for y in range(8):
        p0, p1, p2 = tile[y * 2], tile[y * 2 + 1], tile[16 + y]
        p3 = (p0 | p1 | p2) if opaque_mask else 0
        for x in range(0, 8, 2):
            a, b = 7 - x, 6 - x
            c0 = ((p0 >> a) & 1) | (((p1 >> a) & 1) << 1) | (((p2 >> a) & 1) << 2) | (((p3 >> a) & 1) << 3)
            c1 = ((p0 >> b) & 1) | (((p1 >> b) & 1) << 1) | (((p2 >> b) & 1) << 2) | (((p3 >> b) & 1) << 3)
            out.append((c0 << 4) | c1)
    return bytes(out)


def convert_2bpp_tile(tile: bytes) -> bytes:
    """Expand SNES 2bpp planar tile bytes to Genesis 4bpp packed pixels."""
    if len(tile) != 16:
        raise ValueError(f"Tile 2bpp inválido: {len(tile)} bytes")
    out = bytearray()
    for y in range(8):
        p0, p1 = tile[y * 2], tile[y * 2 + 1]
        for x in range(0, 8, 2):
            a, b = 7 - x, 6 - x
            c0 = ((p0 >> a) & 1) | (((p1 >> a) & 1) << 1)
            c1 = ((p0 >> b) & 1) | (((p1 >> b) & 1) << 1)
            out.append((c0 << 4) | c1)
    return bytes(out)


def rgb333(color: int) -> int:
    # SNES BGR555 to Genesis xxxx BBB0 GGG0 RRR0, rounded to nearest.
    r, g, b = color & 31, (color >> 5) & 31, (color >> 10) & 31
    return (((b * 7 + 15) // 31) << 9) | (((g * 7 + 15) // 31) << 5) | (((r * 7 + 15) // 31) << 1)


def write(path: Path, data: bytes) -> dict:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    return {"file": path.name, "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--rom", type=Path, default=DECOMP / "smw.sfc")
    ap.add_argument("--output", type=Path, default=DEFAULT_OUT)
    args = ap.parse_args()
    sys.path.insert(0, str(DECOMP / "assets"))
    import util
    util.load_rom(str(args.rom.resolve()))

    src00 = (DECOMP / "src" / "smw_00.c").read_text(encoding="utf-8")
    gfx_sprite = table(src00, "kUploadGraphicsFiles_SpriteGFXList", 104)
    gfx_level = table(src00, "kUploadGraphicsFiles_FGAndBGGFXList", 104)
    lo, hi, bank = (util.get_bytes(a, 50) for a in (0xB992, 0xB9C4, 0xB9F6))
    gfx_dir = args.output / "gfx"
    records = []
    for gid in range(50):
        address = (bank[gid] << 16) | (hi[gid] << 8) | lo[gid]
        planar = bytes(util.decomp(address, util.get_byte))
        if len(planar) % 24 == 0 and len(planar) == 3072:
            bpp, tile_bytes, converter = 3, 24, convert_tile
        elif len(planar) % 16 == 0:
            bpp, tile_bytes, converter = 2, 16, None
        else:
            raise ValueError(f"GFX {gid:02X}: tamaño {len(planar)} no corresponde a tiles 2bpp/3bpp completos")
        packed = bytearray()
        tile_count = len(planar) // tile_bytes
        for t in range(tile_count):
            # The decomp's uploader synthesizes plane 3 only for GFX 1/23.
            plane3 = bpp == 3 and gid in (1, 23) and (t >= 0x7E or 0x6E <= t < 0x70)
            tile = planar[t * tile_bytes:(t + 1) * tile_bytes]
            packed += (convert_2bpp_tile(tile) if converter is None else converter(tile, plane3))
        rec = {"id": gid, "rom_address": f"{address:06X}", "tiles": tile_count,
               "source_format": f"SMW {bpp}bpp planar, {tile_bytes} bytes/tile",
               "genesis_format": "SGDK packed 4bpp, 32 bytes/tile",
               "source": write(gfx_dir / f"gfx_{gid:02x}_snes_planar.bin", planar),
               "genesis": write(gfx_dir / f"gfx_{gid:02x}_4bpp.bin", bytes(packed))}
        records.append(rec)

    # Preserve every canonical game-mode GFX selection with the exact VRAM
    # tile index implied by UploadGraphicsFiles' reversed source-array order.
    sets = []
    for kind, values, first_slot in (("sprites", gfx_sprite, 0x300), ("level_fg_bg", gfx_level, 0)):
        for setting in range(26):
            ids = values[setting * 4:setting * 4 + 4]
            sets.append({"kind": kind, "setting": setting,
                         "slots": [{"gfx_id": gid, "snes_vram_tile": first_slot + slot * 128,
                                    "tile_capacity": 128}
                                   for slot, gid in enumerate(ids)]})

    pal_dir = args.output / "palettes"
    palette_records = []
    for name, (address, count) in PALETTES.items():
        source_colors = util.get_words(address, count)
        # Store little-endian words, as SGDK's palette DMA consumes uint16 data.
        snes = b"".join(struct.pack("<H", c) for c in source_colors)
        genesis = b"".join(struct.pack(">H", rgb333(c)) for c in source_colors)
        palette_records.append({"name": name, "rom_address": f"{address:06X}", "colors": count,
                                "source_snes_bgr555": write(pal_dir / f"{name}_snes_bgr555.bin", snes),
                                "genesis_rgb333": write(pal_dir / f"{name}_genesis_rgb333.bin", genesis)})

    # Some scene palettes are literal arrays in the decomp instead of ROM
    # tables (ending/cutscene palettes). Convert those too, preserving names.
    embedded_names = set()
    for source_path in sorted((DECOMP / "src").glob("*.c")):
        source_text = source_path.read_text(encoding="utf-8")
        for match in re.finditer(
            r"(?:static\s+)?const\s+uint16\s+(k\w*[Pp]alette\w*)\s*\[\s*(\d+)\s*\]\s*=\s*\{([^}]*)\}",
            source_text, re.S,
        ):
            name, count_text, body = match.groups()
            if name in embedded_names:
                continue
            values = [int(value, 0) for value in re.findall(r"(?<![\w.])(?:0x[0-9a-fA-F]+|\d+)", body)]
            count = int(count_text)
            if len(values) != count:
                continue
            embedded_names.add(name)
            src_data = b"".join(struct.pack("<H", c) for c in values)
            gen_data = b"".join(struct.pack(">H", rgb333(c)) for c in values)
            palette_records.append({"name": name, "source_file": source_path.relative_to(ROOT).as_posix(),
                                    "colors": count,
                                    "source_snes_bgr555": write(pal_dir / f"{name.lower()}_snes_bgr555.bin", src_data),
                                    "genesis_rgb333": write(pal_dir / f"{name.lower()}_genesis_rgb333.bin", gen_data)})

    # Extract source-specific animation stripe streams and Layer 3 compressed
    # images intact. They need their own Genesis tilemap/animation interpreter;
    # flattening these command streams would change their meaning.
    def streams(table_addr: int, count: int, name: str) -> list[dict]:
        result = []
        for i in range(count):
            address = util.get_24(table_addr + i * 3)
            if name == "stripe":
                length, cursor = 0, address
                while True:
                    control = util.get_byte(cursor)
                    if control & 0x80:
                        length = cursor - address + 1
                        break
                    p2, p3 = util.get_byte(cursor + 2), util.get_byte(cursor + 3)
                    cursor += 4
                    length = cursor - address
                    cursor += 2 if p2 & 0x40 else (((p2 << 8) | p3) & 0x3FFF) + 1
                    length = cursor - address
            else:
                # Layer3 pointers use the same tilemap stripe command format
                # as the load-image stripe pointers, not the GFX LZ format.
                length, cursor = 0, address
                while True:
                    control = util.get_byte(cursor)
                    if control & 0x80:
                        length = cursor - address + 1
                        break
                    p2, p3 = util.get_byte(cursor + 2), util.get_byte(cursor + 3)
                    cursor += 4 + (2 if p2 & 0x40 else (((p2 << 8) | p3) & 0x3FFF) + 1)
            data = bytes(util.get_bytes(address, length))
            result.append({"index": i, "rom_address": f"{address:06X}",
                           **write(args.output / name / f"{name}_{i:02d}.snes.bin", data)})
        return result

    stripe_streams = streams(0x84D3, 85, "stripe")
    layer3_streams = streams(0x59000, 45, "layer3")
    # Decomp stores GFX32/33 decompressed source blocks separately. Keep these
    # raw because the runtime rearranges/transposes part of GFX32 for player art.
    gfx32_ptr = 0x80000 | util.get_word(0xB8D8)
    gfx33_ptr = 0x80000 | util.get_word(0xB88B)
    gfx32 = bytes(util.decomp(gfx32_ptr, util.get_byte))
    gfx33 = bytes(util.decomp(gfx33_ptr, util.get_byte))
    special = [write(gfx_dir / "gfx_32_decompressed_source.bin", gfx32),
               write(gfx_dir / "gfx_33_decompressed_source.bin", gfx33)]

    manifest = {
        "source": {"rom": str(args.rom.resolve()), "sha1": hashlib.sha1(util.ROM.ROM).hexdigest().upper()},
        "conversion": "Decomp tables kGraphicsPtrs, UploadGraphicsFiles and UploadGraphicsFiles_UploadGFXFile; SNES BGR555 rounded to Genesis RGB333.",
        "gfx_files": records, "gfx32_gfx33_special_source_blocks": special,
        "upload_sets": sets, "palettes": palette_records,
        "stripe_image_streams_snes_native": stripe_streams,
        "layer3_image_streams_snes_stripe_commands": layer3_streams,
        "limitations": ["GFX32/33 retain decomp's decompressed source layout; SMW's runtime rearrangement must be ported for each animation/state.",
                        "Stripe and Layer 3 streams are preserved in source command/compression format and require a Genesis-native decoder and VRAM scheduler.",
                        "All outputs are extracted; the game does not yet load every palette, tileset, sprite set, or scene automatically."]
    }
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Convertidos 50 bancos GFX 2/3bpp->4bpp, {len(palette_records)} paletas, 52 selecciones de carga y {len(stripe_streams)+len(layer3_streams)} flujos gráficos fuente.")
    print(f"Manifiesto: {args.output / 'manifest.json'}")


if __name__ == "__main__":
    main()
