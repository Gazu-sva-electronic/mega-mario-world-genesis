/* Enemigos del nivel 105. Por ahora el Rex (sprite $AB), traducido de smw/src/smw_03.c:
 * Spr0AB_Rex (039517) y Spr0AB_Rex_Draw (03967e), con las rutinas comunes de smw_01.c:
 * HandleNormalSpriteGravity (019032), el choque Mario-sprite (01a7e4 y 03b664-03b72b) y
 * BoostMarioSpeed (01aa33).
 *
 * Unidades como en el SNES: posiciones en 1/16 de píxel (xpos + nibble alto de sub_xpos) y
 * velocidades con signo en 1/16 de píxel por cuadro.
 *
 * Cada sprite del nivel se carga al entrar cerca de la pantalla y se borra al alejarse
 * (SubOffscreen); si muere ya no vuelve a aparecer. Sin puntos ni sonido todavía. */
#include "enemies.h"
#include "world.h"
#include "hud.h"
#include "items.h"
#include "smw_level_105.h"
#include "smw_rex.h"
#include "smw_items.h"
#include "smw_enemies.h"
#include "goal.h"
#include "message.h"
#include "smw_player_physics_tables.h"
#include "../generated/smw105_slope_tables.h"

#define REX_ID 0xAB
#define BANZAI_ID 0x9F
#define PIRANHA_ID 0x4F
#define SLIDER_ID 0xBD
#define TAPE_ID 0x7B
#define ENEMY_TILE_BASE (TILE_USER_INDEX + 960) /* hasta la fuente de SGDK (1248) */
#define FLYBLOCK_ID 0x83   /* caja ? voladora que va a la izquierda */
#define MSGBLOCK_ID 0xB9   /* bloque de mensaje */
#define FLY_SLOTS 4
#define SLOTS 12                       /* el SNES tiene 12 huecos de sprite normal */
#define REX_TILE_BASE (TILE_USER_INDEX + 32)
#define SCREEN_W 320
#define LOAD_MARGIN 48
#define LEVEL_BOTTOM (WORLD_HEIGHT_TILES * WORLD_TILE_SIZE + 32)

enum { ST_FREE = 0, ST_FALL = 2, ST_SMUSHED = 3, ST_SPIN_KILLED = 4, ST_GOALCOIN = 6, ST_NORMAL = 8 };
enum { K_REX = 0, K_BANZAI, K_PIRANHA, K_SLIDER, K_KOOPA, K_TAPE };
enum { LOAD_NO = 0, LOAD_ACTIVE, LOAD_GONE };

typedef struct {
    u8 status;
    u8 kind;                 /* K_REX, K_BANZAI... */
    u8 level_index;          /* qué sprite de smwLevelSprites es */
    s32 x, y;                /* 1/16 px; y = arriba del cuerpo de 16x16 */
    s8 xspeed, yspeed;
    u8 dir;                  /* spr_table157c: 0 = va a la derecha */
    u8 stomps;               /* spr_table00c2 */
    u8 walk_counter;         /* spr_table1570 */
    u8 frame;                /* spr_table1602 */
    u8 blocked;              /* spr_table1588: 1 derecha, 2 izquierda, 4 suelo */
    u8 clip;                 /* spr_property_bits1662 */
    u8 t_squash;             /* spr_decrementing_table1558 */
    u8 t_stun;               /* spr_decrementing_table1fe2 */
    u8 t_contact;            /* spr_decrementing_table154c */
    u8 t_spin;               /* spr_decrementing_table1540 */
    u8 t_wait;               /* spr_decrementing_table1540 de la Piranha */
    u8 counter2;             /* spr_table151c */
    s8 slope;                /* spr_slope_surface_its_on */
    u8 t_turn;               /* spr_decrementing_table15ac */
    s16 home_x, home_y;      /* la cinta: x - 8 (spr_table151c/00c2) e y de abajo (spr_table1528) */
} RexSprite;

static RexSprite s_spr[SLOTS];
static u8 s_load[SMW_LEVEL_SPRITE_COUNT];

/* kStandardSpriteToSpriteCollisionChecks_SprClipping* ($1662 & $3F) */
static const s8 kClipDX[60] = { 2, 2, 16, 20, 0, 0, 1, 8, -8, -2, 3, 6, 1, 0, 6, 2, 0, -24, -4, -4, 4, 0, -4, 2, 2, 2, 2, 2, 0, 2, -32, -16, -4, -4, 0, -8, -12, -14, 0, -4, -14, -16, 2, 0, -8, 4, 2, 2, 8, 0, 0, 0, -4, 3, 8, 0, 8, 4, -8, 0 };
static const u8 kClipW[60] = { 12, 12, 16, 8, 48, 80, 14, 40, 32, 20, 1, 3, 13, 15, 20, 36, 15, 64, 8, 8, 24, 15, 24, 12, 12, 12, 12, 12, 10, 28, 48, 48, 8, 8, 16, 32, 56, 60, 32, 24, 28, 32, 12, 16, 16, 8, 28, 28, 16, 48, 48, 64, 8, 18, 52, 15, 32, 8, 32, 16 };
static const s8 kClipDY[60] = { 3, 3, -2, 8, -2, -2, 2, 8, -2, 8, 7, 6, -2, -4, 6, -2, -2, -24, 16, 16, 2, -2, -12, 8, 19, 35, 51, 67, 10, -3, -8, -4, -24, 16, 0, -24, 32, 4, 88, -4, -24, -4, -8, 2, -8, 4, -2, -2, -14, -2, -2, -2, -4, 0, 8, -8, 16, 3, 16, 0 };
static const u8 kClipH[60] = { 10, 21, 18, 8, 14, 14, 24, 48, 16, 30, 2, 3, 22, 16, 20, 18, 32, 64, 52, 116, 12, 14, 24, 69, 58, 42, 26, 10, 48, 27, 32, 18, 24, 24, 16, 32, 56, 20, 8, 24, 40, 27, 19, 76, 16, 4, 34, 32, 28, 18, 18, 18, 8, 32, 46, 20, 40, 10, 16, 13 };
static s8 clip_dx(u8 c) { return kClipDX[c]; }
static u8 clip_w(u8 c) { return kClipW[c]; }
static s8 clip_dy(u8 c) { return kClipDY[c]; }
static u8 clip_h(u8 c) { return kClipH[c]; }

/* ---- Caja ? voladora: Spr083_LeftFlyingBlock (smw_01.c, 01ad6e), init Spr085_Unused (01ad59) y
 * SolidSpriteBlock (01b457). Clipping $0C: x+1, ancho 13, y-2, alto $16. Las bolas de fuego no la
 * tocan ($167A bit 1). */
typedef struct {
    bool active;
    bool message;       /* bloque de mensaje ($B9) en vez de caja voladora */
    u8 level_index;
    s32 x, y;           /* 1/16 px */
    s8 xspeed, yspeed;
    u8 state;           /* spr_table00c2: 0 vuela, 1 golpeada, 2 ya soltó el objeto */
    u8 phase_y;         /* spr_table1594 */
    u8 content;         /* spr_table151c: (x >> 4) & 3 */
    u8 counter;         /* spr_table1570: aleteo */
    u8 t_bounce;        /* spr_decrementing_table1558 */
    s8 dx;              /* spr_table1528: píxeles que se movió este cuadro */
} FlyBlock;
static FlyBlock s_fly[FLY_SLOTS];
static u8 s_frames;     /* counter_global_frames */

void Enemies_reset(void)
{
    memset(s_fly, 0, sizeof(s_fly));
    memset(s_spr, 0, sizeof(s_spr));
    memset(s_load, 0, sizeof(s_load));
}

void Enemies_init(void)
{
    u16 i;
    VDP_loadTileData(smwRexTiles, REX_TILE_BASE, SMW_REX_CELLS, DMA);
    VDP_loadTileData(smwEnemyTiles, ENEMY_TILE_BASE, SMW_ENEMY_TILE_COUNT, DMA);
    for (i = 0; i < SMW_REX_PALETTE_SLOTS; i++)
        PAL_setColor(SMW_REX_GENESIS_PALETTE * 16 + smwRexPaletteSlots[i][0], smwRexPaletteSlots[i][1]);
    Enemies_reset();
}

/* ---- Choque con el nivel: las mismas clases de bloque que Mario (player_smw.c) ---- */
static bool tile_block(u16 t) { return (t >> 8) == 1 && (u8)t >= 0x11 && (u8)t < 0x6E; }
static bool tile_floor(u16 t) { return (t >> 8) == 1 && (u8)t < 0x6E; }
static bool tile_slope(u16 t) { return (t >> 8) == 1 && (u8)t >= 0x6E && (u8)t < 0xD8; }

/* Cuánto hay que subir el pie (x, feet) para dejarlo sobre el suelo, o -1 */
/* kSlopeDataTables_SlopeType: hacia dónde baja la cuesta */
static const u8 kSlopeType[33] = { 0xff, 0xff, 0xff, 0xff, 0x1, 0x1, 0x1, 0x1, 0xfe, 0xfe, 0x2, 0x2, 0xfd, 0x3, 0xfd,
                                   0x3, 0xfd, 0x3, 0xfd, 0x0, 0x0, 0x0, 0x0, 0x0, 0x8, 0x8, 0xf8, 0xf8, 0xfc, 0xfc,
                                   0x4, 0x4, 0x0 };
static s8 s_slope; /* la cuesta que encontró el último ground_push */

static s16 ground_push(s16 x, s16 feet)
{
    u16 t = World_getMap16AtPixel(x, feet);
    u8 off = (u8)(feet & 0xF);
    if (tile_floor(t))
        return off < 8 ? off : -1;
    if ((t >> 8) == 1 && (u8)t >= 0xD8 && (u8)t < 0xFB) {
        t = World_getMap16AtPixel(x, (s16)(feet - 16));
        off += 16;
    }
    if (!tile_slope(t))
        return -1;
    {
        const u8 k = smwSlopeSteepnessTileset0[(u8)t - 0x6E];
        const u8 v = (u8)(off - kSlopeDataTables_ShapeOfSlope[(x & 0xF) | (k << 4)]);
        if ((v & 0x80) || v >= 8)
            return -1;
        s_slope = (s8)kSlopeType[k];
        return v;
    }
}

static void level_collision(RexSprite *s)
{
    const s16 px = (s16)(s->x >> 4);
    const s16 py = (s16)(s->y >> 4);
    s->blocked = 0;
    if (s->xspeed > 0 && tile_block(World_getMap16AtPixel(px + 0x0E, py + 8))) {
        s->blocked |= 1;
        s->x = ((q4_t)(((px + 0x0E) & ~0xF) - 0x0E - 1) << 4) | 0xF;
    } else if (s->xspeed < 0 && tile_block(World_getMap16AtPixel(px + 0x02, py + 8))) {
        s->blocked |= 2;
        s->x = (q4_t)(((px + 0x02) & ~0xF) + 16 - 0x02) << 4;
    }
    if (s->yspeed >= 0) {
        s16 push;
        s_slope = 0;
        push = ground_push((s16)((s->x >> 4) + 8), (s16)(py + 16));
        s->slope = s_slope;
        if (push >= 0) {
            s->y = ((s->y >> 4) - push) << 4;
            s->yspeed = 0;
            s->blocked |= 4;
        }
    }
}

/* HandleNormalSpriteGravity fuera del agua: Y, gravedad 3 hasta $40, X, nivel */
static void gravity(RexSprite *s)
{
    s8 v;
    s->y += s->yspeed;
    v = (s8)(s->yspeed + 3);
    if (v >= 0 && v >= 0x40)
        v = 0x40;
    s->yspeed = v;
    s->x += s->xspeed;
    level_collision(s);
}

/* ---- Mario ---- */
static s16 mario_left(const PlayerCore *m) { return (s16)(m->x >> 4); }
static s16 mario_top(const PlayerCore *m) { return (s16)((m->y >> 4) - 16); }

/* GetMarioClipping (x+2, ancho 12; pequeño o agachado: y+$14, alto $0C; grande: y+6, alto $1A)
 * contra GetSpriteClippingA */
static bool touches_mario(const RexSprite *s, const PlayerCore *m)
{
    const bool small = !m->powerup || m->ducking;
    const s16 mx = mario_left(m) + 2, my = mario_top(m) + (small ? 0x14 : 0x06);
    const s16 mh = small ? 0x0C : 0x1A;
    const s16 sx = (s16)(s->x >> 4) + clip_dx(s->clip), sy = (s16)(s->y >> 4) + clip_dy(s->clip);
    const s16 dx = (s16)(sx + clip_w(s->clip) - mx), dy = (s16)(sy + clip_h(s->clip) - my);
    return dx >= 0 && dx <= 12 + clip_w(s->clip) && dy >= 0 && dy <= mh + clip_h(s->clip);
}

/* CheckPlayerPositionRelativeToSprite: 0 si Mario está a la derecha */
static u8 side_of_mario(const RexSprite *s, const PlayerCore *m)
{
    return mario_left(m) < (s16)(s->x >> 4) ? 1 : 0;
}

/* counter_consecutive_enemies_stomped: vuelve a 0 cuando Mario toca el suelo */
static u8 s_stompChain;

/* Spr0AB_Rex_RexPoints: 200, 400, 800, 1000, 2000, 4000, 8000 y luego 1UP */
static void rex_points(const RexSprite *s)
{
    u8 n = (u8)(++s_stompChain);
    if (n > 8)
        n = 8;
    Hud_givePoints((u8)(n + 5), (s16)(s->x >> 4), (s16)(s->y >> 4));
}

static void rex_contact(RexSprite *s, PlayerCore *m)
{
    if (s->t_contact || m->state != PLAYER_STATE_NORMAL)
        return;
    s->t_contact = 8;
    if ((s8)((u8)m->vy - 16) < 0) {
        /* Mario no venía cayendo encima: le hace daño (grande: se encoge; pequeño: muere) */
        s->dir = side_of_mario(s, m);
        PlayerSmw_hurt(m);
        return;
    }
    rex_points(s);
    m->vy = m->jump_held ? -88 : -48; /* BoostMarioSpeed */
    if (m->spin_jump) {
        s->status = ST_SPIN_KILLED;    /* con giro desaparece entre estrellas */
        s->t_spin = 31;
        s_load[s->level_index] = LOAD_GONE;
    } else if (++s->stomps == 2) {
        s->t_squash = 32;              /* aplastado del todo: queda plano y desaparece */
    } else {
        s->t_stun = 12;                /* primer pisotón: se encoge */
        s->clip = 0;
    }
}

static s16 s_marioX; /* para CheckPlayerPositionRelativeToSprite desde las bolas */

bool Enemies_fireballHit(s16 x, s16 y, s16 w, s16 h)
{
    bool hit = FALSE;
    u16 i;
    for (i = SLOTS; i-- > 0;) {
        RexSprite *s = &s_spr[i];
        s16 sx, sy, dx, dy;
        if (s->status != ST_NORMAL)
            continue;
        sx = (s16)(s->x >> 4) + clip_dx(s->clip);
        sy = (s16)(s->y >> 4) + clip_dy(s->clip);
        dx = (s16)(sx + clip_w(s->clip) - x);
        dy = (s16)(sy + clip_h(s->clip) - y);
        if (dx < 0 || dx > w + clip_w(s->clip) || dy < 0 || dy > h + clip_h(s->clip))
            continue;
        hit = TRUE;
        if (s->kind == K_BANZAI)
            continue; /* $166E bit 4: el fuego no le hace nada */
        /* El Rex no aguanta el fuego ($166E bit 4 = 0) y no es de los que necesitan cinco ($190F
         * bit 3 = 0): se convierte en la moneda $21 que salta hacia el lado contrario a Mario */
        Items_spawnCoin((s16)(s->x >> 4), (s16)(s->y >> 4), (u8)((s_marioX < (s16)(s->x >> 4) ? 1 : 0) ^ 1));
        s->status = ST_FREE;
        s_load[s->level_index] = LOAD_GONE;
    }
    return hit;
}

/* Choque genérico de Mario con un sprite (CheckPlayerToNormalSpriteColl_01A80F): si no viene desde
 * arriba le hace daño; si sí, lo pisa (puntos, rebote) y el sprite cae ($1662 bit 7) o con el salto
 * con giro desaparece entre estrellas. */
enum { HIT_HURTS = 0, HIT_FALLS, HIT_SMUSHED };
static void generic_contact(RexSprite *s, PlayerCore *m, u8 stomp)
{
    const s16 top = (s16)((s->y >> 4) + clip_dy(s->clip) - 20);
    if (s->t_contact || m->state != PLAYER_STATE_NORMAL)
        return;
    s->t_contact = 8;
    if (top < mario_top(m) || (m->vy < 0 && !s_stompChain)) {
        PlayerSmw_hurt(m);
        return;
    }
    if (stomp == HIT_HURTS) { /* $1656 bit 4 = 0: con giro rebota (01a8d8); si no, le hace daño */
        if (m->spin_jump)
            m->vy = m->jump_held ? -88 : -48;
        else
            PlayerSmw_hurt(m);
        return;
    }
    rex_points(s);                    /* CheckPlayerToNormalSpriteColl_01AB46 */
    m->vy = m->jump_held ? -88 : -48; /* BoostMarioSpeed */
    if (m->spin_jump) {
        s->status = ST_SPIN_KILLED;
        s->t_spin = 31;
    } else if (stomp == HIT_SMUSHED) { /* $1656 bit 5: queda aplastado 32 cuadros */
        s->status = ST_SMUSHED;
        s->t_spin = 32;
        s->xspeed = s->yspeed = 0;
    } else {
        s->status = ST_FALL;
        s->xspeed = s->yspeed = 0;
    }
    s_load[s->level_index] = LOAD_GONE;
}

/* Spr09F_BanzaiBill_Sub (02d587): va a la izquierda a 1,5 px por cuadro */
static void banzai_update(RexSprite *s, PlayerCore *m)
{
    s->xspeed = -24;
    s->x += s->xspeed;
    if (touches_mario(s, m))
        generic_contact(s, m, HIT_FALLS);
}

/* Spr0BD_SlidingNakedBlueKoopa (038958): baja la cuesta acelerando 2 cada 2 cuadros hasta $20; en
 * llano frena 1 cada 2 cuadros, y parado espera 32 cuadros y se convierte en el Koopa azul ($02) */
static void slider_update(RexSprite *s, PlayerCore *m)
{
    static const s8 kMax[2] = { 0x20, -0x20 }, kAcc[2] = { 2, -2 };
    if (s->xspeed)
        s->dir = s->xspeed < 0;
    if (s->t_squash == 1) {
        s->kind = K_KOOPA;
        s->t_squash = 0;
        s->walk_counter = 0;
        s->xspeed = s->yspeed = 0;
        return;
    }
    if (touches_mario(s, m))
        generic_contact(s, m, HIT_SMUSHED);
    if (s->status != ST_NORMAL || s->t_squash || s->t_wait)
        return;
    gravity(s);
    if (!(s->blocked & 4))
        return;
    if (s->xspeed && (s_frames & 3) == 0) /* Spr0BD_SlidingNakedBlueKoopa_0389FF */
        Items_spawnDust((s16)((s->x >> 4) + 4), (s16)((s->y >> 4) + 10));
    {
        s8 v = 0;
        if (s->xspeed && s->slope)
            v = ((s->xspeed ^ s->slope) & 0x80) ? -48 : (s8)(s->xspeed < 0 ? -s->xspeed : s->xspeed);
        s->yspeed = v;
    }
    if ((s_frames & 1) == 0) {
        if (s->slope) {
            const u8 i = s->slope < 0;
            if (s->xspeed != kMax[i])
                s->xspeed += kAcc[i];
        } else if (s->xspeed) {
            s->xspeed += s->xspeed < 0 ? 1 : -1;
        } else {
            s->t_squash = 32;
        }
    }
}

static void turn_around(RexSprite *s) /* ChangeNormalSpriteDirection */
{
    if (!s->t_turn) {
        s->t_turn = 8;
        s->xspeed = (s8)-s->xspeed;
        s->dir ^= 1;
    }
}

/* Koopa azul sin caparazón ($02): SprXXX_Generic_Spr0to13Main con kSprXXX_Generic_Spr0to13Prop = 3
 * (rápido, 12/16 px, y no se cae de los bordes) */
static void koopa_update(RexSprite *s, PlayerCore *m)
{
    if (s->blocked & 4) {
        s8 v = s->dir ? -12 : 12;
        if ((v ^ s->slope) & 0x80)
            v += s->slope;
        s->xspeed = v;
    }
    if (s->blocked & (s->dir + 1) & 3)
        s->xspeed = 0;
    gravity(s);
    s->frame = (++s->walk_counter & 8) != 0; /* SetNormalSpriteAnimationFrame */
    if (s->blocked & 4) {
        s->yspeed = s->slope ? 24 : 0;       /* SetNormalSpriteYSpeedBasedOnSlope */
        s->counter2 = 0;
    } else {
        s->walk_counter = 0;
        if (!s->counter2) {
            turn_around(s);
            s->counter2 = 1;
        }
    }
    if (touches_mario(s, m))
        generic_contact(s, m, HIT_SMUSHED);
    if (s->blocked & (s->dir + 1) & 3)
        turn_around(s);
}

/* SprStatus06_GoalCoins (00fbb4): humo 16 cuadros, luego moneda que salta (-48, +2 por cuadro) y al
 * llegar a 32 da una moneda y puntos (counter_current_silver_coins: 0, 2, 4...). Sigue a la pantalla. */
static u8 s_silverCoins;
static u16 s_lastCamX; /* misc_layer1_xdisp: lo que se movió la pantalla */
static void goalcoin_update(RexSprite *s, s16 camDX)
{
    s->x += (s32)camDX << 4;
    if (s->t_spin) {
        if (--s->t_spin == 1)
            s->yspeed = -48;
        return;
    }
    s->walk_counter++;
    s->y += s->yspeed;
    s->yspeed += 2;
    if (s->yspeed >= 32) {
        const u8 id = s_silverCoins >= 0xD ? 0xD : s_silverCoins;
        Hud_giveCoins(1);
        if (id)
            Hud_givePoints(id, (s16)(s->x >> 4), (s16)(s->y >> 4));
        s_silverCoins += 2;
        s->status = ST_FREE;
    }
}

/* Spr07B_GoalTape_TriggerGoalTape (00fa80): los de la pantalla se vuelven monedas, los demás se van */
static void trigger_goal(u16 cameraX)
{
    u16 i;
    s_silverCoins = 0;
    for (i = 0; i < SLOTS; i++) {
        RexSprite *s = &s_spr[i];
        const s16 x = (s16)(s->x >> 4);
        if (s->status != ST_NORMAL || s->kind == K_TAPE)
            continue;
        s_load[s->level_index] = LOAD_GONE;
        if (x + 16 < (s16)cameraX || x >= (s16)cameraX + SCREEN_W) {
            s->status = ST_FREE;
        } else {
            s->status = ST_GOALCOIN;
            s->t_spin = 16;
            s->walk_counter = 0;
            s->yspeed = 0;
        }
    }
}

/* Spr07B_GoalTape: sube y baja 124 cuadros a 1 px por cuadro; Mario a menos de 16 px de x - 8 y no
 * más abajo que la cinta al empezar termina el nivel. Si además la toca, estrellas según la altura. */
static void tape_update(RexSprite *s, PlayerCore *m, u16 cameraX)
{
    /* kSpr07B_GoalTape_BonusStarsEarned, en decimal */
    static const u8 kStars[32] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
                                   21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 40, 50 };
    u8 stars = 0;
    if (s->stomps)
        return;
    if (!s->t_wait) {
        s->t_wait = 124;
        s->counter2++;
    }
    s->yspeed = (s->counter2 & 1) ? -16 : 16;
    s->y += s->yspeed;
    if ((u16)(mario_left(m) - s->home_x) >= 16 || mario_top(m) > s->home_y || m->state != PLAYER_STATE_NORMAL)
        return;
    s->stomps = 1;
    if (touches_mario(s, m)) {
        stars = kStars[(u8)(s->home_y - (s16)(s->y >> 4)) >> 2];
        s->status = ST_FREE;
    }
    trigger_goal(cameraX);
    Goal_start(stars);
}

/* SprStatus03_Smushed: aplastado, con gravedad, 32 cuadros */
static void smushed_update(RexSprite *s)
{
    if (!s->t_spin || !--s->t_spin) {
        s->status = ST_FREE;
        return;
    }
    gravity(s);
    if (s->blocked & 4) {
        s->yspeed = s->slope ? 24 : 0;
        s->xspeed = 0;
    }
}


/* Spr04F_JumpingPiranhaPlant (02e0cd): espera en la tubería, salta a -64 si Mario no está a menos
 * de 27 px, frena (+2) hasta -16, baja despacio (+1 cada 4 cuadros hasta 8) y al tocar la tubería
 * espera 64 cuadros */
static void piranha_update(RexSprite *s, PlayerCore *m)
{
    if (touches_mario(s, m))
        generic_contact(s, m, HIT_HURTS);
    s->y += s->yspeed;
    if (s->stomps == 0) {
        s->yspeed = 0;
        if (!s->t_wait && (u8)(mario_left(m) - (s16)(s->x >> 4) + 27) >= 0x37) {
            s->yspeed = -64;
            s->stomps = 1;
        }
    } else if (s->stomps == 1) {
        if (s->yspeed <= 63)
            s->yspeed += 2;
        s->walk_counter++;
        if (s->yspeed >= -16) {
            s->t_wait = 80;
            s->stomps = 2;
        }
    } else {
        s->counter2++;
        s->walk_counter++;
        if ((s_frames & 3) == 0 && s->yspeed < 8)
            s->yspeed++;
        level_collision(s);
        if (s->blocked & 4) {
            s->stomps = 0;
            s->t_wait = 64;
        }
    }
}

/* SprStatus02_Dead: cae sin chocar con el nivel hasta salir por abajo */
static void fall_update(RexSprite *s)
{
    s8 v;
    s->y += s->yspeed;
    v = (s8)(s->yspeed + 3);
    if (v >= 0x40)
        v = 0x40;
    s->yspeed = v;
    s->x += s->xspeed;
}

static void rex_update(RexSprite *s, PlayerCore *m)
{
    if (s->t_squash) {
        if (s->t_squash == 1) {
            s->status = ST_FREE;
            s_load[s->level_index] = LOAD_GONE;
        }
        return;
    }
    s->walk_counter++;
    s->frame = s->stomps ? ((s->walk_counter & 4) != 0) + 3 : (((s->walk_counter >> 2) & 2) != 0);
    if (s->blocked & 4) {
        s->yspeed = 16;
        s->xspeed = smwRexXSpeed[s->dir + (s->stomps ? 2 : 0)];
    }
    if (!s->t_stun)
        gravity(s);
    if (s->blocked & 3)
        s->dir ^= 1;
    if (touches_mario(s, m))
        rex_contact(s, m);
}

/* CheckNormalSpriteToNormalSpriteCollision, simplificado: dos que andan y se tocan se dan la vuelta */
static void sprite_vs_sprite(void)
{
    u16 i, j;
    for (i = 0; i < SLOTS; i++) {
        RexSprite *a = &s_spr[i];
        if (a->status != ST_NORMAL || a->t_squash || a->kind != K_REX)
            continue;
        for (j = i + 1; j < SLOTS; j++) {
            RexSprite *b = &s_spr[j];
            s16 dx, dy;
            if (b->status != ST_NORMAL || b->t_squash || b->kind != K_REX)
                continue;
            dx = (s16)((b->x - a->x) >> 4);
            dy = (s16)((b->y - a->y) >> 4);
            if (dx > -14 && dx < 14 && dy > -16 && dy < 16) {
                a->dir = dx > 0 ? 1 : 0;
                b->dir = dx > 0 ? 0 : 1;
            }
        }
    }
}

static void load_flyblock(u16 i, bool message)
{
    const SmwLevelSprite *ls = &smwLevelSprites[i];
    u8 k;
    for (k = 0; k < FLY_SLOTS && s_fly[k].active; k++)
        ;
    if (k == FLY_SLOTS)
        return;
    memset(&s_fly[k], 0, sizeof(FlyBlock));
    s_fly[k].active = TRUE;
    s_fly[k].level_index = (u8)i;
    s_fly[k].x = (s32)ls->x << 4;
    s_fly[k].y = (s32)ls->y << 4;
    s_fly[k].content = (u8)((ls->x >> 4) & 3);
    s_fly[k].message = message;
    s_load[i] = LOAD_ACTIVE;
}

static void load_sprites(const PlayerCore *m, u16 cameraX)
{
    u16 i, slot;
    for (i = 0; i < SMW_LEVEL_SPRITE_COUNT; i++) {
        const SmwLevelSprite *ls = &smwLevelSprites[i];
        if ((ls->id == FLYBLOCK_ID || ls->id == MSGBLOCK_ID) && s_load[i] == LOAD_NO &&
            (s16)ls->x >= (s16)cameraX - LOAD_MARGIN && ls->x <= cameraX + SCREEN_W + LOAD_MARGIN) {
            load_flyblock(i, ls->id == MSGBLOCK_ID);
            continue;
        }
#ifdef SMW_TEST_NO_ENEMIES /* solo para pruebas: make "EXTRA_FLAGS=-DSMW_TEST_NO_ENEMIES" */
        continue;
#endif
        if ((ls->id != REX_ID && ls->id != BANZAI_ID && ls->id != PIRANHA_ID && ls->id != SLIDER_ID &&
             ls->id != TAPE_ID) || s_load[i] != LOAD_NO)
            continue;
        if ((s16)ls->x < (s16)cameraX - LOAD_MARGIN || ls->x > cameraX + SCREEN_W + LOAD_MARGIN)
            continue;
        /* Spr09F_BanzaiBill_Init: solo sale si Mario está a su izquierda (si no, se borra y puede
         * volver a cargarse) */
        if (ls->id == BANZAI_ID && mario_left(m) >= (s16)ls->x)
            continue;
        for (slot = 0; slot < SLOTS && s_spr[slot].status != ST_FREE; slot++)
            ;
        if (slot == SLOTS)
            return;
        {
            RexSprite *s = &s_spr[slot];
            memset(s, 0, sizeof(*s));
            s->status = ST_NORMAL;
            s->level_index = (u8)i;
            s->x = (s32)ls->x << 4;
            s->y = (s32)ls->y << 4;
            s->kind = ls->id == BANZAI_ID ? K_BANZAI : ls->id == PIRANHA_ID ? K_PIRANHA :
                      ls->id == SLIDER_ID ? K_SLIDER : ls->id == TAPE_ID ? K_TAPE : K_REX;
            s->clip = s->kind == K_BANZAI ? 0x36 : s->kind == K_REX ? 0x2A : s->kind == K_TAPE ? 0x1E : 0;
            if (s->kind == K_TAPE) { /* Spr07B_GoalTape_Init */
                s->home_x = (s16)ls->x - 8;
                s->home_y = (s16)ls->y;
            }
            if (s->kind == K_SLIDER)
                s->t_wait = 4; /* Spr0BD_SlidingNakedBlueKoopa_Init */
            if (s->kind == K_PIRANHA) { /* SprXXX_RegularPiranhaPlant_Init_ShiftSpriteDown */
                s->x += 8 << 4;
                s->y -= 1 << 4;
            }
            s->dir = side_of_mario(s, m); /* SprXXX_Generic_Init_MakeSpriteFacePlayer */
            s_load[i] = LOAD_ACTIVE;
        }
    }
}

/* SubOffscreen: lejos de la pantalla se borra y puede volver a cargarse */
static void sub_offscreen(RexSprite *s, u16 cameraX)
{
    const s16 x = (s16)(s->x >> 4);
    if (x < (s16)cameraX - 64 || x > (s16)cameraX + SCREEN_W + LOAD_MARGIN || (s->y >> 4) > LEVEL_BOTTOM) {
        if (s_load[s->level_index] == LOAD_ACTIVE)
            s_load[s->level_index] = (s->y >> 4) > LEVEL_BOTTOM ? LOAD_GONE : LOAD_NO;
        s->status = ST_FREE;
    }
}

/* SolidSpriteBlock: encima la lleva, por los lados la empuja y desde abajo la golpea */
static void fly_solid(FlyBlock *b, PlayerCore *m)
{
    const bool small = !m->powerup || m->ducking;
    const s16 bx = (s16)(b->x >> 4), by = (s16)(b->y >> 4);
    const s16 mx = mario_left(m), my = mario_top(m);
    const s16 cmy = my + (small ? 0x14 : 0x06), cmh = small ? 0x0C : 0x1A;
    const s16 dx = (s16)(bx + 1 + 13 - (mx + 2)), dy = (s16)(by - 2 + 0x16 - cmy);
    if (m->state != PLAYER_STATE_NORMAL || dx < 0 || dx > 12 + 13 || dy < 0 || dy > cmh + 0x16)
        return;
    if ((s8)(u8)(my + 24 - by) < 0) {
        if (m->vy >= 0) {
            m->vy = 16;
            m->on_solid_sprite = 1;
            m->y = ((q4_t)(by - 31 + 16) << 4) | (m->y & 0xF);
            m->x += (q4_t)b->dx << 4;
        }
        return;
    }
    if ((s8)(u8)(my + (small ? 8 : 0) - by) < 0) {
        /* sub_1B505: a un lado */
        const bool left = mx < bx;
        m->x = ((q4_t)(bx + (left ? -15 : 14)) << 4) | (m->x & 0xF);
        m->vx = 0;
        return;
    }
    if (m->vy >= 0)
        return;
    m->vy = 16;
    if (!b->state) { /* SolidSpriteBlock_Entry2 */
        b->state = 1;
        b->t_bounce = 16;
    }
}

static void fly_update(FlyBlock *b, PlayerCore *m, u16 cameraX)
{
    /* kSpr083_LeftFlyingBlock_Acceleration / MaxYSpeed / DATA_01AE88 */
    static const s8 kAccel[2] = { -1, 1 };
    static const s8 kMaxY[2] = { -12, 12 };
    static const u8 kContent[8] = { 6, 2, 4, 5, 6, 1, 1, 5 };
    static const u8 kItem[7] = { 0, ITEM_MUSHROOM, ITEM_FLOWER, 0, 0, ITEM_ONEUP, 0 };
    if (b->t_bounce)
        b->t_bounce--;
    b->dx = 0;
    if (b->message) { /* Spr0B9_MessageBox (038d6f): al acabar el rebote, el mensaje (x & $10: el 2) */
        const s16 x = (s16)(b->x >> 4);
        fly_solid(b, m);
        if (x < (s16)cameraX - 64 || x > (s16)cameraX + SCREEN_W + LOAD_MARGIN) {
            s_load[b->level_index] = LOAD_NO;
            b->active = FALSE;
            return;
        }
        if (b->t_bounce == 1) {
            b->t_bounce = 0;
            b->state = 0;
            Message_show(((x & 0x10) != 0) + 1);
        }
        return;
    }
    if (!b->state) {
        const s16 oldx = (s16)(b->x >> 4);
        if ((s_frames & 1) == 0) {
            const u8 v = b->phase_y & 1;
            b->yspeed += kAccel[v];
            if (b->yspeed == kMaxY[v])
                b->phase_y++;
        }
        b->y += b->yspeed;
        b->xspeed = -12;
        b->x += b->xspeed;
        b->dx = (s8)((s16)(b->x >> 4) - oldx);
        b->counter++;
    }
    fly_solid(b, m);
    {
        const s16 x = (s16)(b->x >> 4);
        if (x < (s16)cameraX - 64 || x > (s16)cameraX + SCREEN_W + LOAD_MARGIN) {
            /* golpeada ya no vuelve (spr_load_status_table_index = -1) */
            s_load[b->level_index] = b->state ? LOAD_GONE : LOAD_NO;
            b->active = FALSE;
            return;
        }
    }
    if (b->t_bounce == 8 && b->state != 2) {
        const u8 c = kContent[b->content + (m->powerup ? 0 : 4)];
        b->state++;
        s_load[b->level_index] = LOAD_GONE;
        if (c < 7 && kItem[c])
            Items_spawnFromSprite(kItem[c], (s16)(b->x >> 4), (s16)(b->y >> 4));
    }
}

void Enemies_update(PlayerCore *mario, u16 cameraX)
{
    u16 i;
    mario->on_solid_sprite = 0; /* ProcessNormalSprites */
    /* Con Mario muriendo, creciendo o encogiéndose el SNES congela los sprites (flag_sprites_locked) */
    if (mario->state == PLAYER_STATE_DEATH || mario->state == PLAYER_STATE_POWERUP)
        return;
    s_frames++;
    for (i = 0; i < FLY_SLOTS; i++)
        if (s_fly[i].active)
            fly_update(&s_fly[i], mario, cameraX);
    s_marioX = mario_left(mario);
    if (mario->in_air == 0)
        s_stompChain = 0;
    if (!Goal_active()) /* tras la meta ya no salen más */
        load_sprites(mario, cameraX);
    for (i = 0; i < SLOTS; i++) {
        RexSprite *s = &s_spr[i];
        if (s->status == ST_FREE)
            continue;
        if (s->t_squash) s->t_squash--;
        if (s->t_stun) s->t_stun--;
        if (s->t_contact) s->t_contact--;
        if (s->t_wait) s->t_wait--;
        if (s->status == ST_SPIN_KILLED) {
            if (!s->t_spin || !--s->t_spin)
                s->status = ST_FREE;
            continue;
        }
        if (s->t_turn) s->t_turn--;
        if (s->status == ST_FALL)
            fall_update(s);
        else if (s->status == ST_SMUSHED)
            smushed_update(s);
        else if (s->status == ST_GOALCOIN) {
            goalcoin_update(s, (s16)(cameraX - s_lastCamX));
            continue;
        }
        sub_offscreen(s, cameraX);
        if (s->status == ST_NORMAL) {
            if (s->kind == K_BANZAI)
                banzai_update(s, mario);
            else if (s->kind == K_PIRANHA)
                piranha_update(s, mario);
            else if (s->kind == K_SLIDER)
                slider_update(s, mario);
            else if (s->kind == K_TAPE)
                tape_update(s, mario, cameraX);
            else if (s->kind == K_KOOPA)
                koopa_update(s, mario);
            else
                rex_update(s, mario);
        }
    }
    sprite_vs_sprite();
    s_lastCamX = cameraX;
}

/* Spr09F_BanzaiBill_Draw: 4x4 piezas de 16x16; la última fila, la de arriba dada la vuelta */
static u16 banzai_render(const RexSprite *s, u16 spr, u16 cameraX, u16 cameraY)
{
    static const u8 kPiece[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 6, 7, 10, 11, 2, 3 };
    const s16 sx = (s16)((s->x >> 4) - cameraX), sy = (s16)((s->y >> 4) - cameraY);
    u16 n = 0, i;
    if (sx < -64 || sx > SCREEN_W || sy < -64 || sy > 240)
        return 0;
    for (i = 0; i < 16; i++) {
        VDP_setSpriteFull(spr + n, sx + (i & 3) * 16, sy + (i >> 2) * 16, SPRITE_SIZE(2, 2),
                          TILE_ATTR_FULL(SMW_ENEMY_PAL_BANZAI, FALSE, i >= 14, FALSE,
                                         ENEMY_TILE_BASE + SMW_ENEMY_TILE_BANZAI + kPiece[i] * 4),
                          (u8)(spr + n + 1));
        n++;
    }
    return n;
}

/* Spr04F: cabeza de 16x16 ($AC/$AE) y debajo, 8 px más abajo, cuatro hojas de 8x8 ($83 arriba,
 * $C4/$C5 abajo; la columna derecha dada la vuelta). Con prioridad baja: la tubería las tapa. */
static u16 piranha_render(const RexSprite *s, u16 spr, u16 cameraX, u16 cameraY)
{
    const s16 sx = (s16)((s->x >> 4) - cameraX), sy = (s16)((s->y >> 4) - cameraY);
    const u16 leaf = ENEMY_TILE_BASE + SMW_ENEMY_TILE_PIRANHA_LEAF;
    const u8 low = (s->counter2 & 4) ? 2 : 1;
    u16 i;
    if (sx < -16 || sx > SCREEN_W || sy < -32 || sy > 240)
        return 0;
    VDP_setSpriteFull(spr, sx, sy, SPRITE_SIZE(2, 2),
                      TILE_ATTR_FULL(SMW_ENEMY_PAL_PIRANHA_HEAD, FALSE, FALSE, TRUE,
                                     ENEMY_TILE_BASE + SMW_ENEMY_TILE_PIRANHA_HEAD + ((s->walk_counter & 8) ? 0 : 4)),
                      (u8)(spr + 1));
    for (i = 0; i < 4; i++)
        VDP_setSpriteFull(spr + 1 + i, sx + (i & 1) * 8, sy + 8 + (i >> 1) * 8, SPRITE_SIZE(1, 1),
                          TILE_ATTR_FULL(SMW_ENEMY_PAL_PIRANHA_LEAF, FALSE, FALSE, i & 1, leaf + (i >> 1 ? low : 0)),
                          (u8)(spr + 2 + i));
    return 5;
}

/* Koopa azul sin caparazón: $86 deslizándose, $E0 parado, $E0/$E2 andando ($E2 al darse la vuelta);
 * aplastado (GenericSmushedSpriteDraw) dos $EE de 8x8, 8 px más abajo. Mira a la izquierda: se da
 * la vuelta cuando va a la derecha. */
static u16 koopa_render(const RexSprite *s, u16 spr, u16 cameraX, u16 cameraY)
{
    const s16 sx = (s16)((s->x >> 4) - cameraX), sy = (s16)((s->y >> 4) - cameraY);
    const u16 base = ENEMY_TILE_BASE + SMW_ENEMY_TILE_KOOPA;
    u8 dir = s->dir, piece;
    if (sx < -16 || sx > SCREEN_W || sy < -16 || sy > 240)
        return 0;
    if (s->status == ST_SMUSHED) {
        VDP_setSpriteFull(spr, sx, sy + 8, SPRITE_SIZE(1, 1),
                          TILE_ATTR_FULL(SMW_ENEMY_PAL_KOOPA, FALSE, FALSE, FALSE, base + 12), (u8)(spr + 1));
        VDP_setSpriteFull(spr + 1, sx + 8, sy + 8, SPRITE_SIZE(1, 1),
                          TILE_ATTR_FULL(SMW_ENEMY_PAL_KOOPA, FALSE, FALSE, TRUE, base + 12), (u8)(spr + 2));
        return 2;
    }
    if (s->status != ST_NORMAL && s->status != ST_FALL)
        return 0;
    if (s->kind == K_SLIDER) {
        piece = s->t_squash ? 1 : 0;
    } else {
        piece = (u8)(1 + s->frame);
        if (s->t_turn) {                     /* SprXXX_Generic_Spr0to13Gfx */
            piece = 2;
            dir ^= s->t_turn >= 5;
        }
    }
    VDP_setSpriteFull(spr, sx, sy, SPRITE_SIZE(2, 2),
                      TILE_ATTR_FULL(SMW_ENEMY_PAL_KOOPA, FALSE, s->status == ST_FALL, dir == 0, base + piece * 4),
                      (u8)(spr + 1));
    return 1;
}

u16 Enemies_render(u16 firstSprite, u16 cameraX, u16 cameraY)
{

    /* kSpr083_LeftFlyingBlock_DATA_01AE7F: salto del dibujo al golpearla */
    static const u8 kBounce[9] = { 0, 3, 5, 7, 8, 8, 7, 5, 3 };
    u16 n = 0, i;
    for (i = 0; i < FLY_SLOTS; i++) {
        const FlyBlock *b = &s_fly[i];
        const s16 sx = (s16)((b->x >> 4) - cameraX), sy = (s16)((b->y >> 4) - cameraY);
        if (!b->active || sx < -32 || sx > SCREEN_W + 16 || sy < -32 || sy > 240)
            continue;
        if (b->message) { /* kSpr0B9_MessageBox_DATA_038D66: el rebote; tesela $C0 */
            static const u8 kMsgBounce[9] = { 0, 4, 7, 8, 8, 7, 4, 0, 0 };
            VDP_setSpriteFull(firstSprite + n, sx, sy - 1 - kMsgBounce[b->t_bounce >> 1], SPRITE_SIZE(2, 2),
                              TILE_ATTR_FULL(SMW_ENEMY_PAL_MSGBLOCK, FALSE, FALSE, FALSE,
                                             ENEMY_TILE_BASE + SMW_ENEMY_TILE_MSGBLOCK),
                              (u8)(firstSprite + n + 1));
            n++;
            continue;
        }
        VDP_setSpriteFull(firstSprite + n, sx, sy - 1 - kBounce[b->t_bounce >> 1], SPRITE_SIZE(2, 2),
                          TILE_ATTR_FULL(SMW_EFFECT_PALETTE, FALSE, FALSE, FALSE,
                                         ITEM_TILE_BASE + (b->state ? SMW_ITEM_TILE_FLYBLOCK_USED : SMW_ITEM_TILE_FLYBLOCK)),
                          (u8)(firstSprite + n + 1));
        n++;
        if (!b->state) {
            /* DrawWingTiles: alas plegadas ($5D, 8x8) o abiertas ($C6, 16x16) cada 8 cuadros */
            const bool up = (b->counter & 8) != 0;
            const u16 tile = ITEM_TILE_BASE + (up ? SMW_ITEM_TILE_WING_BIG : SMW_ITEM_TILE_WING_SMALL);
            const u8 size = up ? SPRITE_SIZE(2, 2) : SPRITE_SIZE(1, 1);
            const s16 wy = sy + (up ? -10 : -2);
            VDP_setSpriteFull(firstSprite + n, sx + (up ? -11 : -3), wy, size,
                              TILE_ATTR_FULL(SMW_ITEM_PALETTE, FALSE, FALSE, TRUE, tile), (u8)(firstSprite + n + 1));
            n++;
            VDP_setSpriteFull(firstSprite + n, sx + 11, wy, size,
                              TILE_ATTR_FULL(SMW_ITEM_PALETTE, FALSE, FALSE, FALSE, tile), (u8)(firstSprite + n + 1));
            n++;
        }
    }
    for (i = 0; i < SLOTS; i++) {
        RexSprite *s = &s_spr[i];
        u8 frame, r3, part;
        s16 sx, sy;
        if (s->kind == K_BANZAI && (s->status == ST_NORMAL || s->status == ST_FALL)) {
            n += banzai_render(s, firstSprite + n, cameraX, cameraY);
            continue;
        }
        if (s->status == ST_GOALCOIN) {
            const s16 sx = (s16)((s->x >> 4) - cameraX), sy = (s16)((s->y >> 4) - cameraY);
            if (sx < -16 || sx > SCREEN_W || sy < -16 || sy > 240)
                continue;
            if (s->t_spin) { /* kSprStatus06_GoalCoins_SmokeTiles: $66, $64, $62, $60 */
                VDP_setSpriteFull(firstSprite + n, sx, sy, SPRITE_SIZE(2, 2),
                                  TILE_ATTR_FULL(SMW_EFFECT_PALETTE, FALSE, FALSE, FALSE,
                                                 ITEM_TILE_BASE + SMW_ITEM_TILE_SMOKE + (3 - (s->t_spin >> 2)) * 4),
                                  (u8)(firstSprite + n + 1));
                n++;
            } else { /* PowerUpAndItemGFXRt_DrawCoinSprite */
                static const u8 kCoinTile[3] = { 4, 5, 4 };
                const u8 phase = (u8)((s->walk_counter >> 2) & 3);
                if (!phase) {
                    VDP_setSpriteFull(firstSprite + n, sx, sy, SPRITE_SIZE(2, 2),
                                      TILE_ATTR_FULL(SMW_EFFECT_PALETTE, FALSE, FALSE, FALSE, ITEM_TILE_BASE + SMW_ITEM_TILE_COIN),
                                      (u8)(firstSprite + n + 1));
                    n++;
                } else {
                    const u16 t = ITEM_TILE_BASE + SMW_ITEM_TILE_COIN + kCoinTile[phase - 1];
                    VDP_setSpriteFull(firstSprite + n, sx + 4, sy, SPRITE_SIZE(1, 1),
                                      TILE_ATTR_FULL(SMW_EFFECT_PALETTE, FALSE, FALSE, FALSE, t), (u8)(firstSprite + n + 1));
                    VDP_setSpriteFull(firstSprite + n + 1, sx + 4, sy + 8, SPRITE_SIZE(1, 1),
                                      TILE_ATTR_FULL(SMW_EFFECT_PALETTE, FALSE, TRUE, FALSE, t), (u8)(firstSprite + n + 2));
                    n += 2;
                }
            }
            continue;
        }
        if (s->kind == K_TAPE) { /* Spr07B_GoalTape_Draw: $D4, $D5, $D5 en x - 8, x, x + 8; y + 8 */
            const s16 sx = (s16)((s->x >> 4) - cameraX), sy = (s16)((s->y >> 4) - cameraY) + 8;
            u8 k;
            if (s->status != ST_NORMAL || sx < -8 || sx > SCREEN_W + 8 || sy < -8 || sy > 240)
                continue;
            for (k = 0; k < 3; k++) {
                VDP_setSpriteFull(firstSprite + n, sx - 8 + k * 8, sy, SPRITE_SIZE(1, 1),
                                  TILE_ATTR_FULL(SMW_ENEMY_PAL_TAPE, TRUE, FALSE, FALSE,
                                                 ENEMY_TILE_BASE + SMW_ENEMY_TILE_TAPE + (k ? 1 : 0)),
                                  (u8)(firstSprite + n + 1));
                n++;
            }
            continue;
        }
        if (s->kind == K_SLIDER || s->kind == K_KOOPA) {
            n += koopa_render(s, firstSprite + n, cameraX, cameraY);
            continue;
        }
        if (s->kind == K_PIRANHA) {
            if (s->status == ST_NORMAL)
                n += piranha_render(s, firstSprite + n, cameraX, cameraY);
            continue;
        }
        if (s->status != ST_NORMAL)
            continue;
        frame = s->frame;
        if (s->t_squash)
            frame = 5;
        if (s->t_stun)
            frame = 2;
        r3 = (u8)(frame * 2);
        sx = (s16)((s->x >> 4) - cameraX);
        sy = (s16)((s->y >> 4) - cameraY);
        if (sx < -32 || sx > SCREEN_W + 16 || sy < -48 || sy > 240)
            continue;
        for (part = 0; part < 2; part++) {
            const u8 v2 = (u8)(1 - part);          /* el SNES dibuja primero la pieza 1 */
            const u8 v6 = r3 | v2;
            const u8 v3 = (u8)(v6 + (s->dir ? 0 : 12));
            const bool big = r3 < 0x0A;
            const u16 attr = TILE_ATTR_FULL(SMW_REX_GENESIS_PALETTE, FALSE, FALSE, s->dir == 0,
                                            REX_TILE_BASE + smwRexTileCell[v6]);
            VDP_setSpriteFull(firstSprite + n, sx + smwRexXDisp[v3], sy + smwRexYDisp[v6],
                              big ? SPRITE_SIZE(2, 2) : SPRITE_SIZE(1, 1), attr, (u8)(firstSprite + n + 1));
            n++;
        }
    }
    return n;
}
