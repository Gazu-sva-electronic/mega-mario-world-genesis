#ifndef WORLD_H
#define WORLD_H

#include <genesis.h>

#define WORLD_WIDTH_TILES 640
#define WORLD_HEIGHT_TILES 54
#define WORLD_TILE_SIZE 8
#define WORLD_PLANE_WIDTH_TILES 64

void World_init(void);
bool World_isSolid(s16 pixelX, s16 pixelY);
u16 World_getMap16AtPixel(s16 pixelX, s16 pixelY);
void World_updateCamera(s16 playerWorldX, s16 playerWorldY, bool playerInAir);
/* La próxima World_updateCamera se coloca de golpe, como al empezar el nivel */
void World_resetCamera(void);
/* SNES colour $64 flashes gold every frame (UploadLevelAnimations_YellowFlash). */
void World_updatePaletteAnimation(u16 frameCounter);
u16 World_getCameraX(void);
u16 World_getCameraY(void);
bool World_touchGoal(s16 playerWorldX, s16 playerWorldY);

/* Monedas (página 0 del Map16) que toca un punto de Mario */
/* Monedas, monedas Yoshi y la barra de mitad de nivel. TRUE si tocó la barra (Mario crece) */
bool World_touchPoint(s16 pixelX, s16 pixelY, s16 playerX, s16 playerY);
/* Punto de control (flag_got_midpoint y el bit $40 de ow_level_tile_settings): si Mario muere tras
 * tocar la barra, el nivel vuelve a empezar desde la mitad y sin la barra */
void World_levelEnded(bool died);   /* died: muerte; FALSE: nivel superado (se olvida la mitad) */
void World_forgetMidway(void);      /* GAME OVER */
s16 World_getStartX(void);
s16 World_getStartY(void);
/* Mario golpea con la cabeza el bloque de ese punto (CheckIfBlockWasHit); powerup decide el objeto */
void World_hitBlock(s16 pixelX, s16 pixelY, u8 powerup);
/* Bloque de 16x16 en prioridad alta (tapa a los sprites) mientras sale un objeto de él */
void World_setBlockPriority(u16 mx, u16 my, bool high);
/* Rebote y giro de los bloques golpeados; locked = sprites congelados */
void World_updateBlocks(bool locked);
/* Sprites VDP de los bloques que rebotan desde firstSprite; devuelve cuántos */
u16 World_renderBlocks(u16 firstSprite);
u16 World_getCoins(void);
u8 World_getYoshiCoins(void);
/* Vuelve a dejar el nivel como al cargarlo y la cámara al principio */
void World_resetLevel(void);

#endif
