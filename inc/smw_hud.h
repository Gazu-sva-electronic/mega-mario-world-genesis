/* Generado por tools/extract_smw_hud.py. No editar. */
#ifndef SMW_HUD_H
#define SMW_HUD_H

#include <genesis.h>

#define SMW_HUD_TILE_COUNT 61
#define SMW_HUD_BOX_SPRITE_TILE 57 /* 4 teselas: fondo de la caja de reserva (fila 4) */
#define SMW_HUD_CELLS 55
#define SMW_HUD_GLYPHS 44
#define SMW_HUD_PALETTE_SLOTS 4
#define SMW_HUD_PALETTE 2

extern const u32 smwHudTiles[SMW_HUD_TILE_COUNT * 8];
extern const u8 smwHudInitial[SMW_HUD_CELLS];
extern const u16 smwHudCellAttr[SMW_HUD_CELLS][SMW_HUD_GLYPHS];
extern const u8 smwHudGlyphOf[256];
extern const u16 smwHudTopRow[4];
extern const u16 smwHudPaletteSlots[SMW_HUD_PALETTE_SLOTS][2];
extern const u8 smwHudBonusDigits[20];
extern const u8 smwHudLuigiName[5];

#endif
