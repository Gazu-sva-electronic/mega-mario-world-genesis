/* Mensajes de los bloques de mensaje: DisplayMessage (smw/src/smw_05.c, 05b10c).
 *
 * La caja crece 4 cada cuadro (timer_wait_before_message_window_size_change de 0 a $50): de ancho
 * $80 +- t y de alto t (centrada en la línea 79); con t = $4C se escriben las 8 filas de 18 letras (filas
 * 6-13, columnas 7-24 de la capa 3). Espera a que se pulse un botón (B, Y, SELECT, START, A o X; aquí
 * A, B, C o START), quita el texto y se cierra igual. Mientras, el nivel está parado.
 * En el SNES es una ventana de HDMA; aquí sprites negros y las letras en sprites (paleta 2). */
#include <genesis.h>
#include "message.h"
#include "hud.h"
#include "smw_message.h"

#define MSG_TILE_BASE (TILE_USER_INDEX + 1100)  /* 144 letras */
#define MSG_BLACK_BASE (TILE_USER_INDEX + 1248) /* 16 teselas negras para la caja */

static u8 s_which;     /* misc_display_message: 0 nada, 1 o 2 */
static u8 s_t;         /* timer_wait_before_message_window_size_change */
static bool s_closing; /* flag_message_window_size_change_direction */
static bool s_text;
static u32 s_buf[144 * 8];

void Message_init(void)
{
    static u32 black[16 * 8];
    u16 i;
    for (i = 0; i < 16 * 8; i++)
        black[i] = smwMessageTiles[SMW_MESSAGE_BLANK * 8 + (i & 7)];
    VDP_loadTileData(black, MSG_BLACK_BASE, 16, DMA);
    s_which = 0;
}

void Message_show(u8 which)
{
    s_which = which;
    s_t = 0;
    s_closing = FALSE;
    s_text = FALSE;
}

bool Message_active(void) { return s_which != 0; }

void Message_update(const InputState *in)
{
    if (!s_which)
        return;
    if (s_t == (s_closing ? 0 : 0x50)) {
        if (s_closing) {
            s_which = 0;
            return;
        }
        if (in->pressed & (BUTTON_A | BUTTON_B | BUTTON_C | BUTTON_START))
            s_closing = TRUE;
        return;
    }
    if (s_t == (s_closing ? 0x50 : 0x4C)) {
        if (s_closing) {
            s_text = FALSE;
        } else {
            const u8 *t = smwMessageText[s_which - 1];
            u16 i;
            /* la fila r, columna c va en la tesela r * 18 + c (de 4 en 4 para los sprites de 4x1) */
            for (i = 0; i < 144; i++)
                memcpy(&s_buf[i * 8], &smwMessageTiles[t[i] * 8], 32);
            VDP_loadTileData(s_buf, MSG_TILE_BASE, 144, DMA_QUEUE);
            s_text = TRUE;
        }
    }
    s_t = s_closing ? s_t - 4 : s_t + 4;
}

/* Un rectángulo negro con sprites de hasta 4x4 teselas (se pueden pasar hasta 7 px) */
static u16 black_rect(u16 spr, s16 x0, s16 y0, s16 x1, s16 y1)
{
    u16 n = 0;
    s16 y, x;
    for (y = y0; y < y1; y += 32) {
        const s16 h = (y1 - y) >= 32 ? 32 : (s16)(((y1 - y) + 7) & ~7);
        for (x = x0; x < x1; x += 32) {
            const s16 w = (x1 - x) >= 32 ? 32 : (s16)(((x1 - x) + 7) & ~7);
            VDP_setSpriteFull(spr + n, x, y, SPRITE_SIZE(w >> 3, h >> 3),
                              TILE_ATTR_FULL(SMW_MESSAGE_PALETTE, TRUE, FALSE, FALSE, MSG_BLACK_BASE), (u8)(spr + n + 1));
            n++;
        }
    }
    return n;
}

u16 Message_render(u16 spr)
{
    const s16 x0 = (s16)(Hud_getCol() * 8);
    u16 n = 0;
    if (!s_which || !s_t)
        return 0;
    if (!s_text)
        return black_rect(spr, x0 + 0x80 - s_t, 79 - (s_t >> 1), x0 + 0x80 + s_t, 79 + (s_t >> 1));
    {
        u8 r, c;
        for (r = 0; r < 8; r++)
            for (c = 0; c < 18; c += 4) {
                const u8 w = 18 - c >= 4 ? 4 : 18 - c;
                VDP_setSpriteFull(spr + n, x0 + (7 + c) * 8, (6 + r) * 8, SPRITE_SIZE(w, 1),
                                  TILE_ATTR_FULL(SMW_MESSAGE_PALETTE, TRUE, FALSE, FALSE, MSG_TILE_BASE + r * 18 + c),
                                  (u8)(spr + n + 1));
                n++;
            }
    }
    /* el borde negro de la caja: arriba, abajo y a los lados del texto */
    n += black_rect(spr + n, x0 + 48, 40, x0 + 208, 48);
    n += black_rect(spr + n, x0 + 48, 112, x0 + 208, 120);
    n += black_rect(spr + n, x0 + 48, 48, x0 + 56, 112);
    n += black_rect(spr + n, x0 + 200, 48, x0 + 208, 112);
    return n;
}
