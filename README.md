# Mega Mario World — Native Sega Genesis Port

[![Platform](https://img.shields.io/badge/Platform-Sega%20Genesis%2FMega%20Drive-blue)](https://en.wikipedia.org/wiki/Sega_Genesis)
[![SDK](https://img.shields.io/badge/SDK-SGDK%202.11-green)](https://github.com/Stephane-D/SGDK)
[![Language](https://img.shields.io/badge/Language-C%20%2F%20Assembly-orange)](https://en.wikipedia.org/wiki/C_(programming_language))
[![Build](https://img.shields.io/badge/Build-Passing-brightgreen)]()
[![License](https://img.shields.io/badge/License-MIT-yellow)](LICENSE)

A faithful **native port of Super Mario World (SNES) to Sega Genesis/Mega Drive**, built from the ground up using the [SMW decompilation](https://github.com/snesrev/smw) as reference. No emulation — pure Genesis hardware code running on SGDK.

---

## 🎮 Current State

| Feature | Status |
|---------|--------|
| **Title Screen** | ✅ Complete (Nintendo Presents → Title → Menu) |
| **Overworld Map** | ✅ Yoshi's Island map with level entry |
| **"MARIO START!" Sequence** | ✅ Frame-accurate to SNES |
| **Level 105 (Yoshi's Island 1)** | 🟡 Playable — physics, collision, camera, Layer 2 parallax |
| **Player Physics** | ✅ Sub-pixel precision, slopes, state machine (walk/run/jump/swim/climb/spin/cape) |
| **Collision System** | ✅ Map16-based, slope detection, redirect tiles, wall-run |
| **Graphics Pipeline** | ✅ SNES 3bpp/4bpp → Genesis 4bpp, palette remapping, VRAM deduplication |
| **HUD** | ✅ Lives, coins, score, timer, powerup icon |
| **Goal Tape** | ✅ Detection works, sequence triggers overworld return |
| **Enemies** | 🟡 Rex extracted, behavior WIP |
| **Power-ups** | 🟡 Mushroom/Flower/Star/Feather logic in physics, graphics WIP |
| **Additional Levels** | ⏳ Extraction tools ready, not yet integrated |

---

## 🏗️ Architecture

```
genesis/
├── src/
│   ├── boot/           # ROM header, SEGA logo
│   ├── core/           # Physics engine (ported from SMW decomp)
│   │   ├── physics.c        # Main physics tick, collision, state machine
│   │   └── player_smw.c     # SMW-specific player behavior
│   ├── engine/         # Game systems
│   │   ├── player.c         # Rendering, animation, palette
│   │   ├── world.c          # Level 105 Map16, camera, Layer 2, blocks
│   │   ├── enemies.c        # Enemy spawning/behavior
│   │   ├── items.c          # Power-ups, coins, bounce blocks
│   │   ├── hud.c            # Heads-up display
│   │   ├── title.c          # Title screen sequence
│   │   ├── overworld.c      # Overworld map navigation
│   │   ├── intro.c          # Yoshi's House welcome message
│   │   ├── goal.c           # Goal tape sequence
│   │   └── message.c        # In-level message boxes
│   ├── platform/       # Hardware abstraction
│   │   └── genesis/physics_adapter.c  # Bridges physics ↔ world queries
│   └── generated/      # Auto-generated from SMW assets (do not edit manually)
├── inc/                # Public headers
├── tools/              # Python extraction/ conversion tools
│   ├── extract_smw_level.py          # Level 105 Map16 + sprites
│   ├── extract_smw105_assets.py      # GFX, palettes, Map16 tables
│   ├── extract_smw105_runtime_*.py   # Runtime VRAM/WRAM captures
│   ├── convert_all_smw_graphics.py   # All 50 GFX banks
│   └── verify_smw_graphics.py        # Pixel-perfect validation
├── assets/             # Converted graphics (source of truth)
├── doc/                # Technical documentation
└── build.bat           # Windows build script (uses SGDK)
```

---

## 🛠️ Build Environment

### Requirements

| Tool | Version | Purpose |
|------|---------|---------|
| **SGDK** | 2.11 | Sega Genesis Development Kit |
| **Python** | 3.10+ | Asset extraction/conversion tools |
| **Make** | GNU Make 4.3+ | Build system (included with SGDK) |
| **GCC** | m68k-elf 12.x | 68000 cross-compiler (included with SGDK) |

### SGDK Installation

1. Download [SGDK 2.11](https://github.com/Stephane-D/SGDK/releases/tag/v2.11)
2. Extract to `C:\sgdk` (or any path)
3. Add `C:\sgdk\bin` to your **PATH** environment variable
4. Verify: `make -v` should show GNU Make

> **Note**: The build script (`build.bat`) defaults to `C:\sgdk`. Override with `set GDK=your\path` if installed elsewhere.

---

## 🚀 Building

### Quick Build (Windows)

```cmd
cd genesis
build.bat
```

Output: `out/rom.bin` (~640 KB)

### Clean Build

```cmd
build.bat clean
build.bat
```

### Development Build with VDP Trace

For debugging VRAM/VDP state in emulators:

```cmd
make "EXTRA_FLAGS=-DMD_VDP_TRACE" -f makefile.gen
```

Then in emulator: `START + B` captures BG A, `START + A` captures BG B, etc. to work RAM.

---

## 🐍 Asset Extraction & Conversion Pipeline

All tools run from the `genesis/` directory unless noted.

### 1. Full SMW Asset Extraction (from `../smw` decompilation)

```cmd
cd ..\smw
python assets/restool.py --extract-from-rom
# Generates smw_assets.dat (178 resources, verified against smw.sfc)
```

### 2. Convert All 50 GFX Banks

```cmd
cd ..\genesis
python tools/convert_all_smw_graphics.py
# Output: assets/smw_graphics/ (4bpp Genesis format, palettes RGB333, manifest)
```

### 3. Verify Graphics Conversion

```cmd
python tools/verify_smw_graphics.py
# Pixel-perfect comparison against SNES planar→4bpp conversion
```

### 4. Extract Level 105 Runtime Assets

```cmd
# From SNES emulator captures (requires snes_run.py + lr_run.py setup)
python tools/extract_smw105_assets.py
python tools/extract_smw105_runtime_tiles.py
python tools/extract_smw105_runtime_map.py --wram tools/emulators/wram_dump.bin
python tools/extract_smw105_slope_tables.py
```

### 5. Validate Runtime VRAM/Palettes

```cmd
python tools/verify_smw105_vram_tiles.py
python tools/convert_smw105_runtime_palettes.py
```

---

## 🎮 Controls (Genesis 6-Button Pad)

| Button | Action |
|--------|--------|
| **D-Pad** | Move / Duck / Look up |
| **B** | Jump / Swim |
| **C** | Run / Shoot fireball (with Flower) / Spin jump |
| **A** | Run (alt) / Cape flight |
| **START** | Pause |
| **START + DOWN** | Drop reserve item |
| **MODE** | Drop reserve item (alt) |

---

## 📚 Technical Documentation

- [`doc/motor-y-referencia.md`](doc/motor-y-referencia.md) — Engine design & SMW decompilation mapping
- [`tools/emulators/README.md`](tools/emulators/README.md) — Emulator capture setup

---

## 🔬 Validation Methodology

This port validates correctness at multiple levels:

1. **Asset-level**: Pixel-perfect GFX conversion verified (`verify_smw_graphics.py`)
2. **VRAM-level**: Runtime VRAM captures compared byte-for-byte between SNES (bsnes/GPGX) and Genesis (SGDK)
3. **WRAM-level**: Level Map16 extracted from live SNES WRAM at frame 3600, matches Genesis collision/render grid
4. **Physics-level**: Sub-pixel position, velocity, state machine match SMW decompilation tables
5. **Behavioral**: Camera scroll, Layer 2 parallax, goal tape detection match SNES frame-by-frame

---

## 📦 Repository Structure for Contributors

```
Mega_Mario_World/
├── genesis/           # This port (SGDK project)
│   ├── src/           # Hand-written C code
│   ├── inc/           # Headers
│   ├── generated/     # Auto-generated (gitignored in CI, tracked for reproducibility)
│   ├── assets/        # Converted graphics (tracked)
│   ├── tools/         # Python extraction tools
│   └── doc/           # Documentation
├── smw/               # SMW decompilation submodule (reference only)
└── sega-genesis-sgdk/ # SGDK submodule (optional, for CI)
```

---

## 🤝 Contributing

1. **Physics/Engine**: Modify `src/core/physics.c` and `src/core/player_smw.c` — these are direct ports from SMW decomp, keep parity
2. **Game Systems**: Work in `src/engine/*.c` — follow SGDK patterns
3. **Assets**: Run extraction tools, don't edit `generated/` or `assets/` manually
4. **New Levels**: Use `tools/extract_smw_level.py` as template

### Code Style

- C99, SGDK conventions
- `snake_case` for functions/variables
- `PascalCase` for types
- Comments in Spanish (project convention)

---

## 📄 License

**MIT License** — See [LICENSE](LICENSE)

> **Disclaimer**: This is a fan project for educational/research purposes. Super Mario World © Nintendo. No copyrighted assets are distributed — this repository contains only original code and conversion tools. You must provide your own legal SMW ROM for asset extraction.

---

## 📖 Based On

This port was developed by studying and referencing the **[SMW Decompilation Project](https://github.com/snesrev/smw)** by the SNESRev team. Their exhaustive reverse-engineering work (C code reconstruction, variable mapping, routine documentation) made this faithful port possible. No decompiled code is copied directly — all Genesis code is original, written from scratch following the decompilation's logic and data structures.

---

## 🙏 Acknowledgments

- **[SMW Decompilation Project](https://github.com/snesrev/smw)** — The definitive reference for SMW's engine
- **[SGDK](https://github.com/Stephane-D/SGDK)** — Stephane Dallongeville's excellent Genesis dev kit
- **[Genesis Plus GX](https://github.com/ekeeke/Genesis-Plus-GX)** — Accurate emulator for validation
- **bsnes/higan** — Cycle-accurate SNES reference

---

## 📊 Build Info (for reproducibility)

```
SGDK:        2.11
GCC:         m68k-elf-gcc 12.2.0
Make:        GNU Make 4.3
Python:      3.11+
ROM Size:    640 KB (512 KB ROM + 128 KB overhead)
VRAM Usage:  ~48 KB / 64 KB (tiles + tilemaps)
RAM Usage:   ~40 KB / 64 KB work RAM
```

*Last verified: December 2026*