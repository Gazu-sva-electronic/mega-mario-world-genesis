# Diseño del motor y mapa a la descompilación

## Ciclo

`src/main.c` es el bucle nativo de Genesis. Cada iteración captura entrada, actualiza lógica de jugador, desplaza la cámara, actualiza los sprites del VDP y deja que SGDK atienda VBlank. No se enlaza el runtime de SNES ni se simula su CPU.

## Correspondencia inicial

| SMW descompilado | Función de Genesis | Estado |
| --- | --- | --- |
| `GameMode14_InLevel` en `smw/src/smw_00.c` | Bucle en `src/main.c` | Replanteado para el ciclo de SGDK |
| `HandlePlayerPhysics` en `smw/src/smw_00.c` | `Player_update` en `src/engine/player.c` | Subconjunto de dirección, aceleración, frenado y salto |
| `HandlePlayerLevelCollision` y rutinas `HandlePlayerLevelColl_*` en el mismo archivo | `World_isSolid` y resolución por eje | Colisión rectangular sólida sobre tiles de 8×8 |
| RAM de jugador en `smw/src/variables.h` | `struct Player` en `inc/player.h` | Estado nuevo en vez de alias a direcciones SNES |
| Ventana de nivel y desplazamiento de Layer 1 | `World_updateCamera` | Mundo horizontal de 5120 px; plano de 512 px reciclado por columnas |

La descompilación también contiene tablas de aceleración, estados de jugador, pendientes, agua, vuelo, interacciones con bloques, sprites y carga de niveles. No se deben reemplazar con equivalentes genéricos: cada sistema se porta después de estudiar sus dependencias y los límites del VDP/68000.

Las velocidades de esta primera versión usan unidades de 1/16 de píxel por frame. Esa escala sigue la integración de `UpdatePlayerSpritePosition`: la rutina interpreta el byte de velocidad como `int8` y lo combina con el subpixel antes de mover la coordenada. El salto indexa `kHandlePlayerPhysics_JumpHeightTable` mediante la velocidad horizontal actual, como en `HandlePlayerPhysics`. Las aceleraciones de gravedad 3/6 y límite de caída `$40` corresponden a las tablas comunes de salto y caída; la aceleración horizontal y la respuesta de colisión siguen siendo aproximaciones simplificadas.

## Límites de esta etapa

`tools/extract_smw_level.py` lee el flujo Layer 1 y la lista de sprites del nivel 105 desde las tablas de punteros de la ROM. `tools/extract_smw105_assets.py` sigue la selección de GFX del tileset 7 en `UploadGraphicsFiles` y usa el descompresor oficial del decomp. Cada GFX se descomprime a 3072 bytes: 128 tiles en formato fuente 3bpp de SMW; el extractor reproduce su expansión a 4bpp y empaqueta los patrones para Genesis. Los cuatro bancos se colocan en los índices fuente `$000`, `$080`, `$100` y `$180`. También exporta los 512 registros Map16 usando las máscaras y punteros que `InitializeMap16Pointers` construye para el tileset 7, además de las tablas fuente de paleta convertidas de RGB555 a RGB333.

`World_buildLevel105` ya crea una cuadrícula de IDs Map16 para los handlers `$13` (GroundEdgesAndVine), `$14` y `$21` (StandardLedgeEntry) del dispatcher Grassland. `World_drawColumn` lee los cuatro descriptores fuente por Map16 y aplica sus bits de prioridad y flips sobre los patrones Genesis convertidos; `World_isSolid` consulta la misma celda para colisión. La carga de paleta sigue los selectores del encabezado y la rutina de carga de seis colores del decomp, aunque Genesis dispone de cuatro bancos de color en vez de los ocho de SNES. Es un port parcial: aún faltan otros handlers de objetos del nivel y el mapeo de pendientes. El gráfico del jugador también sigue pendiente de extraer y portar desde sus rutinas GFX/poses.
