/* Generado por tools/extract_smw_overworld.py. No editar. */
#ifndef SMW_OVERWORLD_H
#define SMW_OVERWORLD_H

#include <genesis.h>

#define SMW_OW_TILE_COUNT 551
#define SMW_OW_PHASES 16
#define SMW_OW_ROWS 29
#define SMW_OW_NAME_CELLS 7
#define SMW_OW_LIVES_CELL 136
#define SMW_OW_MARIO_IMAGES 22
#define SMW_OW_WALK_FRAMES 59
#define SMW_OW_MARCH_FRAMES 45
#define SMW_OW_SCROLL_X -17
#define SMW_OW_SCROLL_Y -40
#define SMW_OW_PORTRAIT_X 30
#define SMW_OW_PORTRAIT_Y 6
#define SMW_OW_SMOKE_TILE0 40
#define SMW_OW_FLASH_COUNT 1

/* CRAM de las casillas del color que parpadea (puntos de los niveles) */
extern const u8 smwOwFlashCram[SMW_OW_FLASH_COUNT];
extern const u32 smwOwTiles[SMW_OW_TILE_COUNT * 8];
extern const u16 smwOwPalette[32];
extern const u16 smwOwSpritePalette[16];
extern const u16 smwOwPortraitPalette[16];
extern const u16 smwOwMaps[SMW_OW_PHASES][32 * SMW_OW_ROWS];
extern const u16 smwOwNameCells[SMW_OW_NAME_CELLS];
extern const u16 smwOwNameMaps[2][SMW_OW_NAME_CELLS];
extern const u16 smwOwLivesFirst[10];
extern const u16 smwOwLivesSecond[11];
extern const u32 smwOwMarioTiles[SMW_OW_MARIO_IMAGES * 4 * 8];
extern const u8 smwOwMarioPose[48];
extern const u32 smwOwSmokeTiles[2 * 8];
extern const u32 smwOwPortraitTiles[2 * 8 * 8];
extern const u8 smwOwSmokeDx[16];
extern const u8 smwOwSmokeDy[16];
extern const u8 smwOwWalk[2][SMW_OW_WALK_FRAMES][2];
extern const u8 smwOwMarch[SMW_OW_MARCH_FRAMES];

#endif
