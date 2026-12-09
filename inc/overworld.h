#ifndef OVERWORLD_H
#define OVERWORLD_H

#include <genesis.h>

/* Mapa de la isla de Yoshi entre nivel y nivel, como en el SNES. Empieza con la pantalla en negro y
 * acaba en negro cuando Mario entra en un nivel (por ahora solo existe Yoshi's Island 1).
 * newGame: primera vez (Mario sube andando hasta la casa de Yoshi, OwProcess0C_IntroMarch). */
void Overworld_run(bool newGame);

#endif
