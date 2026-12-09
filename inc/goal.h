#ifndef GOAL_H
#define GOAL_H

#include <genesis.h>
#include "input.h"
#include "../src/core/physics.h"

/* Final del nivel (src/engine/goal.c): Mario anda solo, fundido, COURSE CLEAR!, cuenta del tiempo y
 * de las estrellas, cara de victoria. */
void Goal_init(void);        /* sin final; al cargar el nivel */
void Goal_start(u8 stars);   /* Spr07B_GoalTape: Mario cruzó la meta (stars: las de bonificación) */
bool Goal_active(void);
/* Antes de mover a Mario: cambia los botones; FALSE si Mario no se mueve este cuadro */
bool Goal_prePlayer(PlayerCore *m, InputState *in);
/* Después: TRUE cuando el nivel ha terminado del todo (al mapa) */
bool Goal_update(PlayerCore *m);
u16 Goal_render(u16 firstSprite);

#endif
