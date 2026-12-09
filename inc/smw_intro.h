/* Generado por tools/extract_smw_intro.py. No editar. */
#ifndef SMW_INTRO_H
#define SMW_INTRO_H

#include <genesis.h>

#define SMW_INTRO_TILE_COUNT 170
#define SMW_INTRO_BOX_STEPS 20
#define SMW_INTRO_BOX_ROW 4
#define SMW_INTRO_BOX_COL 5
#define SMW_INTRO_BOX_ROWS 11
#define SMW_INTRO_BOX_COLS 22
#define SMW_INTRO_MARIO_X 128
#define SMW_INTRO_MARIO_Y 173
#define SMW_INTRO_MARIO_W 2
#define SMW_INTRO_MARIO_H 3

extern const u32 smwIntroTiles[SMW_INTRO_TILE_COUNT * 8];
extern const u16 smwIntroPalette[64];
extern const u16 smwIntroBackgroundMap[32 * 28];
extern const u16 smwIntroBoxMaps[SMW_INTRO_BOX_STEPS][SMW_INTRO_BOX_ROWS * SMW_INTRO_BOX_COLS];
extern const u32 smwIntroMarioTiles[SMW_INTRO_MARIO_W * SMW_INTRO_MARIO_H * 8];

#endif
