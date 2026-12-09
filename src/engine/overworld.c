/* El mapa del mundo del SNES (GameMode0C-0F) en la isla de Yoshi: la casa de Yoshi y Yoshi's Island 1.
 *
 * Traducido de smw_04.c: OwProcess0C_IntroMarch (0498c6), OwProcess03/04 (andar entre las dos
 * casillas; el camino cuadro a cuadro viene del SNES, tools/emulators/overworld/snes_paths.json),
 * DrawOverworldPlayer (04862e), sub_485A7 (el retrato andando en la esquina), OWSpr07_Smoke
 * (04fc46, el humo de la chimenea), OwTileAnimations (agua y letreros: cambian cada 8 cuadros, se
 * repiten cada 128) y LoadOverworldLifeCounter (05dbf2, "×N").
 *
 * Tiempos medidos en el SNES: GameMode0C carga en negro 70 cuadros (71 al volver de un nivel),
 * GameMode0D fundido de entrada de 30, y en GameMode0E Mario sube a la casa de Yoshi 1 px cada 2
 * cuadros (solo en partida nueva). Al llegar a una casilla deja la pose de andar 18 cuadros y mira
 * hacia abajo. Con A/B entra en el nivel: pose $10 y fundido a negro de 31 cuadros (GameMode0F).
 *
 * Gráficos: tools/extract_smw_overworld.py. Pantalla de 256 px; el plano B lleva todo el fondo y se
 * sube 1 px (desplazamiento vertical 1) como hace el SNES. Aún no: Yoshi's Island 2 (a la derecha de la
 * casa de Yoshi), entrar en la casa de Yoshi, los demás caminos y mundos, guardar. */
#include "overworld.h"
#include "hud.h"
#include "smw_overworld.h"
#include "smw_flashing_palette.h"

#define OW_TILE_BASE (TILE_USER_INDEX + 256)
#define MARIO_TILE (TILE_USER_INDEX + 160)
#define SMOKE_TILE (MARIO_TILE + 4)
#define PORTRAIT_TILE (SMOKE_TILE + 2)

/* OWSpr07_Smoke en el submapa 0: x = $68, y = $6A, en pantalla (x - $FFEF, y - $FFD8) */
#define SMOKE_X 121
#define SMOKE_Y 146

#define ANIM_UP 0
#define ANIM_DOWN 2
#define ANIM_LEFT 4
#define ANIM_RIGHT 6
#define ANIM_ENTER 0x10
#define TURN_FRAMES 18 /* cuadros con la pose de andar al llegar, antes de mirar hacia abajo */

enum { AT_YOSHIS_HOUSE, AT_YI1 };
enum { ST_MARCH, ST_ARRIVE, ST_STAND, ST_WALK, ST_ENTER };

/* $1F17/$1F19 en cada casilla */
static const u8 kSpot[2][2] = { { 0x68, 0x78 }, { 0x38, 0x88 } };

/* Para las pruebas: x, y, animación, estado, casilla */
volatile u8 g_ow_dbg[5] __attribute__((used));

static u8 s_at = AT_YOSHIS_HOUSE;
static u8 s_cnt;          /* counter_global_frames */
static u8 s_smokeStep;    /* owspr_table0df5 del humo */
static u16 s_map[32 * SMW_OW_ROWS];
static u8 s_phase;
static u8 s_marioImage, s_portraitPose, s_flashStep;
static u16 s_held, s_pressed;
static u16 s_palette[64];

static void readPad(void)
{
    const u16 now = JOY_readJoypad(JOY_1);
    s_pressed = now & ~s_held;
    s_held = now;
}

/* Plano B: el mapa de la fase de la animación con el nombre del nivel y las vidas encima */
static void drawMap(bool force)
{
    const u8 phase = ((u8)(s_cnt - 1) >> 3) & 15;
    const u16 *src;
    u16 i, lives;
    if (phase == s_phase && !force)
        return;
    s_phase = phase;
    src = smwOwMaps[phase];
    for (i = 0; i < 32 * SMW_OW_ROWS; i++)
        s_map[i] = src[i] + OW_TILE_BASE;
    for (i = 0; i < SMW_OW_NAME_CELLS; i++)
        s_map[smwOwNameCells[i]] = smwOwNameMaps[s_at][i] + OW_TILE_BASE;
    /* LoadOverworldLifeCounter: vidas + 1; con decenas van las dos cifras */
    lives = (u16)Hud_getLives() + 1;
    if (lives >= 10)
    {
        s_map[SMW_OW_LIVES_CELL] = smwOwLivesFirst[lives / 10] + OW_TILE_BASE;
        s_map[SMW_OW_LIVES_CELL + 1] = smwOwLivesSecond[lives % 10] + OW_TILE_BASE;
    }
    else
    {
        s_map[SMW_OW_LIVES_CELL] = smwOwLivesFirst[lives] + OW_TILE_BASE;
        s_map[SMW_OW_LIVES_CELL + 1] = smwOwLivesSecond[10] + OW_TILE_BASE;
    }
    VDP_setTileMapDataRect(BG_B, s_map, 0, 0, 32, SMW_OW_ROWS, 32, DMA_QUEUE);
}

/* Los puntos de los niveles parpadean con kGlobalPalettes_Flashing[(contador & $1C) >> 2] */
static void flashDots(void)
{
    const u8 step = (s_cnt & 0x1C) >> 2;
    u8 i;
    if (step == s_flashStep)
        return;
    s_flashStep = step;
    for (i = 0; i < SMW_OW_FLASH_COUNT; i++)
        PAL_setColors(smwOwFlashCram[i], &smwFlashingYellow[step], 1, DMA_QUEUE);
}

/* OWSpr07_Smoke: tres bocanadas; la última tiene más prioridad (va antes en la lista) */
static u16 drawSmoke(u16 n)
{
    s16 x[3], y[3];
    u8 tile[3], v4, r6 = s_cnt, r7 = 0, i;
    if ((s_cnt & 0xF) == 0 && ++s_smokeStep >= 12)
        s_smokeStep = 0;
    v4 = s_smokeStep;
    for (i = 0; i < 3; i++)
    {
        const u8 v5 = (u8)(smwOwSmokeDy[v4] + r7);
        const u8 t = (u8)(v4 + 12);
        y[i] = (s16)(SMOKE_Y - 256 + v5);
        x[i] = (s16)(SMOKE_X + smwOwSmokeDx[v4]);
        v4 = t & 0xF;
        if (t >= 0x10)
            r7 = (u8)(r7 - 12);
        r6 = (u8)(r6 + 10);
        tile[i] = (r6 & 0x20) ? 1 : 0;
    }
    for (i = 3; i-- > 0;)
    {
        VDP_setSpriteFull(n, x[i], y[i], SPRITE_SIZE(1, 1),
                          TILE_ATTR_FULL(PAL2, TRUE, FALSE, FALSE, SMOKE_TILE + tile[i]), (u8)(n + 1));
        n++;
    }
    return n;
}

/* DrawOverworldPlayer: 16x16 en (x - 8, y - 9), 5 más arriba en casi todas las animaciones */
static u16 drawMario(u16 n, u8 x, u8 y, u8 anim)
{
    const u8 image = smwOwMarioPose[anim * 2 + ((s_cnt & 0x18) >> 3)];
    if (image != s_marioImage)
    {
        s_marioImage = image;
        VDP_loadTileData(&smwOwMarioTiles[image * 4 * 8], MARIO_TILE, 4, DMA_QUEUE);
    }
    VDP_setSpriteFull(n, x - SMW_OW_SCROLL_X - 8, y - SMW_OW_SCROLL_Y - 14, SPRITE_SIZE(2, 2),
                      TILE_ATTR_FULL(PAL2, TRUE, FALSE, FALSE, MARIO_TILE), (u8)(n + 1));
    return (u16)(n + 1);
}

/* sub_485A7: Mario andando sin moverse en la esquina; cambia de pose cada 8 cuadros */
static u16 drawPortrait(u16 n)
{
    const u8 pose = (s_cnt >> 3) & 1;
    if (pose != s_portraitPose)
    {
        s_portraitPose = pose;
        VDP_loadTileData(&smwOwPortraitTiles[pose * 8 * 8], PORTRAIT_TILE, 8, DMA_QUEUE);
    }
    VDP_setSpriteFull(n, SMW_OW_PORTRAIT_X, SMW_OW_PORTRAIT_Y, SPRITE_SIZE(2, 4),
                      TILE_ATTR_FULL(PAL3, TRUE, FALSE, FALSE, PORTRAIT_TILE), (u8)(n + 1));
    return (u16)(n + 1);
}

void Overworld_run(bool newGame)
{
    const u32 start = vtimer;
    u8 x, y, anim, state, step = 0, wait = 0, walk = 0;
    u16 n;

    /* GameMode0C: cargar en negro */
    PAL_setColors(0, palette_black, 64, DMA);
    VDP_setScreenWidth256();
    VDP_setPlaneSize(32, 32, TRUE);
    VDP_setWindowOnTop(0);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    VDP_setHorizontalScroll(BG_A, 0);
    VDP_setVerticalScroll(BG_A, 0);
    VDP_setHorizontalScroll(BG_B, 0);
    VDP_setVerticalScroll(BG_B, 1);
    VDP_setBackgroundColor(0); /* el negro de la casilla 0 de la paleta 0 */
    VDP_loadTileData(smwOwTiles, OW_TILE_BASE, SMW_OW_TILE_COUNT, DMA);
    VDP_loadTileData(smwOwSmokeTiles, SMOKE_TILE, 2, DMA);
    memcpy(s_palette, smwOwPalette, sizeof(smwOwPalette));
    memcpy(s_palette + 32, smwOwSpritePalette, sizeof(smwOwSpritePalette));
    memcpy(s_palette + 48, smwOwPortraitPalette, sizeof(smwOwPortraitPalette));
    s_marioImage = s_portraitPose = s_flashStep = 0xFF;
    s_smokeStep = 0;

    if (newGame)
    {
        s_at = AT_YOSHIS_HOUSE;
        state = ST_MARCH;
        x = kSpot[AT_YOSHIS_HOUSE][0];
        y = smwOwMarch[0];
        anim = ANIM_DOWN;
    }
    else
    {
        state = ST_STAND;
        x = kSpot[s_at][0];
        y = kSpot[s_at][1];
        anim = ANIM_DOWN;
    }
    drawMap(TRUE);
    SYS_doVBlankProcess();
    /* 70 cuadros en negro en el SNES (71 al volver de un nivel); el fundido de SGDK y la carga gastan
     * 2 más (medido: del botón del mensaje al mapa, 105 cuadros como en el SNES) */
    while (vtimer - start < (newGame ? 68u : 69u))
        SYS_doVBlankProcess();
    readPad();

    /* GameMode0D: fundido de entrada (el mapa ya se anima); GameMode0E: el mapa */
    PAL_fadeInAll(s_palette, 30, TRUE);
    while (TRUE)
    {
        const bool fading = PAL_isDoingFade();
        s_cnt++;
        if (state == ST_ENTER)
        {
            if (!fading)
                break; /* fundido a negro acabado */
        }
        else if (!fading)
        {
            switch (state)
            {
            case ST_MARCH: /* OwProcess0C_IntroMarch */
                y = smwOwMarch[step];
                anim = step < 2 ? ANIM_DOWN : ANIM_UP;
                if (++step >= SMW_OW_MARCH_FRAMES)
                {
                    state = ST_ARRIVE;
                    wait = TURN_FRAMES;
                }
                break;
            case ST_WALK:
                x = smwOwWalk[walk][step][0];
                y = smwOwWalk[walk][step][1];
                if (++step >= SMW_OW_WALK_FRAMES)
                {
                    state = ST_ARRIVE;
                    wait = TURN_FRAMES;
                }
                break;
            case ST_ARRIVE: /* llega: nombre nuevo; un cuadro después ya acepta botones */
                s_at = (x == kSpot[AT_YI1][0] && y == kSpot[AT_YI1][1]) ? AT_YI1 : AT_YOSHIS_HOUSE;
                drawMap(TRUE);
                state = ST_STAND;
                break;
            case ST_STAND:
                if (s_at == AT_YOSHIS_HOUSE && (s_pressed & BUTTON_LEFT))
                {
                    state = ST_WALK;
                    walk = 0;
                    step = 1;
                    anim = ANIM_LEFT;
                    wait = 0;
                }
                else if (s_at == AT_YI1 && (s_pressed & BUTTON_RIGHT))
                {
                    state = ST_WALK;
                    walk = 1;
                    step = 1;
                    anim = ANIM_RIGHT;
                    wait = 0;
                }
                else if (s_at == AT_YI1 && (s_pressed & (BUTTON_A | BUTTON_B | BUTTON_C)))
                {
                    /* GameMode0F: entra en el nivel */
                    state = ST_ENTER;
                    anim = ANIM_ENTER;
                    PAL_fadeOutAll(31, TRUE);
                }
                break;
            }
            if (wait && --wait == 0 && state == ST_STAND)
                anim = ANIM_DOWN;
        }

        drawMap(FALSE);
        if (!fading)
            flashDots(); /* durante los fundidos manda el fundido */
        n = drawSmoke(0);
        n = drawMario(n, x, y, anim);
        n = drawPortrait(n);
        VDP_setSpriteLink((u16)(n - 1), 0);
        VDP_updateSprites(n, DMA_QUEUE);
        g_ow_dbg[0] = x;
        g_ow_dbg[1] = y;
        g_ow_dbg[2] = anim;
        g_ow_dbg[3] = state;
        g_ow_dbg[4] = s_at;
        SYS_doVBlankProcess();
        readPad();
    }

    /* acaba en negro y sin sprites */
    PAL_setColors(0, palette_black, 64, DMA);
    VDP_setSpriteFull(0, -32, -32, SPRITE_SIZE(1, 1), 0, 0);
    VDP_updateSprites(1, DMA);
    VDP_setVerticalScroll(BG_B, 0);
    SYS_doVBlankProcess();
}
