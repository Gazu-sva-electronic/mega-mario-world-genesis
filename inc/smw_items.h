/* Generado por tools/extract_smw_items.py. No editar. */
#ifndef SMW_ITEMS_H
#define SMW_ITEMS_H

#include <genesis.h>

#define SMW_ITEM_TILE_COUNT 51
#define SMW_ITEM_PALETTE 1   /* champiñón, flor, 1UP y bola de fuego */
#define SMW_EFFECT_PALETTE 3 /* humo y moneda: la de Mario */
#define SMW_ITEM_TILE_MUSHROOM 0  /* 4 teselas */
#define SMW_ITEM_TILE_FLOWER 4  /* 4 teselas */
#define SMW_ITEM_TILE_ONEUP 8  /* 4 teselas */
#define SMW_ITEM_TILE_FIREBALL 12  /* 2 teselas */
#define SMW_ITEM_TILE_SMOKE 14  /* 16 teselas */
#define SMW_ITEM_TILE_COIN 30  /* 6 teselas */
#define SMW_ITEM_TILE_FLYBLOCK 36  /* 4 teselas */
#define SMW_ITEM_TILE_FLYBLOCK_USED 40  /* 4 teselas */
#define SMW_ITEM_TILE_WING_SMALL 44  /* 1 teselas */
#define SMW_ITEM_TILE_WING_BIG 45  /* 4 teselas */
#define SMW_ITEM_TILE_STAR 49  /* 2 teselas */

/* los de 16x16 en el orden de un sprite de 2x2 (columna a columna) */
extern const u32 smwItemTiles[SMW_ITEM_TILE_COUNT * 8];

#endif
