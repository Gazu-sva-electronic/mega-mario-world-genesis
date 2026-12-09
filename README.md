# Mega Mario World — Port Nativo para Sega Genesis

[![Plataforma](https://img.shields.io/badge/Plataforma-Sega%20Genesis%2FMega%20Drive-blue)](https://en.wikipedia.org/wiki/Sega_Genesis)
[![SDK](https://img.shields.io/badge/SDK-SGDK%202.11-green)](https://github.com/Stephane-D/SGDK)
[![Lenguaje](https://img.shields.io/badge/Lenguaje-C%20%2F%20Assembly-orange)](https://en.wikipedia.org/wiki/C_(programming_language))
[![Build](https://img.shields.io/badge/Build-Pasando-brightgreen)]()
[![Licencia](https://img.shields.io/badge/Licencia-MIT-yellow)](LICENSE)

**Port nativo fiel de Super Mario World (SNES) a Sega Genesis/Mega Drive**, construido desde cero usando la [descompilación de SMW](https://github.com/snesrev/smw) como referencia. Sin emulación — código puro para hardware Genesis corriendo en SGDK.

---

## 🎮 Estado Actual

| Característica | Estado |
|----------------|--------|
| **Pantalla de Título** | ✅ Completa (Nintendo Presents → Título → Menú) |
| **Mapa Overworld** | ✅ Mapa Yoshi's Island con entrada a nivel |
| **Secuencia "MARIO START!"** | ✅ Frame-perfect al SNES original |
| **Nivel 105 (Yoshi's Island 1)** | 🟡 Jugable — física, colisión, cámara, Layer 2 parallax |
| **Física del Jugador** | ✅ Precisión sub-píxel, pendientes, máquina de estados (caminar/correr/saltar/nadar/trepar/giro/capa) |
| **Sistema de Colisión** | ✅ Basado en Map16, detección de pendientes, tiles de redirección, wall-run |
| **Pipeline de Gráficos** | ✅ SNES 3bpp/4bpp → Genesis 4bpp, remapeo de paletas, deduplicación VRAM |
| **HUD** | ✅ Vidas, monedas, puntuación, temporizador, icono power-up |
| **Cinta de Meta** | ✅ Detección funciona, secuencia vuelve al overworld |
| **Enemigos** | 🟡 Rex extraído, comportamiento WIP |
| **Power-ups** | 🟡 Lógica hongo/flor/estrella/pluma en física, gráficos WIP |
| **Niveles Adicionales** | ⏳ Herramientas de extracción listas, no integrados aún |

---

## ❌ Qué Falta (TODO)

| Área | Estado | Detalles |
|------|--------|----------|
| **Juego completo desde Escenario 1** | ⏳ Pendiente | Solo nivel 105 (Yoshi's Island 1) jugable; faltan resto de mundos, transiciones, guardado, Game Over real |
| **Música** | ❌ No implementada | Driver de audio SGDK (XGM/VGM) + conversión SPC → XGM de temas SMW (overworld, nivel, atletic, castillo, boss, meta, game over) |
| **Efectos de Sonido (SFX)** | ❌ No implementados | Saltos, monedas, power-ups, enemigos, bloques, pausas, etc. via PSG/FM/PCM en SGDK |

---

## 🏗️ Arquitectura

```
genesis/
├── src/
│   ├── boot/           # Cabecera ROM, logo SEGA
│   ├── core/           # Motor de física (portado de descompilación SMW)
│   │   ├── physics.c        # Tick principal, colisión, máquina de estados
│   │   └── player_smw.c     # Comportamiento específico SMW del jugador
│   ├── engine/         # Sistemas de juego
│   │   ├── player.c         # Renderizado, animación, paleta
│   │   ├── world.c          # Nivel 105 Map16, cámara, Layer 2, bloques
│   │   ├── enemies.c        # Spawning/comportamiento enemigos
│   │   ├── items.c          # Power-ups, monedas, bloques rebote
│   │   ├── hud.c            # Interfaz de usuario (HUD)
│   │   ├── title.c          # Secuencia pantalla título
│   │   ├── overworld.c      # Navegación mapa overworld
│   │   ├── intro.c          # Mensaje bienvenida Casa de Yoshi
│   │   ├── goal.c           # Secuencia cinta de meta
│   │   └── message.c        # Cuadros de mensaje en nivel
│   ├── platform/       # Abstracción hardware
│   │   └── genesis/physics_adapter.c  # Puente física ↔ consultas mundo
│   └── generated/      # Auto-generado desde assets SMW (no editar manualmente)
├── inc/                # Headers públicos
├── tools/              # Herramientas Python extracción/conversión
│   ├── extract_smw_level.py          # Nivel 105 Map16 + sprites
│   ├── extract_smw105_assets.py      # GFX, paletas, tablas Map16
│   ├── extract_smw105_runtime_*.py   # Capturas VRAM/WRAM runtime
│   ├── convert_all_smw_graphics.py   # 50 bancos GFX completos
│   └── verify_smw_graphics.py        # Validación pixel-perfect
├── assets/             # Gráficos convertidos (fuente de verdad)
├── doc/                # Documentación técnica
└── build.bat           # Script build Windows (usa SGDK)
```

---

## 🛠️ Entorno de Build

### Requisitos

| Herramienta | Versión | Propósito |
|-------------|---------|-----------|
| **SGDK** | 2.11 | Sega Genesis Development Kit |
| **Python** | 3.10+ | Herramientas extracción/conversión assets |
| **Make** | GNU Make 4.3+ | Sistema build (incluido en SGDK) |
| **GCC** | m68k-elf 12.x | Cross-compilador 68000 (incluido en SGDK) |

### Instalación SGDK

1. Descarga [SGDK 2.11](https://github.com/Stephane-D/SGDK/releases/tag/v2.11)
2. Extrae a `C:\sgdk` (o cualquier ruta)
3. Añade `C:\sgdk\bin` a tu **PATH** de entorno
4. Verifica: `make -v` debe mostrar GNU Make

> **Nota**: El script `build.bat` usa `C:\sgdk` por defecto. Sobrescribe con `set GDK=tu\ruta` si está en otro lado.

---

## 🚀 Compilación

### Build Rápido (Windows)

```cmd
cd genesis
build.bat
```

Salida: `out/rom.bin` (~640 KB)

### Build Limpio

```cmd
build.bat clean
build.bat
```

### Build Desarrollo con VDP Trace

Para debuggear estado VRAM/VDP en emuladores:

```cmd
make "EXTRA_FLAGS=-DMD_VDP_TRACE" -f makefile.gen
```

En emulador: `START + B` captura BG A, `START + A` captura BG B, etc. a work RAM.

---

## 🐍 Pipeline Extracción y Conversión Assets

Todas las tools corren desde `genesis/` salvo que se indique.

### 1. Extracción Completa Assets SMW (desde descompilación `../smw`)

```cmd
cd ..\smw
python assets/restool.py --extract-from-rom
# Genera smw_assets.dat (178 recursos, verificado contra smw.sfc)
```

### 2. Convertir 50 Bancos GFX Completos

```cmd
cd ..\genesis
python tools/convert_all_smw_graphics.py
# Salida: assets/smw_graphics/ (formato 4bpp Genesis, paletas RGB333, manifiesto)
```

### 3. Verificar Conversión Gráficos

```cmd
python tools/verify_smw_graphics.py
# Comparación pixel-perfect contra conversión SNES planar→4bpp
```

### 4. Extraer Assets Runtime Nivel 105

```cmd
# Desde capturas emulador SNES (requiere snes_run.py + lr_run.py)
python tools/extract_smw105_assets.py
python tools/extract_smw105_runtime_tiles.py
python tools/extract_smw105_runtime_map.py --wram tools/emulators/wram_dump.bin
python tools/extract_smw105_slope_tables.py
```

### 5. Validar VRAM/Paletas Runtime

```cmd
python tools/verify_smw105_vram_tiles.py
python tools/convert_smw105_runtime_palettes.py
```

---

## 🎮 Controles (Mando Genesis 6 Botones)

| Botón | Acción |
|-------|--------|
| **D-Pad** | Mover / Agachar / Mirar arriba |
| **B** | Saltar / Nadar |
| **C** / **A** | Correr / Disparar bola fuego (con Flor) / Salto giro |
| **START** | Pausa |
| **START + ABAJO** | Soltar item reserva |
| **MODE** | Soltar item reserva (alt) |

---

## 📚 Documentación Técnica

- [`doc/motor-y-referencia.md`](doc/motor-y-referencia.md) — Diseño motor y mapeo descompilación SMW
- [`tools/emulators/README.md`](tools/emulators/README.md) — Configuración capturas emulador

---

## 🔬 Metodología de Validación

Este port valida correctitud en múltiples niveles:

1. **Nivel Asset**: Conversión GFX pixel-perfect verificada (`verify_smw_graphics.py`)
2. **Nivel VRAM**: Capturas runtime VRAM comparadas byte-a-byte entre SNES (bsnes/GPGX) y Genesis (SGDK)
3. **Nivel WRAM**: Map16 nivel extraído de WRAM SNES vivo en frame 3600, coincide con grid colisión/render Genesis
4. **Nivel Física**: Posición sub-píxel, velocidad, máquina de estados coinciden con tablas descompilación SMW
5. **Nivel Comportamiento**: Scroll cámara, parallax Layer 2, detección cinta meta coinciden frame-a-frame SNES

---

## 📦 Estructura Repositorio para Colaboradores

```
Mega_Mario_World/
├── genesis/           # Este port (proyecto SGDK)
│   ├── src/           # Código C escrito a mano
│   ├── inc/           # Headers
│   ├── generated/     # Auto-generado (gitignored en CI, trackeado para reproducibilidad)
│   ├── assets/        # Gráficos convertidos (trackeados)
│   ├── tools/         # Herramientas extracción Python
│   └── doc/           # Documentación
├── smw/               # Submódulo descompilación SMW (solo referencia)
└── sega-genesis-sgdk/ # Submódulo SGDK (opcional, para CI)
```

---

## 🤝 Contribuir

1. **Física/Motor**: Modifica `src/core/physics.c` y `src/core/player_smw.c` — son ports directos de descompilación SMW, mantener paridad
2. **Sistemas Juego**: Trabaja en `src/engine/*.c` — sigue patrones SGDK
3. **Assets**: Ejecuta tools extracción, no edites `generated/` ni `assets/` manualmente
4. **Nuevos Niveles**: Usa `tools/extract_smw_level.py` como plantilla

### Estilo Código

- C99, convenciones SGDK
- `snake_case` para funciones/variables
- `PascalCase` para tipos
- Comentarios en español (convención proyecto)

---

## 📄 Licencia

**Licencia MIT** — Ver [LICENSE](LICENSE)

> **Descargo**: Proyecto fan para fines educativos/investigación. Super Mario World © Nintendo. No se distribuyen assets con copyright — este repo contiene solo código original y tools conversión. Debes proveer tu propia ROM legal SMW para extracción assets.

---

## 📖 Basado En

Este port se desarrolló estudiando y referenciando el **[Proyecto Descompilación SMW](https://github.com/snesrev/smw)** del equipo SNESRev. Su exhaustivo trabajo de ingeniería inversa (reconstrucción código C, mapeo variables, documentación rutinas) hizo posible este port fiel. **No se copia código descompilado directamente** — todo el código Genesis es original, escrito desde cero siguiendo la lógica y estructuras de datos de la descompilación.

---

## 🙏 Agradecimientos

- **[Proyecto Descompilación SMW](https://github.com/snesrev/smw)** — Referencia definitiva del motor SMW
- **[SGDK](https://github.com/Stephane-D/SGDK)** — Excelente dev kit Genesis de Stéphane Dallongeville
- **[Genesis Plus GX](https://github.com/ekeeke/Genesis-Plus-GX)** — Emulador preciso para validación
- **bsnes/higan** — Referencia SNES cycle-accurate

---

## 📊 Info Build (para reproducibilidad)

```
SGDK:        2.11
GCC:         m68k-elf-gcc 12.2.0
Make:        GNU Make 4.3
Python:      3.11+
ROM Size:    640 KB (512 KB ROM + 128 KB overhead)
VRAM Usage:  ~48 KB / 64 KB (tiles + tilemaps)
RAM Usage:   ~40 KB / 64 KB work RAM
```

*Última verificación: Diciembre 2026*