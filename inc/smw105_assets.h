/* Generated from the decomp's level 105 source resources. */
#ifndef SMW105_ASSETS_H
#define SMW105_ASSETS_H
#include <genesis.h>
#define SMW105_GFX_ID_COUNT 4
#define SMW105_GFX_TILE_COUNT 512
#define SMW105_GFX_TILES_PER_FILE 128
#define SMW105_RUNTIME_GFX_TILE_COUNT 1024
#define SMW105_MAP16_TILE_COUNT 512
#define SMW105_FG_PALETTE_SETTING 0
#define SMW105_BG_PALETTE_SETTING 1
#define SMW105_BG_COLOR_SETTING 2
#define SMW105_SPRITE_PALETTE_SETTING 0
extern const u32 smw105GfxTiles[SMW105_GFX_TILE_COUNT * 8];
extern const u16 smw105Map16[SMW105_MAP16_TILE_COUNT * 4];
#define SMW105_LAYER2_WIDTH 32
#define SMW105_LAYER2_HEIGHT 27
#define SMW105_LAYER2_HSCROLL 2
#define SMW105_LAYER2_VSCROLL 2
#define SMW105_LAYER2_Y_OFFSET 96
extern const u8 smw105Layer2Map[SMW105_LAYER2_WIDTH * SMW105_LAYER2_HEIGHT];
extern const u16 smw105BgMap16[512 * 4];
extern const u16 smw105PaletteSky[16];
extern const u16 smw105PaletteBackground[96];
extern const u16 smw105PaletteForeground[96];
extern const u16 smw105PaletteObjects[60];
extern const u16 smw105PaletteSprites[84];
#define SMW105_PALETTE_VARIANT_COUNT 695
extern const u32 smw105PaletteVariantTiles[SMW105_PALETTE_VARIANT_COUNT * 8];
extern const u16 smw105PaletteVariantLookup[8 * 1024];
extern const u16 smw105GenesisPalettes[64];
extern const u16 smw105RuntimeLayer1Map[64 * 64];
extern const u16 smw105RuntimeLayer2Map[64 * 64];
#endif
