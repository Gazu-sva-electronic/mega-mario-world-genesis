/* El nivel de introducción del SNES (partida nueva): la casa de Yoshi, Mario quieto y el mensaje
 * "Welcome!". Traducido de smw_00.c (GameMode0C con misc_intro_level_flag, GameMode10-14) y
 * smw_05.c DisplayMessage (05b10c). Tiempos medidos en el SNES desde que acaba el fundido de elegir
 * jugadores: 58 cuadros en negro (modos 0C, 10, 11, 12), fundido de entrada de 30 (modo 13; el SNES
 * además usa mosaico), 38 cuadros hasta que salta el mensaje, la caja crece 20 cuadros, y luego
 * timer_title_screen_input_timer = $A0 baja cada 4 cuadros: hasta entonces no se puede cerrar. Con
 * B, Y, Select, Start, A o X se sale con un fundido de 30 (modo 0B) al mapa (aún no está).
 *
 * Gráficos: tools/extract_smw_intro.py. Pantalla de 256 px como el SNES. */
#include "intro.h"
#include "hud.h"
#include "smw_intro.h"

#define INTRO_TILE_BASE (TILE_USER_INDEX + 256)
#define MARIO_TILE (TILE_USER_INDEX + 200)

/* Para las pruebas: paso de la caja (1-20) */
volatile u8 g_intro_dbg __attribute__((used));

static u16 s_map[32 * 28];
static u16 s_box[SMW_INTRO_BOX_ROWS * SMW_INTRO_BOX_COLS];
static u16 s_held, s_pressed;

static void nextFrame(void)
{
    u16 now;
    SYS_doVBlankProcess();
    now = JOY_readJoypad(JOY_1);
    s_pressed = now & ~s_held;
    s_held = now;
}

static void waitFrames(u16 n)
{
    while (n--)
        nextFrame();
}

static void drawBox(u8 step)
{
    const u16 *src = smwIntroBoxMaps[step - 1];
    u16 i;
    g_intro_dbg = step;
    for (i = 0; i < SMW_INTRO_BOX_ROWS * SMW_INTRO_BOX_COLS; i++)
        s_box[i] = src[i] ? (u16)(src[i] + INTRO_TILE_BASE) : 0;
    VDP_setTileMapDataRect(BG_A, s_box, SMW_INTRO_BOX_COL, SMW_INTRO_BOX_ROW, SMW_INTRO_BOX_COLS, SMW_INTRO_BOX_ROWS,
                           SMW_INTRO_BOX_COLS, DMA_QUEUE_COPY);
}

void Intro_run(void)
{
    static const u16 black[64] = { 0 };
    u16 i;
    u8 timer;

    PAL_setColors(0, black, 64, DMA);
    VDP_setScreenWidth256();
    VDP_setPlaneSize(32, 32, TRUE);
    VDP_setHorizontalScroll(BG_A, 0);
    VDP_setVerticalScroll(BG_A, 0);
    VDP_setHorizontalScroll(BG_B, 0);
    VDP_setVerticalScroll(BG_B, 0);
    VDP_clearPlane(BG_A, TRUE);
    VDP_loadTileData(smwIntroTiles, INTRO_TILE_BASE, SMW_INTRO_TILE_COUNT, DMA);
    for (i = 0; i < 32 * 28; i++)
        s_map[i] = smwIntroBackgroundMap[i] + INTRO_TILE_BASE;
    VDP_setTileMapDataRect(BG_B, s_map, 0, 0, 32, 28, 32, DMA);
    VDP_loadTileData(smwIntroMarioTiles, MARIO_TILE, SMW_INTRO_MARIO_W * SMW_INTRO_MARIO_H, DMA);
    VDP_setSpriteFull(0, SMW_INTRO_MARIO_X, SMW_INTRO_MARIO_Y, SPRITE_SIZE(SMW_INTRO_MARIO_W, SMW_INTRO_MARIO_H),
                      TILE_ATTR_FULL(PAL3, FALSE, FALSE, FALSE, MARIO_TILE), 1);
    Hud_setLayout(TRUE);
    Hud_startLevel(0); /* el nivel de introducción no tiene tiempo: la barra enseña "0" */
    i = (u16)(1 + Hud_render(1, 0, 0));
    VDP_setSpriteLink((u16)(i - 1), 0);
    VDP_updateSprites(i, DMA);
    PAL_setColors(0, black, 64, DMA);
    waitFrames(54); /* 58 en el SNES; los fundidos de SGDK gastan 4 más */
    PAL_fadeInAll(smwIntroPalette, 30, FALSE);

    /* El mensaje salta a los 38 cuadros y la caja crece 4 px por cuadro */
    waitFrames(38);
    for (i = 1; i <= SMW_INTRO_BOX_STEPS; i++)
    {
        drawBox((u8)i);
        nextFrame();
    }

    /* timer_title_screen_input_timer = $A0: baja cuando (counter_global_frames & 3) == 0 */
    for (timer = 0xA0; timer; )
    {
        nextFrame();
        if ((vtimer & 3) == 0)
            timer--;
    }
    while (!(s_pressed & (BUTTON_A | BUTTON_B | BUTTON_C | BUTTON_START)))
        nextFrame();

    /* GameMode0B: fundido a negro; luego iría el mapa del mundo */
    PAL_fadeOutAll(30, FALSE);
    VDP_setWindowOnTop(0);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
}
