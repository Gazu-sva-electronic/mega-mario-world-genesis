/* La barra de estado del SNES, traducida de smw_00.c: InitializeStatusBarTilemap (008cff),
 * UpdateStatusBarCounters (008e1a) y del efecto de los score sprites de ProcessScoreSprites_Sub
 * (02adc9): los números que suben durante 48 cuadros y dan los puntos a los 6 cuadros.
 *
 * La capa 3 del SNES va al plano window de la Genesis (filas 0-3, no se desplaza), corrida 4 columnas
 * porque la pantalla tiene 64 px más; la fila 4 (fondo de la caja de reserva) va en un sprite para
 * no tapar la capa 1 debajo. Teselas y colores: tools/extract_smw_hud.py. */
#include "hud.h"
#include "smw_hud.h"
#include "smw_score.h"
#include "smw_items.h"
#include "items.h"

#define HUD_TILE_BASE (TILE_USER_INDEX + 96)
#define SCORE_MAX 999999UL       /* en decenas: 9999990 puntos (0xF423F en el SNES) */
#define SCORE_SLOTS 6
#define SCORE_TILE_BASE (HUD_TILE_BASE + 62) /* justo después de la barra */

/* kProcessScoreSprites_UpdateSpeedFrameIndex: sube 1 px cuando (contador & esto) == 0 */
static const u8 kScoreRise[4] = { 3, 1, 0, 0 };

/* kProcessScoreSprites_PointMultiplierHi/Lo, en decenas */
static const u16 kPoints[13] = { 0, 1, 2, 4, 8, 10, 20, 40, 80, 100, 200, 400, 800 };
/* kProcessScoreSprites_StuffToGive desde el id 13: vidas que dan 1UP, 2UP, 3UP, 5UP */
static const u8 kLives[4] = { 1, 2, 3, 5 };

static u8 s_col;            /* columna Genesis de la columna 0 del SNES: 4 a 320 px, 0 a 256 */
static u8 s_lives;          /* player_current_life_count: la barra enseña uno más */
static u8 s_coins;          /* player_current_coin_count */
static u8 s_coinHandler;    /* counter_coin_handler: monedas por sumar, una por cuadro */
static u8 s_oneUps;         /* misc_1up_handler */
static u32 s_score;         /* en decenas, como player_mario_score */
static u8 s_bonusStars;
static bool s_timeStopped; /* timer_end_level: en la meta el tiempo se para */
static u8 s_yoshiDisplay;   /* counter_yoshi_coins_to_display */
static u8 s_yoshiCollected; /* counter_yoshi_coins_collected */
static u8 s_time[3];        /* centenas, decenas, unidades */
static u8 s_timeFrames;     /* misc_status_bar_tilemap[55] */
static u8 s_cells[SMW_HUD_CELLS];
static u8 s_shown[SMW_HUD_CELLS];
static u16 s_row[28];
/* score sprites: id (score_spr_spriteid), yspeed (cuenta de 48 a 0) y posición en el nivel */
static struct { u8 id, yspeed; s16 x, y; } s_scoreSpr[SCORE_SLOTS];
static u8 s_scoreOverwrite; /* score_spr_slot_to_overwrite_when_slots_full */
static u8 s_frame;          /* counter_global_frames */
static u16 s_camX, s_camY;  /* cámara del último Hud_render */

static u16 cellAttr(u8 cell, u8 tile)
{
    const u8 g = smwHudGlyphOf[tile];
    const u16 a = g == 0xFF ? 0 : smwHudCellAttr[cell][g];
    return a ? (u16)(a + HUD_TILE_BASE) : 0;
}

static void upload(bool all)
{
    u8 i;
    bool row2 = all, row3 = all;
    for (i = 0; i < SMW_HUD_CELLS; i++)
        if (s_cells[i] != s_shown[i])
        {
            if (i < 28) row2 = TRUE; else row3 = TRUE;
            s_shown[i] = s_cells[i];
        }
    if (row2)
    {
        for (i = 0; i < 28; i++)
            s_row[i] = cellAttr(i, s_cells[i]);
        VDP_setTileMapDataRow(WINDOW, s_row, 2, s_col + 2, 28, DMA_QUEUE_COPY);
    }
    if (row3)
    {
        for (i = 0; i < 27; i++)
            s_row[i] = cellAttr((u8)(28 + i), s_cells[28 + i]);
        VDP_setTileMapDataRow(WINDOW, s_row, 3, s_col + 3, 27, DMA_QUEUE_COPY);
    }
}

/* HexToDec: decenas y unidades; las decenas a 0 no se ven */
static void twoDigits(u8 tensCell, u8 value)
{
    s_cells[tensCell] = value >= 10 ? value / 10 : 0xFC;
    s_cells[tensCell + 1] = value % 10;
}

static void buildCells(void)
{
    u8 i, d;
    u32 score = s_score;
    /* tiempo */
    s_cells[44] = s_time[0];
    s_cells[45] = s_time[1];
    s_cells[46] = s_time[2];
    for (i = 0; i < 2 && s_time[i] == 0; i++)
        s_cells[44 + i] = 0xFC;
    /* puntos: 6 cifras (más el 0 fijo de la barra), sin ceros a la izquierda */
    for (i = 6; i-- > 0;)
    {
        s_cells[48 + i] = (u8)(score % 10);
        score /= 10;
    }
    for (i = 0; i < 6 && s_cells[48 + i] == 0; i++)
        s_cells[48 + i] = 0xFC;
    /* vidas y monedas */
    twoDigits(29, (u8)(s_lives + 1));
    twoDigits(26, s_coins);
    /* estrellas: números grandes de dos teselas (kUpdateStatusBarCounters_BonusStarCounterNumberTiles) */
    s_cells[37] = s_bonusStars / 10;
    s_cells[38] = s_bonusStars % 10;
    i = 0;
    if (s_cells[37] == 0)
    {
        s_cells[37] = 0xFC;
        s_cells[10] = 0xFC;
        i = 1;
    }
    for (; i < 2; i++)
    {
        d = s_cells[37 + i];
        s_cells[10 + i] = smwHudBonusDigits[d * 2];
        s_cells[37 + i] = smwHudBonusDigits[d * 2 + 1];
    }
    /* monedas Yoshi: hasta 4 (con 5 se borran) */
    d = s_yoshiDisplay >= 5 ? 0 : s_yoshiDisplay;
    for (i = 0; i < 4; i++)
        s_cells[6 + i] = i < d ? 0x2E : 0xFC;
}

void Hud_init(void)
{
    VDP_loadTileData(smwHudTiles, HUD_TILE_BASE, SMW_HUD_TILE_COUNT, DMA);
    Hud_newGame();
}

void Hud_setLayout(bool narrow)
{
    u8 i;
    s_col = narrow ? 0 : 4;
    for (i = 0; i < SMW_HUD_PALETTE_SLOTS; i++)
        PAL_setColor(smwHudPaletteSlots[i][0], smwHudPaletteSlots[i][1]);
    VDP_clearPlane(WINDOW, TRUE);
    for (i = 0; i < 4; i++)
        VDP_setTileMapXY(WINDOW, smwHudTopRow[i] + HUD_TILE_BASE, s_col + 14 + i, 1);
    VDP_setWindowOnTop(4);
    memset(s_shown, 0xFF, sizeof(s_shown));
    /* números de puntos: el mapa del mundo usa esa VRAM, así que se cargan con cada nivel */
    VDP_loadTileData(smwScoreTiles, SCORE_TILE_BASE, SMW_SCORE_TILE_COUNT, DMA);
    if (!narrow)
        PAL_setColor(SMW_SCORE_PALETTE * 16 + SMW_SCORE_RED_SLOT, SMW_SCORE_RED);
}

static u8 s_itemBox; /* player_current_item_box */

u8 Hud_getItemBox(void) { return s_itemBox; }
void Hud_setItemBox(u8 item) { s_itemBox = item; }

void Hud_newGame(void)
{
#ifdef SMW_TEST_ITEMBOX /* solo para pruebas: make "EXTRA_FLAGS=-DSMW_TEST_ITEMBOX=1" */
    s_itemBox = SMW_TEST_ITEMBOX;
#else
    s_itemBox = 0;
#endif
    s_lives = 4;
    s_coins = 0;
    s_coinHandler = 0;
    s_oneUps = 0;
    s_score = 0;
    s_bonusStars = 0;
}

void Hud_startLevel(u16 time)
{
    s_time[0] = (u8)(time / 100);
    s_time[1] = (u8)((time / 10) % 10);
    s_time[2] = (u8)(time % 10);
    s_timeFrames = 40;
    s_timeStopped = FALSE;
    s_yoshiDisplay = 0;
    s_yoshiCollected = 0;
    memset(s_scoreSpr, 0, sizeof(s_scoreSpr));
    memcpy(s_cells, smwHudInitial, SMW_HUD_CELLS);
    buildCells();
    upload(TRUE);
}

static void applyPoints(u8 id)
{
    if (id >= 13)
        s_oneUps += kLives[id - 13];
    else
    {
        s_score += kPoints[id];
        if (s_score > SCORE_MAX)
            s_score = SCORE_MAX;
    }
}

bool Hud_update(bool locked)
{
    bool timeUp = FALSE;
    u8 i;
    s_frame++;
    if (!locked)
    {
        /* el tiempo baja uno cada 41 cuadros */
        if (!s_timeStopped && (s8)--s_timeFrames < 0)
        {
            s_timeFrames = 40;
            if (s_time[0] | s_time[1] | s_time[2])
            {
                for (i = 3; i-- > 0;)
                {
                    if (s_time[i]-- != 0)
                        break;
                    s_time[i] = 9;
                }
                if (!(s_time[0] | s_time[1] | s_time[2]))
                    timeUp = TRUE; /* DamagePlayer_Kill */
            }
        }
        /* ProcessScoreSprites_Sub: dan los puntos cuando yspeed pasa de 42 (a los 6 cuadros) y suben
         * más despacio cuanto más viejos; no pasan de 4 px del borde de arriba */
        for (i = SCORE_SLOTS; i-- > 0;)
        {
            const u8 v1 = s_scoreSpr[i].yspeed;
            if (!s_scoreSpr[i].id)
                continue;
            if (!v1)
            {
                s_scoreSpr[i].id = 0;
                continue;
            }
            s_scoreSpr[i].yspeed--;
            if (v1 == 42)
                applyPoints(s_scoreSpr[i].id);
            if ((kScoreRise[s_scoreSpr[i].yspeed >> 4] & s_frame) == 0 && (u8)(s_scoreSpr[i].y - s_camY) >= 4)
                s_scoreSpr[i].y--;
        }
    }
    if (s_coinHandler)
    {
        s_coinHandler--;
        if (++s_coins >= 100)
        {
            s_oneUps++;
            s_coins -= 100;
        }
    }
    if (s_oneUps)
    {
        s_oneUps--;
        s_lives++;
    }
    if ((s8)s_lives >= 98)
        s_lives = 98;
    buildCells();
    upload(FALSE);
    return timeUp;
}

void Hud_giveCoins(u8 count)
{
    s_coinHandler += count;
}

/* CheckAvailableScoreSpriteSlot + SpawnScoreSpriteAtPlayerPosition */
static void spawnScore(u8 id, s16 x, s16 y)
{
    u8 i = SCORE_SLOTS;
    while (i-- > 0 && s_scoreSpr[i].id)
        ;
    if (i >= SCORE_SLOTS)
    {
        if ((s8)--s_scoreOverwrite < 0) /* todos ocupados: se van turnando del 5 al 0 */
            s_scoreOverwrite = SCORE_SLOTS - 1;
        i = s_scoreOverwrite;
    }
    s_scoreSpr[i].id = id;
    s_scoreSpr[i].x = x;
    s_scoreSpr[i].y = y;
    s_scoreSpr[i].yspeed = 48;
}

void Hud_stopTime(void) { s_timeStopped = TRUE; }
u16 Hud_getTime(void) { return (u16)(s_time[0] * 100 + s_time[1] * 10 + s_time[2]); }
u8 Hud_getCol(void) { return s_col; }

void Hud_addScore(u16 tens)
{
    s_score += tens;
    if (s_score > SCORE_MAX)
        s_score = SCORE_MAX;
}

void Hud_addBonusStar(void)
{
    if (++s_bonusStars >= 100) /* con 100 empieza el juego de bonificación (aún no está) */
        s_bonusStars -= 100;
}

void Hud_givePoints(u8 id, s16 x, s16 y)
{
    /* GivePoints_02ACEF: 8 px por encima del sprite; si eso queda arriba fuera de la pantalla, 16 más */
    y -= 8;
    if ((u8)(y - s_camY) >= 0xF0)
        y += 16;
    spawnScore(id, x, y);
}

void Hud_collectYoshiCoin(s16 playerX, s16 playerY)
{
    const u8 id = (u8)(9 + s_yoshiCollected++);
    spawnScore(id < 13 ? id : 13, playerX, playerY);
    s_yoshiDisplay++;
    Hud_giveCoins(1);
}

bool Hud_loseLife(void)
{
    if (s_lives == 0)
        return TRUE;
    s_lives--;
    return FALSE;
}

u8 Hud_getLives(void)
{
    return s_lives;
}

u16 Hud_render(u16 firstSprite, u16 cameraX, u16 cameraY)
{
    u16 n = 0;
    u8 i;
    if (s_itemBox == 1 || s_itemBox == 2)
    {
        /* UpdateStatusBarCounters_DrawItemBoxItem: el objeto en x=120, y=15, delante del marco */
        VDP_setSpriteFull(firstSprite + n, s_col * 8 + 120, 16, SPRITE_SIZE(2, 2),
                          TILE_ATTR_FULL(SMW_ITEM_PALETTE, TRUE, FALSE, FALSE,
                                         ITEM_TILE_BASE + (s_itemBox == 1 ? SMW_ITEM_TILE_MUSHROOM : SMW_ITEM_TILE_FLOWER)),
                          (u8)(firstSprite + n + 1));
        n++;
    }
    VDP_setSpriteFull(firstSprite + n, (s_col + 14) * 8, 32, SPRITE_SIZE(4, 1),
                      TILE_ATTR_FULL(SMW_HUD_PALETTE, TRUE, FALSE, FALSE, HUD_TILE_BASE + SMW_HUD_BOX_SPRITE_TILE),
                      (u8)(firstSprite + n + 1));
    n++;
    s_camX = cameraX;
    s_camY = cameraY;
    /* los números: dos teselas 8x8 si caben en la pantalla (ProcessScoreSprites_Sub) */
    for (i = 0; i < SCORE_SLOTS; i++)
    {
        const s16 sx = (s16)(s_scoreSpr[i].x - (s16)cameraX);
        const s16 sy = (s16)(s_scoreSpr[i].y - (s16)cameraY);
        const u8 id = s_scoreSpr[i].id;
        if (!id || id >= SMW_SCORE_IDS || sx < 0 || sx > 320 - 12 || sy < 0 || sy >= 224)
            continue;
        VDP_setSpriteFull(firstSprite + n, sx, sy, SPRITE_SIZE(1, 1),
                          TILE_ATTR_FULL(SMW_SCORE_PALETTE, TRUE, FALSE, FALSE, SCORE_TILE_BASE + smwScoreLeft[id]),
                          (u8)(firstSprite + n + 1));
        VDP_setSpriteFull(firstSprite + n + 1, sx + 8, sy, SPRITE_SIZE(1, 1),
                          TILE_ATTR_FULL(SMW_SCORE_PALETTE, TRUE, FALSE, FALSE, SCORE_TILE_BASE + smwScoreRight[id]),
                          (u8)(firstSprite + n + 2));
        n += 2;
    }
    return n;
}
