#ifndef ITEMS_H
#define ITEMS_H

#include <genesis.h>
#include "../src/core/physics.h"

/* Los objetos que salen de los bloques: champiñón ($74), flor ($75) y 1UP ($78), traducidos de
 * SprXXX_PowerUps (smw/src/smw_01.c, 01c353) y SpawnBounceSprite_02887D (smw_02.c). */
#define ITEM_MUSHROOM 0x74
#define ITEM_FLOWER 0x75
#define ITEM_ONEUP 0x78
#define ITEM_COIN 0x21     /* la moneda que salta en que se convierte un enemigo quemado */

void Items_init(void);   /* carga sus dibujos; llamar al cargar el nivel */
void Items_reset(void);  /* sin objetos (el nivel vuelve a empezar) */
/* El objeto sale del bloque de 16x16 cuya esquina de arriba a la izquierda es (blockX, blockY) */
void Items_spawnFromBlock(u8 sprite, s16 blockX, s16 blockY);
/* locked: flag_sprites_locked (Mario creciendo, encogiéndose o muriendo) */
void Items_update(PlayerCore *mario, u16 cameraX, u16 cameraY, bool locked);
u16 Items_render(u16 firstSprite, u16 cameraX, u16 cameraY);
/* SpawnPlayerFireball (00fea8): FALSE si ya hay dos bolas. x, y: esquina de Mario ($94/$96) */
bool Items_shootFireball(s16 playerX, s16 playerY, u8 facing);
/* Moneda que salta (sprite $21) donde estaba un enemigo quemado; dir 0 = a la derecha */
void Items_spawnCoin(s16 x, s16 y, u8 dir);
/* Objeto que sale de un sprite (la caja ? voladora): sube por delante, sin bloque que lo tape
 * (spr_table1528 = 1) */
void Items_spawnFromSprite(u8 sprite, s16 x, s16 y);
/* SmokeSpr05_Glitter: brillo con la esquina de arriba a la izquierda en (x, y) */
void Items_spawnGlitter(s16 x, s16 y);
/* DropReservedItem: el objeto de la caja de reserva cae (MODE, o al recibir un golpe) */
void Items_dropReserve(u16 cameraX, u16 cameraY);
/* SmokeSpr03_TurnAroundSmoke: polvo de 8x8 en (x, y) */
void Items_spawnDust(s16 x, s16 y);
/* Las teselas de smw_items.h empiezan aquí en la VRAM */
#define ITEM_TILE_BASE (TILE_USER_INDEX + 184)

#endif
