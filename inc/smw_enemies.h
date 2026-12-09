/* Generado por tools/extract_smw_enemies.py. No editar. */
#ifndef SMW_ENEMIES_H
#define SMW_ENEMIES_H

#include <genesis.h>

#define SMW_ENEMY_TILE_COUNT 79
#define SMW_ENEMY_TILE_BANZAI 0  /* 48 teselas */
#define SMW_ENEMY_PAL_BANZAI 0
#define SMW_ENEMY_TILE_PIRANHA_HEAD 48  /* 8 teselas */
#define SMW_ENEMY_PAL_PIRANHA_HEAD 1
#define SMW_ENEMY_TILE_PIRANHA_LEAF 56  /* 3 teselas */
#define SMW_ENEMY_PAL_PIRANHA_LEAF 1
#define SMW_ENEMY_TILE_KOOPA 59  /* 13 teselas */
#define SMW_ENEMY_PAL_KOOPA 1
#define SMW_ENEMY_TILE_TAPE 72  /* 2 teselas */
#define SMW_ENEMY_PAL_TAPE 0
#define SMW_ENEMY_TILE_BIGSTAR 74  /* 1 teselas */
#define SMW_ENEMY_PAL_BIGSTAR 3
#define SMW_ENEMY_TILE_MSGBLOCK 75  /* 4 teselas */
#define SMW_ENEMY_PAL_MSGBLOCK 1

/* los de 16x16 en el orden de un sprite de 2x2 (columna a columna) */
extern const u32 smwEnemyTiles[SMW_ENEMY_TILE_COUNT * 8];

#endif
