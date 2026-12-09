/* Final del nivel: lo que pasa al cruzar la meta.
 *
 * Spr07B_GoalTape (smw_01.c, 01c098) llama a Goal_start; a partir de ahí, como PlayerState00_HandleEndOfLevel
 * (smw_00.c, 00c915) y PlayerState00_00C96B:
 *  - timer_end_level empieza en $FF y baja uno cada dos cuadros (HandlePaletteFades, 00af17).
 *  - Mientras es >= $28 Mario anda solo a la derecha (xspeed 5 y derecha pulsada); luego frena y,
 *    parado, pone la cara de victoria 64 cuadros (PlayerState00_SetMarioPeaceImg, pose $26).
 *  - Fundido: HandlePaletteFades_00AF35 resta un poco a los colores del nivel cada 4 cuadros (32
 *    pasos, a negro); los sprites y la barra de estado no se funden. Al ponerse Mario de cara vuelve
 *    a empezar hacia el color original.
 *  - Con timer_end_level < $A0, ProcessLevelEndRoutines (smw_05.c): ShowCourseClearText,
 *    DisplayCourseClearTextBonusStars (40 cuadros) y GiveTimeBonusAndBonusStars (la cuenta).
 *  - Tras la cara de victoria el SNES cierra un círculo (60 cuadros) con Mario andando; aquí la pantalla
 *    se funde a negro en ese tiempo (la Genesis no puede recortar un círculo).
 *  - Las estrellas de bonificación (Spr07B_GoalTape_BonusStarNumbersDraw): números grandes hechos de
 *    estrellas durante $80 cuadros.
 * Las letras son de la capa 3 del SNES; aquí van en sprites (tools/extract_smw_goal.py). */
#include <genesis.h>
#include "goal.h"
#include "hud.h"
#include "smw_goal.h"
#include "smw_enemies.h"
#include "items.h"
#include "smw_items.h"

#define GOAL_TILE_BASE (TILE_USER_INDEX + 1040) /* después de las teselas de los enemigos */
#define ENEMY_TILE_BASE (TILE_USER_INDEX + 960)
#define LINES 5
#define LINE_MAX 16

enum { PH_OFF = 0, PH_WALK, PH_VICTORY, PH_IRIS };

/* fila y columna (capa 3 del SNES), ancho y primera tesela de cada línea de texto */
static const u8 kLineRow[LINES] = { 8, 10, 13, 16, 15 };
static const u8 kLineCol[LINES] = { 13, 9, 9, 10, 19 };
static const u8 kLineLen[LINES] = { 5, 13, 13, 11, 2 };
static const u8 kLineTile[LINES] = { 0, 8, 24, 40, 52 };

static u8 s_phase;
static u8 s_timer;          /* timer_end_level */
static u8 s_frames;         /* counter_global_frames */
static u8 s_process;        /* pointer_current_overworld_process */
static u8 s_fade;           /* timer_level_end_fade */
static bool s_fadeIn;       /* palettes_level_end_color_fade_direction */
static u8 s_victory;        /* timer_show_victory_pose */
static u8 s_iris;           /* timer_hdmawindow_scaling_factor */
static s8 s_bonusWait;      /* timer_display_bonus_stars */
static u8 s_stars;          /* counter_bonus_stars_earned (en decimal aquí) */
static u8 s_starsShown;     /* el número grande: las que se ganaron */
static u8 s_bigTimer;       /* spr_decrementing_table1540 del número grande */
static u16 s_tally;         /* counter_level_end_score_tally */
static u16 s_time;
static bool s_lineOn[LINES];
static u8 s_text[LINES][LINE_MAX];
static u32 s_buf[LINES][LINE_MAX * 8];
static u16 s_orig[64];

void Goal_init(void)
{
    s_phase = PH_OFF;
}

bool Goal_active(void) { return s_phase != PH_OFF; }

static void upload_line(u8 l)
{
    u8 i;
    for (i = 0; i < kLineLen[l]; i++) {
        const u8 g = smwGoalGlyph[s_text[l][i]];
        if (g == 0xFF)
            memset(&s_buf[l][i * 8], 0, 32);
        else
            memcpy(&s_buf[l][i * 8], &smwGoalTiles[g * 8], 32);
    }
    VDP_loadTileData(s_buf[l], GOAL_TILE_BASE + kLineTile[l], kLineLen[l], DMA_QUEUE);
    s_lineOn[l] = TRUE;
}

static void put_digits(u8 *dst, u16 v, u8 n, u8 blanks)
{
    s16 i;
    for (i = n - 1; i >= 0; i--) {
        dst[i] = (u8)(v % 10);
        v /= 10;
    }
    for (i = 0; i < blanks && dst[i] == 0; i++) /* los ceros de la izquierda no se ven */
        dst[i] = 0xFC;
}

void Goal_start(u8 stars)
{
    s_phase = PH_WALK;
    s_timer = 0xFF;
    s_process = 0;
    s_fade = 0;
    s_fadeIn = FALSE;
    s_bonusWait = 40;
    s_stars = s_starsShown = stars;
    s_bigTimer = stars ? 0x80 : 0;
    memset(s_lineOn, 0, sizeof(s_lineOn));
    Hud_stopTime();
    s_time = Hud_getTime();
    PAL_getColors(0, s_orig, 48);
}

/* HandlePaletteFades_00AF35: colores 1-7 de las paletas de fondo del SNES. Aquí: las paletas 0-2 salvo
 * lo que usan la barra, el texto y los números de puntos (paleta 1 casilla 15; paleta 2 casillas 1, 4
 * y 12-15) */
static void apply_fade(u8 step, bool in)
{
    u16 c[48];
    u8 i;
    const u8 k = in ? step : (u8)(32 - step);
    for (i = 0; i < 48; i++) {
        const u16 o = s_orig[i];
        if (i == 31 || i == 33 || i == 36 || i >= 44) {
            c[i] = o;
            continue;
        }
        c[i] = (u16)(((((o >> 9) & 7) * k / 32) << 9) | ((((o >> 5) & 7) * k / 32) << 5) | ((((o >> 1) & 7) * k / 32) << 1));
    }
    PAL_setColors(0, c, 48, DMA_QUEUE);
}

static void course_clear_text(void)
{
    static const u8 kMario[5] = { 0x30, 0x31, 0x32, 0x33, 0x34 };
    static const u8 kClear[13] = { 0x0C, 0x18, 0x1E, 0x1B, 0x1C, 0x0E, 0xFC, 0x0C, 0x15, 0x0E, 0x0A, 0x1B, 0x28 };
    static const u8 kTimeRow[8] = { 0x76, 0xFC, 0xFC, 0xFC, 0x26, 0x05, 0x00, 0x77 };
    memcpy(s_text[0], kMario, 5);
    memcpy(s_text[1], kClear, 13);
    memcpy(s_text[2], kTimeRow, 8);
    put_digits(&s_text[2][1], s_time, 3, 2);
    s_tally = (u16)(s_time * 50); /* CalculateTimeBonusDigits */
    put_digits(&s_text[2][8], s_tally, 5, 4);
    upload_line(0);
    upload_line(1);
    upload_line(2);
}

/* kGotBonusStarsText_Bonus y los números grandes: arriba en la fila 15, abajo en la 16 */
static void bonus_text(void)
{
    static const u8 kBonus[9] = { 0x0B, 0x18, 0x17, 0x1E, 0x1C, 0x28, 0xFC, 0x64, 0x26 };
    const u8 tens = s_stars / 10, ones = s_stars % 10;
    memcpy(s_text[3], kBonus, 9);
    s_text[3][9] = tens ? smwGoalBigDigits[tens * 2 + 1] : 0xFC;
    s_text[3][10] = smwGoalBigDigits[ones * 2 + 1];
    s_text[4][0] = tens ? smwGoalBigDigits[tens * 2] : 0xFC;
    s_text[4][1] = smwGoalBigDigits[ones * 2];
    upload_line(3);
    upload_line(4);
}

/* ProcessLevelEndRoutines */
static void level_end_routines(void)
{
    if (s_process == 0) {
        course_clear_text();
        s_process = 1;
    } else if (s_process == 1) {
        if (s_stars) {
            if (--s_bonusWait >= 0)
                return;
            bonus_text();
        }
        s_process = 2;
    } else if (s_process == 2) {
        /* GiveTimeBonusAndBonusStars: 100 del tiempo dan 1000 puntos (o 10 dan 100) cada cuadro, y
         * una estrella cada 4 cuadros */
        if (s_tally) {
            if (s_tally < 0x63) {
                s_tally -= 10;
                Hud_addScore(1);
            } else {
                s_tally -= 100;
                Hud_addScore(10);
            }
            put_digits(&s_text[2][8], s_tally, 5, 4);
            upload_line(2);
        }
        if (s_stars && (s_frames & 3) == 0) {
            Hud_addBonusStar();
            s_stars--;
            bonus_text();
        }
        if (!s_tally && !s_stars)
            s_process = 3;
    }
}

bool Goal_prePlayer(PlayerCore *m, InputState *in)
{
    if (s_phase == PH_OFF)
        return TRUE;
    in->held = 0;
    in->pressed = 0;
    if (s_phase == PH_VICTORY)
        return FALSE;
    if (s_phase == PH_IRIS || s_timer >= 0x28) {
        m->facing = 1;
        in->held = BUTTON_RIGHT;
        if (s_phase == PH_WALK)
            m->vx = 5;
    }
    return TRUE;
}

bool Goal_update(PlayerCore *m)
{
    u8 v;
    if (s_phase == PH_OFF)
        return FALSE;
    s_frames++;
    if (s_bigTimer)
        s_bigTimer--;
    /* HandlePaletteFades */
    v = s_timer;
    if (s_frames & 1) {
        v = (u8)(s_timer - 1);
        if (s_timer != 1)
            s_timer--;
    }
    if (v < 0xA0)
        level_end_routines();
    if (s_phase != PH_IRIS && (s_frames & 3) == 0 && s_fade < 0x40) {
        s_fade += 2;
        apply_fade(s_fade >> 1, s_fadeIn);
    }
    if (s_phase == PH_WALK) {
        if (!m->vx && s_timer < 0x28) {
            s_phase = PH_VICTORY;
            s_victory = 64;
            s_fade = 0;
            s_fadeIn = TRUE;
        }
    } else if (s_phase == PH_VICTORY) {
        m->pose = 0x26; /* PlayerState00_SetMarioPeaceImg */
        if (!--s_victory) {
            s_phase = PH_IRIS;
            s_iris = 0xF0;
            PAL_getColors(0, s_orig, 64);
        }
    } else if (s_phase == PH_IRIS) {
        u16 c[64];
        u8 i;
        s_iris -= 4;
        for (i = 0; i < 64; i++) { /* en vez del círculo, todo a negro en el mismo tiempo */
            const u16 o = s_orig[i];
            const u16 k = s_iris;
            c[i] = (u16)(((((o >> 9) & 7) * k / 0xF0) << 9) | ((((o >> 5) & 7) * k / 0xF0) << 5) |
                         ((((o >> 1) & 7) * k / 0xF0) << 1));
        }
        PAL_setColors(0, c, 64, DMA_QUEUE);
        if (!s_iris) {
            s_phase = PH_OFF;
            return TRUE;
        }
    }
    return FALSE;
}

u16 Goal_render(u16 spr)
{
    const s16 x0 = (s16)(Hud_getCol() * 8);
    u16 n = 0;
    u8 l;
    if (s_phase == PH_OFF)
        return 0;
    for (l = 0; l < LINES; l++) {
        u8 c;
        if (!s_lineOn[l])
            continue;
        for (c = 0; c < kLineLen[l]; c += 4) {
            const u8 w = kLineLen[l] - c >= 4 ? 4 : kLineLen[l] - c;
            VDP_setSpriteFull(spr + n, x0 + (kLineCol[l] + c) * 8, kLineRow[l] * 8, SPRITE_SIZE(w, 1),
                              TILE_ATTR_FULL(SMW_GOAL_PALETTE, TRUE, FALSE, FALSE, GOAL_TILE_BASE + kLineTile[l] + c),
                              (u8)(spr + n + 1));
            n++;
        }
    }
    /* Spr07B_GoalTape_BonusStarNumbersDraw: decenas en x 100, unidades en x 132, y 64; estrellitas los
     * últimos 16 cuadros; el SNES cambia la paleta cada 2 cuadros */
    if (s_bigTimer && s_starsShown && (s_bigTimer >= 0x10 || (s_bigTimer >> 2) < 3)) {
        const u8 tens = s_starsShown / 10, ones = s_starsShown % 10;
        u8 part;
        for (part = 0; part < 2; part++) {
            u8 k;
            if (part == 0 && !tens)
                continue;
            for (k = smwGoalStarFirst[part ? ones : tens]; smwGoalStarX[k] != 0xFF; k++) {
                /* kSpr07B_GoalTape_DATA_07F24E: $66, $66, $6E al final */
                const u16 tile = s_bigTimer >= 0x10 ? ENEMY_TILE_BASE + SMW_ENEMY_TILE_BIGSTAR
                                                    : ITEM_TILE_BASE + SMW_ITEM_TILE_STAR + ((s_bigTimer >> 2) == 2);
                VDP_setSpriteFull(spr + n, x0 + (part ? 32 : 0) + smwGoalStarX[k] + 100, smwGoalStarY[k] + 64,
                                  SPRITE_SIZE(1, 1),
                                  TILE_ATTR_FULL((s_bigTimer >= 0x10 ? (s_frames >> 2) & 3 : SMW_EFFECT_PALETTE), TRUE,
                                                 FALSE, FALSE, tile),
                                  (u8)(spr + n + 1));
                n++;
            }
        }
    }
    return n;
}
