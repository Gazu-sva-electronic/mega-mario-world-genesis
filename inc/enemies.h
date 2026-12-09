#ifndef ENEMIES_H
#define ENEMIES_H

#include <genesis.h>
#include "../src/core/physics.h"

/* Enemigos del nivel (por ahora el Rex, sprite $AB), traducidos de smw/src/smw_03.c y smw_01.c */
void Enemies_init(void);   /* carga dibujo y colores; llamar después de World_init */
void Enemies_reset(void);  /* vuelve a dejar todos los sprites del nivel sin cargar */
void Enemies_update(PlayerCore *mario, u16 cameraX);
/* Escribe los sprites VDP desde firstSprite y devuelve cuántos puso */
u16 Enemies_render(u16 firstSprite, u16 cameraX, u16 cameraY);
/* CheckPlayerFireballToNormalSpriteCollision (02a0ac): una bola de fuego con ese rectángulo toca a
 * los enemigos; los que no aguantan el fuego se convierten en una moneda. TRUE si tocó alguno. */
bool Enemies_fireballHit(s16 x, s16 y, s16 w, s16 h);

#endif
