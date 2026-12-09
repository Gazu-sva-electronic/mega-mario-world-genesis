#ifndef PLAYER_H
#define PLAYER_H

#include <genesis.h>
#include "input.h"
#include "../src/platform/genesis/physics_adapter.h"

typedef struct Player
{
    PhysicsAdapter adapter;   /* Core physics (platform-agnostic) */
    u8 animationFrame;        /* Legacy field for render sync */
} Player;

void Player_init(Player *player);
void Player_update(Player *player, const InputState *input);
/* Escribe los sprites VDP de Mario desde el 0 y devuelve cuántos usa (sin VDP_updateSprites) */
u16 Player_render(const Player *player, u16 firstSprite, u16 cameraX, u16 cameraY);
/* Paleta de Mario: índice de kPlayerGFXRt_PalettePointers (0 normal, 6 fuego, 4-7 al coger la flor) */
void Player_setPalette(u8 index);

/* Accessors for physics state */
static inline s16 Player_get_world_x(const Player *player) { return PhysicsAdapter_get_world_x(&player->adapter); }
static inline s16 Player_get_world_y(const Player *player) { return PhysicsAdapter_get_world_y(&player->adapter); }
static inline bool Player_is_on_ground(const Player *player) { return PhysicsAdapter_is_on_ground(&player->adapter); }
static inline u8 Player_get_facing(const Player *player) { return PhysicsAdapter_get_facing(&player->adapter); }
static inline u8 Player_get_pose(const Player *player) { return PhysicsAdapter_get_pose(&player->adapter); }

#endif
