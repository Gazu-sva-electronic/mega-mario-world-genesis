#ifndef HUD_H
#define HUD_H

#include <genesis.h>

/* Barra de estado del SNES (UpdateStatusBarCounters): vidas, monedas Yoshi, estrellas, caja de
 * reserva, tiempo, monedas y puntos. Va en el plano window (filas 0-3) más un sprite. */
void Hud_init(void);              /* teselas y partida nueva; una vez */
void Hud_setLayout(bool narrow);  /* tras preparar los planos: colores, window y caja; narrow = 256 px */
void Hud_newGame(void);           /* 5 vidas, 0 monedas, 0 puntos */
void Hud_startLevel(u16 time);    /* tiempo del nivel, monedas Yoshi a 0 y barra dibujada entera */
bool Hud_update(bool locked);     /* cada cuadro; TRUE si el tiempo llegó a 0 (Mario muere) */
void Hud_giveCoins(u8 count);     /* GiveCoins_MultipleCoins */
void Hud_givePoints(u8 id, s16 x, s16 y); /* GivePoints: id 6 = 200 ... 12 = 8000, 13 = 1UP; x, y del sprite */
void Hud_collectYoshiCoin(s16 playerX, s16 playerY); /* RunPlayerBlockCode_00F377: número en Mario */
bool Hud_loseLife(void);
/* player_current_item_box: 0 nada, 1 champiñón, 2 flor, 3 estrella, 4 pluma */
u8 Hud_getItemBox(void);
void Hud_setItemBox(u8 item);          /* TRUE si no quedaban vidas (game over) */
u8 Hud_getLives(void);
void Hud_stopTime(void);          /* la meta: el tiempo deja de bajar hasta Hud_startLevel */
u16 Hud_getTime(void);
u8 Hud_getCol(void);              /* columna Genesis de la columna 0 del SNES */
void Hud_addScore(u16 tens);      /* puntos / 10, como player_mario_score */
void Hud_addBonusStar(void);            /* player_current_life_count (se enseña uno más) */
u16 Hud_render(u16 firstSprite, u16 cameraX, u16 cameraY); /* caja de reserva y números; sprites usados */

#endif
