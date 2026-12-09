/* Generado por tools/extract_smw_turnblock_anim.py. No editar. */
#ifndef SMW_TURNBLOCK_ANIM_H
#define SMW_TURNBLOCK_ANIM_H

#include <genesis.h>

#define SMW_TURNBLOCK_ANIM_FRAMES 4
#define SMW_TURNBLOCK_ANIM_TILES 4

/* Variantes del nivel (desde TILE_BASE + 256) donde están las teselas SNES $EA-$ED */
extern const u16 smwTurnBlockAnimVariant[SMW_TURNBLOCK_ANIM_TILES];
extern const u32 smwTurnBlockAnimTiles[SMW_TURNBLOCK_ANIM_FRAMES * SMW_TURNBLOCK_ANIM_TILES * 8];

#endif
