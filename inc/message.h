#ifndef MESSAGE_H
#define MESSAGE_H

#include <genesis.h>
#include "input.h"

/* Mensajes de los bloques de mensaje (src/engine/message.c). Mientras hay uno, el nivel se para. */
void Message_init(void);           /* al cargar el nivel */
void Message_show(u8 which);       /* misc_display_message: 1 o 2 */
bool Message_active(void);
void Message_update(const InputState *in);
u16 Message_render(u16 firstSprite);

#endif
