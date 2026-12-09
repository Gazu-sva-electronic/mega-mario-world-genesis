/* "Nintendo Presents", pantalla de título y menús de elegir partida y jugadores, como en el SNES.
 *
 * Traducido de smw_00.c: GameMode00-01 (Nintendo Presents), GameModeXX_FadeInOrOut,
 * GameMode06_CircleEffect (009 41b) con UpdateHDMAWindowBuffer_KeyholeEntry (00ca88),
 * GameMode08_FileSelect, GameMode0A_PlayerSelect y HandleMenuCursor_Main (009ad0).
 * Tiempos medidos en el SNES (cuadros de vídeo desde el encendido): negro hasta 84, "Presents" hasta
 * 191, fundido a negro hasta 220, carga hasta 295, fundido de entrada hasta 329, 16 cuadros con el
 * círculo cerrado y el círculo crece 4 por cuadro de 4 a $EC (345-403).
 *
 * El SNES usa 256 px de ancho: aquí se pone la Genesis en H32. Plano A = capa 3 (logo, marco y menús),
 * plano B = paisaje; fuera del círculo el plano B se tapa con negro línea a línea.
 *
 * Aún no: la demostración del título (Mario jugando solo), borrar partidas y guardar. */
#include "title.h"
#include "smw_title.h"

#define TITLE_TILE_BASE SMW_TITLE_TILE_BASE
/* Cuadros que pasan desde el encendido hasta Title_run (arranque de SGDK): se descuentan del negro
 * inicial para que todo vaya al mismo cuadro que en el SNES */
#define BOOT_FRAMES 14
#if SMW_TITLE_TILE_BASE != TILE_USER_INDEX
#error "los mapas del círculo se generaron para otra TILE_USER_INDEX"
#endif

static u16 s_map[32 * 28];
static u16 s_held, s_pressed;
/* Para las pruebas: radio actual del círculo y pantalla del plano A */
volatile u8 g_title_dbg[2] __attribute__((used));

static void readPad(void)
{
    const u16 now = JOY_readJoypad(JOY_1);
    s_pressed = now & ~s_held;
    s_held = now;
}

static void nextFrame(void)
{
    SYS_doVBlankProcess();
    readPad();
}

static void waitFrames(u16 n)
{
    while (n--)
        nextFrame();
}

static void showOverlay(SmwTitleScreen screen)
{
    u16 i;
    g_title_dbg[1] = (u8)(screen + 1);
    for (i = 0; i < 32 * 28; i++)
    {
        const u16 t = smwTitleOverlayMaps[screen][i];
        s_map[i] = t ? TILE_ATTR_FULL(PAL0, TRUE, FALSE, FALSE, TITLE_TILE_BASE + t) : 0;
    }
    VDP_setTileMapDataRect(BG_A, s_map, 0, 0, 32, 28, 32, DMA);
}

/* GameMode06_CircleEffect: el paisaje se ve dentro de un círculo de radio 4*paso. Cada paso viene
 * precalculado (tools/extract_smw_title.py, con UpdateHDMAWindowBuffer_KeyholeEntry): solo se copian
 * su mapa y sus teselas de borde, así va a 60 cuadros por segundo como en el SNES. */
static void drawCircle(u8 step)
{
    const u16 first = smwTitleCircleTileStart[step];
    const u16 count = smwTitleCircleTileStart[step + 1] - first;
    g_title_dbg[0] = (u8)(step * 4);
    SYS_doVBlankProcess();
    readPad();
    if (count)
        VDP_loadTileData(&smwTitleCircleTiles[first * 8], SMW_TITLE_EDGE_TILE_BASE, count, DMA);
    VDP_setTileMapDataRect(BG_B, smwTitleCircleMaps[step], 0, 0, 32, 28, 32, DMA);
}

static bool anyButton(void)
{
    /* GameMode07_TitleScreenDemo_009CBE: B, Y, Select, Start, A o X */
    return (s_pressed & (BUTTON_A | BUTTON_B | BUTTON_C | BUTTON_START)) != 0;
}

/* HandleMenuCursor_Main: devuelve la opción elegida, o -1 si con B se vuelve atrás */
static s16 menu(SmwTitleScreen off, SmwTitleScreen first, u8 count, u8 *counter, bool canGoBack)
{
    u8 pos = 0;
    s16 shown = -1;
    while (TRUE)
    {
        SmwTitleScreen want;
        (*counter)++;
        want = ((*counter & 0x18) == 0x18) ? off : (SmwTitleScreen)(first + pos); /* parpadeo */
        if ((s16)want != shown)
        {
            showOverlay(want);
            shown = (s16)want;
        }
        nextFrame();
        if (s_pressed & (BUTTON_START | BUTTON_B | BUTTON_C)) /* SNES B, Start o A */
            return pos;
        if (canGoBack && (s_pressed & BUTTON_A)) /* SNES Y o X */
            return -1;
        if (s_pressed & (BUTTON_UP | BUTTON_DOWN))
        {
            *counter = 0;
            if (s_pressed & BUTTON_DOWN)
                pos = (u8)(pos + 1 >= count ? 0 : pos + 1);
            else
                pos = (u8)(pos == 0 ? count - 1 : pos - 1);
        }
    }
}

void Title_run(void)
{
    static const u16 black[64] = { 0 };
    u8 counter = 0;
    u8 s;

    VDP_setScreenWidth256();
    VDP_setPlaneSize(32, 32, TRUE);
    VDP_setHorizontalScroll(BG_A, 0);
    VDP_setVerticalScroll(BG_A, 0);
    VDP_setHorizontalScroll(BG_B, 0);
    VDP_setVerticalScroll(BG_B, 0);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    VDP_resetSprites();
    VDP_updateSprites(1, DMA);
    PAL_setColors(0, black, 64, DMA);
    VDP_setBackgroundColor(0);
    VDP_loadTileData(smwTitleTiles, TITLE_TILE_BASE, SMW_TITLE_TILE_COUNT, DMA);
    {
        static u32 solid[8];
        u16 i;
        for (i = 0; i < 8; i++)
            solid[i] = smwTitleBlackIndex[1] * 0x11111111UL; /* el negro de la paleta 1 */
        VDP_loadTileData(solid, SMW_TITLE_BLACK_TILE, 1, DMA);
    }
    readPad();

    /* GameMode00-01: negro y luego "Nintendo Presents" de golpe; GameMode02: fundido a negro */
    waitFrames(67 - BOOT_FRAMES);
    showOverlay(SMW_TITLE_PRESENTS);
    PAL_setColors(0, smwTitlePalette, 64, DMA);
    waitFrames(107);
    PAL_fadeOutAll(30, FALSE);

    /* GameMode03-05: carga del título y fundido de entrada con el círculo cerrado */
    VDP_clearPlane(BG_A, TRUE);
    drawCircle(0);
    waitFrames(71); /* PAL_fadeOutAll tarda 3 cuadros más que el fundido del SNES */
    showOverlay(SMW_TITLE_TITLE);
    PAL_fadeInAll(smwTitlePalette, 34, FALSE);

    /* GameMode06: 16 cuadros quieto y el círculo crece 4 por cuadro; un botón lo abre de golpe */
    for (s = 2; s < 16 && !anyButton(); s++) /* 16 en el SNES; el fundido de SGDK ya gasta 2 más */
        nextFrame();
    {
        /* El radio sale de los cuadros pasados (vtimer): si un cuadro tarda más en dibujarse, el
         * círculo no se retrasa respecto al SNES */
        const u32 start = vtimer;
        s = 0;
        while (s < SMW_TITLE_CIRCLE_STEPS && !anyButton())
        {
            const u32 steps = vtimer - start + 1;
            s = steps >= SMW_TITLE_CIRCLE_STEPS ? SMW_TITLE_CIRCLE_STEPS : (u8)steps;
            drawCircle(s);
        }
        if (s < SMW_TITLE_CIRCLE_STEPS)
            drawCircle(SMW_TITLE_CIRCLE_STEPS);
    }

    /* GameMode07: esperar un botón (la demostración aún no está) */
    while (!anyButton())
        nextFrame();

    /* GameMode08 y 0A: elegir partida y número de jugadores */
    while (TRUE)
    {
        s16 file = menu(SMW_TITLE_FILE_OFF, SMW_TITLE_FILE_0, 4, &counter, FALSE);
        if (file == 3)
            continue; /* ERASE DATA: no hay partidas guardadas que borrar todavía */
        if (menu(SMW_TITLE_PLAYERS_OFF, SMW_TITLE_PLAYERS_0, 2, &counter, TRUE) >= 0)
            break;
    }

    /* GameMode0B: fundido a negro */
    waitFrames(13);
    PAL_fadeOutAll(30, FALSE);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    VDP_setScreenWidth320();
}
