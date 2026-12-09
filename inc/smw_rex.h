/* Generado por tools/extract_smw_rex.py. No editar. */
#ifndef SMW_REX_H
#define SMW_REX_H

#include <genesis.h>

#define SMW_REX_CELLS 22
#define SMW_REX_SMALL_CELL_FIRST 20 /* las piezas de 8x8 */
#define SMW_REX_GENESIS_PALETTE 1
#define SMW_REX_PALETTE_SLOTS 5

extern const u32 smwRexTiles[SMW_REX_CELLS * 8];
extern const u16 smwRexPaletteSlots[SMW_REX_PALETTE_SLOTS][2];
extern const s8 smwRexXDisp[24];
extern const s8 smwRexYDisp[12];
extern const u8 smwRexTileCell[12];
extern const s8 smwRexXSpeed[4];

#endif
