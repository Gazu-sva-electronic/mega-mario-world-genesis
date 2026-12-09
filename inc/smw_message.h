/* Generado por tools/extract_smw_message.py. No editar. */
#ifndef SMW_MESSAGE_H
#define SMW_MESSAGE_H

#include <genesis.h>

#define SMW_MESSAGE_TILE_COUNT 41
#define SMW_MESSAGE_COUNT 2
#define SMW_MESSAGE_BLANK 19  /* la letra $1F: todo negro */
#define SMW_MESSAGE_PALETTE 2

extern const u32 smwMessageTiles[SMW_MESSAGE_TILE_COUNT * 8];
extern const u8 smwMessageText[SMW_MESSAGE_COUNT][144];

#endif
