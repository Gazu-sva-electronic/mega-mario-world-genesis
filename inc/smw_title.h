/* Generado por tools/extract_smw_title.py. No editar. */
#ifndef SMW_TITLE_H
#define SMW_TITLE_H

#include <genesis.h>

#define SMW_TITLE_TILE_COUNT 411
#define SMW_TITLE_SCREEN_COUNT 10
#define SMW_TITLE_CIRCLE_STEPS 59 /* pasos del círculo: radio 4*n, n = 0..STEPS */
#define SMW_TITLE_TILE_BASE 16 /* TILE_USER_INDEX: los mapas del círculo ya lo llevan sumado */
#define SMW_TITLE_BLACK_TILE (SMW_TITLE_TILE_BASE + SMW_TITLE_TILE_COUNT)
#define SMW_TITLE_EDGE_TILE_BASE (SMW_TITLE_BLACK_TILE + 1)

typedef enum {
    SMW_TITLE_PRESENTS,
    SMW_TITLE_TITLE,
    SMW_TITLE_FILE_OFF,
    SMW_TITLE_FILE_0,
    SMW_TITLE_FILE_1,
    SMW_TITLE_FILE_2,
    SMW_TITLE_FILE_3,
    SMW_TITLE_PLAYERS_OFF,
    SMW_TITLE_PLAYERS_0,
    SMW_TITLE_PLAYERS_1
} SmwTitleScreen;

extern const u32 smwTitleTiles[SMW_TITLE_TILE_COUNT * 8];
extern const u16 smwTitlePalette[64];
/* Índice del negro en cada paleta (para tapar el paisaje fuera del círculo) */
extern const u8 smwTitleBlackIndex[4];
extern const u16 smwTitleOverlayMaps[SMW_TITLE_SCREEN_COUNT][32 * 28];
extern const u16 smwTitleBackgroundMap[32 * 28];
extern const u32 smwTitleCircleTiles[];
extern const u16 smwTitleCircleTileStart[SMW_TITLE_CIRCLE_STEPS + 2];
extern const u16 smwTitleCircleMaps[SMW_TITLE_CIRCLE_STEPS + 1][32 * 28];

#endif
