/* Champiñón, flor de fuego, 1UP y la moneda de los enemigos quemados: SprXXX_PowerUps_StarEntry
 * (smw/src/smw_01.c, 01c353) con HandleNormalSpriteGravity (019032), el choque con Mario (01c4ac) y lo
 * que da cada uno (01c538). Las bolas de fuego de Mario y su humo son sprites extendidos:
 * ExtSpr05_MarioFireball (smw_02.c, 029faf) y ExtSpr01_SmokePuff (02a34f).
 *
 * Unidades como en enemies.c: posiciones en 1/16 de píxel y velocidades con signo en 1/16 de píxel
 * por cuadro. Al salir del bloque sube 1/4 de píxel por cuadro durante 62 cuadros, detrás del bloque:
 * en el SNES con prioridad de sprite 1 (debajo de la capa 1); aquí el bloque se pone en prioridad alta
 * mientras tanto, para que tape la parte del objeto que aún está dentro. */
#include "items.h"
#include "world.h"
#include "hud.h"
#include "enemies.h"
#include "smw_items.h"
#include "smw_level_105.h"
#include "smw_player_physics_tables.h"
#include "../generated/smw105_slope_tables.h"

#define ITEM_SLOTS 4
#define ITEM_TILE ITEM_TILE_BASE
#define NO_BLOCK 0xFFFF
#define SCREEN_W 320
#define LEVEL_BOTTOM (WORLD_HEIGHT_TILES * WORLD_TILE_SIZE + 32)

typedef struct {
    u8 sprite;      /* spr_spriteid; 0 = libre */
    s32 x, y;       /* 1/16 px, esquina de arriba a la izquierda del 16x16 */
    s8 xspeed, yspeed;
    u8 dir;         /* spr_table157c: 0 = a la derecha */
    u8 t_rise;      /* spr_decrementing_table1540: sale del bloque */
    u8 t_contact;   /* spr_decrementing_table154c: aún no se puede coger */
    u8 blocked;     /* spr_table1588: 1 derecha, 2 izquierda, 4 suelo, 8 techo */
    u8 slope;       /* spr_slope_surface_its_on */
    u16 blockMx, blockMy;
    u8 falling;     /* spr_table1534: el de la caja de reserva, cae parpadeando y no da puntos */
} Item;

static Item s_item[ITEM_SLOTS];
static u8 s_frames; /* counter_global_frames / counter_local_frames */

/* Sprites extendidos 8 y 9 (los de las bolas de Mario) */
enum { EXT_FREE = 0, EXT_SMOKE = 1, EXT_FIREBALL = 5 };
typedef struct {
    u8 id;          /* ext_spr_spriteid */
    s16 x;          /* px */
    s32 y;          /* 1/16 px */
    s8 xspeed;      /* px por cuadro */
    s8 yspeed;      /* 1/16 px por cuadro */
    u8 counter;     /* ext_spr_table1765 */
    u8 hits;        /* ext_spr_sub_xpos: cuadros seguidos tocando el nivel */
    u8 timer;       /* ext_spr_decrementing_table176f (humo) */
} ExtSprite;
static ExtSprite s_ext[2];

/* SmokeSpr05_Glitter (0298ca): 16 cuadros soltando una estrellita (MExtSpr02_SmallStar, 23 cuadros)
 * cada 4 */
#define GLITTER_SLOTS 4
#define STAR_SLOTS 12
typedef struct { s16 x, y; u8 timer; } Glitter;
static Glitter s_glitter[GLITTER_SLOTS];
static Glitter s_star[STAR_SLOTS];
static u8 s_starOverwrite;

void Items_spawnGlitter(s16 x, s16 y)
{
    s16 k;
    for (k = GLITTER_SLOTS - 1; k >= 0 && s_glitter[k].timer; k--)
        ;
    if (k < 0)
        return;
    s_glitter[k].x = x;
    s_glitter[k].y = y;
    s_glitter[k].timer = 16;
}

/* SmokeSpr03_TurnAroundSmoke (029927): polvo de 8x8 que dura 19 cuadros y sube 1 px cada 8 */
#define DUST_SLOTS 4
static Glitter s_dust[DUST_SLOTS];

void Items_spawnDust(s16 x, s16 y)
{
    s16 k;
    for (k = DUST_SLOTS - 1; k >= 0 && s_dust[k].timer; k--)
        ;
    if (k < 0)
        return;
    s_dust[k].x = x;
    s_dust[k].y = y;
    s_dust[k].timer = 19;
}

static void update_dust(void)
{
    u8 k;
    for (k = 0; k < DUST_SLOTS; k++)
        if (s_dust[k].timer && (s_dust[k].timer-- & 7) == 0)
            s_dust[k].y--;
}

static void update_glitter(void)
{
    static const s8 kDX[4] = { 4, 8, 4, 0 };
    static const s8 kDY[4] = { -4, 4, 12, 4 };
    u8 k;
    for (k = 0; k < STAR_SLOTS; k++)
        if (s_star[k].timer)
            s_star[k].timer--;
    for (k = 0; k < GLITTER_SLOTS; k++) {
        Glitter *g = &s_glitter[k];
        const u8 v = g->timer;
        s16 j;
        if (!v)
            continue;
        g->timer--;
        if (v & 3)
            continue;
        for (j = STAR_SLOTS - 1; j >= 0 && s_star[j].timer; j--)
            ;
        if (j < 0) {
            if (s_starOverwrite-- == 0)
                s_starOverwrite = STAR_SLOTS - 1;
            j = s_starOverwrite;
        }
        s_star[j].x = g->x + kDX[(g->timer >> 2) & 3];
        s_star[j].y = g->y + kDY[(g->timer >> 2) & 3];
        s_star[j].timer = 23;
    }
}

void Items_init(void)
{
    VDP_loadTileData(smwItemTiles, ITEM_TILE, SMW_ITEM_TILE_COUNT, DMA);
    Items_reset();
}

void Items_reset(void)
{
    memset(s_item, 0, sizeof(s_item));
    memset(s_ext, 0, sizeof(s_ext));
    memset(s_glitter, 0, sizeof(s_glitter));
    memset(s_star, 0, sizeof(s_star));
    memset(s_dust, 0, sizeof(s_dust));
}

static Item *free_item(void)
{
    u8 i;
    for (i = 0; i < ITEM_SLOTS && s_item[i].sprite; i++)
        ;
    if (i == ITEM_SLOTS)
        i = 0; /* el SNES también pisa uno cuando no hay hueco */
    if (s_item[i].sprite && s_item[i].t_rise && s_item[i].blockMx != NO_BLOCK)
        World_setBlockPriority(s_item[i].blockMx, s_item[i].blockMy, FALSE);
    memset(&s_item[i], 0, sizeof(Item));
    return &s_item[i];
}

/* DropReservedItem (028008): cae desde arriba, en medio de la pantalla */
void Items_dropReserve(u16 cameraX, u16 cameraY)
{
    const u8 box = Hud_getItemBox();
    Item *it;
    if (!box)
        return;
    Hud_setItemBox(0);
    if (box > 2)
        return; /* estrella y pluma aún no existen */
    it = free_item();
    it->sprite = (u8)(box + 0x73);
    it->x = (s32)(cameraX + 120 + 32) << 4; /* x+120 en los 256 px del SNES */
    it->y = (s32)(cameraY + 32) << 4;
    it->falling = 1;
    it->blockMx = NO_BLOCK;
}

void Items_spawnCoin(s16 x, s16 y, u8 dir)
{
    Item *it = free_item();
    it->sprite = ITEM_COIN;
    it->x = (s32)x << 4;
    it->y = (s32)y << 4;
    it->yspeed = -48;
    it->dir = dir;
}

void Items_spawnFromBlock(u8 sprite, s16 blockX, s16 blockY)
{
    Item *it = free_item();
    it->sprite = sprite;
    it->x = (s32)blockX << 4;
    it->y = (s32)blockY << 4;
    it->yspeed = -48;
    it->t_rise = 62;
    it->t_contact = 44;
    it->blockMx = (u16)blockX >> 4;
    it->blockMy = (u16)blockY >> 4;
}

void Items_spawnFromSprite(u8 sprite, s16 x, s16 y)
{
    Item *it = free_item();
    it->sprite = sprite;
    it->x = (s32)x << 4;
    it->y = (s32)y << 4;
    it->yspeed = -48;
    it->t_rise = 62;
    it->t_contact = 44;
    it->blockMx = NO_BLOCK;
}

/* ---- Choque con el nivel: como el del Rex (enemies.c), apoyado en el centro (x+8) ---- */
static bool tile_block(u16 t) { return (t >> 8) == 1 && (u8)t >= 0x11 && (u8)t < 0x6E; }
static bool tile_floor(u16 t) { return (t >> 8) == 1 && (u8)t < 0x6E; }
static bool tile_slope(u16 t) { return (t >> 8) == 1 && (u8)t >= 0x6E && (u8)t < 0xD8; }

static s16 ground_push(s16 x, s16 feet, u8 *slope)
{
    u16 t = World_getMap16AtPixel(x, feet);
    u8 off = (u8)(feet & 0xF);
    *slope = 0;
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
        *slope = 1;
        return v;
    }
}

static void level_collision(Item *it)
{
    const s16 px = (s16)(it->x >> 4);
    const s16 py = (s16)(it->y >> 4);
    it->blocked = 0;
    if (it->xspeed > 0 && tile_block(World_getMap16AtPixel(px + 0x0E, py + 8))) {
        it->blocked |= 1;
        it->x = ((s32)(((px + 0x0E) & ~0xF) - 0x0E - 1) << 4) | 0xF;
    } else if (it->xspeed < 0 && tile_block(World_getMap16AtPixel(px + 0x02, py + 8))) {
        it->blocked |= 2;
        it->x = (s32)(((px + 0x02) & ~0xF) + 16 - 0x02) << 4;
    }
    if (it->yspeed < 0) {
        if (tile_block(World_getMap16AtPixel(px + 8, py))) {
            it->blocked |= 8;
            it->y = (s32)((py & ~0xF) + 16) << 4;
        }
    } else {
        u8 slope;
        const s16 push = ground_push((s16)((it->x >> 4) + 8), (s16)(py + 16), &slope);
        if (push >= 0) {
            it->y = ((it->y >> 4) - push) << 4;
            it->blocked |= 4;
            it->slope = slope;
        }
    }
}

/* GetMarioClipping contra GetSpriteClippingA (clipping 0 de los objetos: x+2, 12 de ancho, y+3, 10 de alto) */
static bool touches_mario(const Item *it, const PlayerCore *m)
{
    const bool small = !m->powerup || m->ducking;
    const s16 mx = (s16)(m->x >> 4) + 2, my = (s16)((m->y >> 4) - 16) + (small ? 0x14 : 0x06);
    const s16 mh = small ? 0x0C : 0x1A;
    const s16 sx = (s16)(it->x >> 4) + 2, sy = (s16)(it->y >> 4) + 3;
    const s16 dx = (s16)(sx + 12 - mx), dy = (s16)(sy + 10 - my);
    return dx >= 0 && dx <= 12 + 12 && dy >= 0 && dy <= mh + 10;
}

/* SprXXX_PowerUps_01C538: kSprXXX_PowerUps_GivePowerPtrIndex y GivePoints */
static void collect(Item *it, PlayerCore *m)
{
    const s16 x = (s16)(it->x >> 4), y = (s16)(it->y >> 4);
    switch (it->sprite) {
    case ITEM_MUSHROOM:
    case ITEM_FLOWER: {
        /* SprXXX_PowerUps_01C538: kSprXXX_PowerUps_ItemBoxSprite y GivePowerPtrIndex */
        static const u8 kBox[8] = { 0, 1, 1, 1, 0, 1, 4, 2 };
        const u8 v = (u8)((m->powerup & 3) | ((it->sprite - ITEM_MUSHROOM) << 2));
        if (kBox[v])
            Hud_setItemBox(kBox[v]);
        if (it->sprite == ITEM_MUSHROOM) {
            if (!m->powerup)
                PlayerSmw_giveMushroom(m);
        } else if (m->powerup != 3) {
            PlayerSmw_giveFire(m);
        }
        if (!it->falling)
            Hud_givePoints(9, x, y); /* SprXXX_PowerUps_01C56F: GivePoints(k, 4), 1000 */
        break;
    }
    case ITEM_COIN: /* GiveCoins_OneCoin y GivePoints(k, 1) */
        Hud_giveCoins(1);
        Hud_givePoints(6, x, y);
        break;
    default: /* 1UP */
        Hud_givePoints(13, x, y);
        break;
    }
    if (it->sprite != ITEM_COIN)
        Items_spawnGlitter(x, y); /* SprXXX_PowerUps_01C4F0 */
    it->sprite = 0;
}

static void move(Item *it)
{
    it->xspeed = it->dir ? -8 : 8; /* SetXSpeedBasedOnNormalSpriteFacingDirection */
    if (it->sprite == ITEM_FLOWER)
        it->xspeed = 0;
    else if (it->sprite != ITEM_COIN)
        it->xspeed *= 2;
    /* HandleNormalSpriteGravity */
    it->y += it->yspeed;
    {
        s8 v = (s8)(it->yspeed + 3);
        if (v >= 0 && v >= 0x40)
            v = 0x40;
        it->yspeed = v;
    }
    it->x += it->xspeed;
    level_collision(it);
    if (s_frames & 3)
        it->yspeed--;
    if (it->blocked & 8)
        it->yspeed = 0;
    if (it->blocked & 4) {
        const u8 v6 = (u8)(it->yspeed + 1);
        it->yspeed = it->slope ? 24 : 0; /* SetNormalSpriteYSpeedBasedOnSlope */
        if (it->sprite == ITEM_COIN) {
            /* la moneda rebota con la mitad de la velocidad con que cayó */
            const u8 v4 = (u8)-(v6 >> 1);
            if (v4 < 0xFC)
                it->yspeed = (s8)v4;
        }
    }
    if (it->blocked & 3)
        it->dir ^= 1; /* ChangeNormalSpriteDirection */
}

/* ---- Bolas de fuego ---- */
/* kSpawnPlayerFireball_InitialXSpeed / xlo / ylo (sin Yoshi) */
static const s8 kFireXSpeed[2] = { -3, 3 };
static const s8 kFireX[2] = { 0, 8 };
/* kExtSpr05_MarioFireball_DATA_029F99 / 029FA2: rebote según la cuesta (índice tipo + 4) */
static const u8 kFireBounceSpeed[9] = { 0x0, 0xb8, 0xc0, 0xc8, 0xd0, 0xd8, 0xe0, 0xe8, 0xf0 };
static const u8 kFireBounceLift[9] = { 0x0, 0x5, 0x3, 0x2, 0x2, 0x2, 0x2, 0x2, 0x2 };
/* kSlopeDataTables_SlopeType */
static const u8 kSlopeType[33] = { 0xff, 0xff, 0xff, 0xff, 0x1, 0x1, 0x1, 0x1, 0xfe, 0xfe, 0x2, 0x2, 0xfd, 0x3, 0xfd,
                                   0x3, 0xfd, 0x3, 0xfd, 0x0, 0x0, 0x0, 0x0, 0x0, 0x8, 0x8, 0xf8, 0xf8, 0xfc, 0xfc,
                                   0x4, 0x4, 0x0 };

bool Items_shootFireball(s16 playerX, s16 playerY, u8 facing)
{
    u8 k = 2;
    ExtSprite *e;
    while (s_ext[k - 1].id) /* huecos 9 y 8 */
        if (--k == 0)
            return FALSE;
    e = &s_ext[k - 1];
    memset(e, 0, sizeof(*e));
    e->id = EXT_FIREBALL;
    e->yspeed = 48;
    e->xspeed = kFireXSpeed[facing & 1];
    e->x = (s16)(playerX + kFireX[facing & 1]);
    e->y = (s32)(playerY + 8) << 4;
    return TRUE;
}

/* HandleExtendedSpriteLevelCollision (02a56e): el punto (x+4, y+8). Devuelve 1 si choca; *slope el
 * tipo de cuesta (kSlopeDataTables_SlopeType) */
static u8 fireball_level(ExtSprite *e, s8 *slope)
{
    *slope = 0;
    for (;;) {
        const s16 bx = (s16)(e->x + 4);
        const s16 by = (s16)((e->y >> 4) + 8);
        const u16 t = World_getMap16AtPixel(bx, by);
        u8 lo, k, shape;
        if ((t >> 8) != 1)
            return 0; /* página 0: nada sólido */
        lo = (u8)t;
        if (lo < 0x11)
            return (by & 0xF) < 6;
        if (lo < 0x6E)
            return 1;
        if (lo >= 0xD8) {
            if ((by & 0xF) >= 6)
                return 0;
            e->y -= 2 << 4;
            continue;
        }
        k = smwSlopeSteepnessTileset0[lo - 0x6E];
        shape = kSlopeDataTables_ShapeOfSlope[(k << 4) | (bx & 0xF)];
        if ((by & 0xF) < 0xC && (by & 0xF) < shape)
            return 0;
        *slope = (s8)kSlopeType[k];
        return 1;
    }
}

static void to_smoke(ExtSprite *e)
{
    e->id = EXT_SMOKE; /* ExtSpr05_MarioFireball_02A045 */
    e->timer = 15;
}

static void update_ext(u8 k, ExtSprite *e, u16 cameraX, u16 cameraY, bool locked)
{
    if (e->id == EXT_SMOKE) {
        if (!locked && e->timer)
            e->timer--;
        if (!e->timer)
            e->id = EXT_FREE;
        return;
    }
    if (locked)
        return;
    {
        const s16 dy = (s16)((e->y >> 4) - (s16)cameraY);
        const s16 dx = (s16)(e->x - (s16)cameraX);
        if (dy < 0 || dy >= 256 || dx < 0 || dx >= SCREEN_W) {
            e->id = EXT_FREE; /* fuera de la pantalla */
            return;
        }
    }
    e->counter++;
    /* CheckPlayerFireballToNormalSpriteCollision: uno de cada cuatro cuadros */
    if (((s_frames ^ (8 + k)) & 3) == 0 &&
        Enemies_fireballHit((s16)(e->x - 2), (s16)((e->y >> 4) - 4), 12, 19)) {
        to_smoke(e);
        return;
    }
    if (e->yspeed < 48)
        e->yspeed += 4;
    {
        s8 slope;
        if (fireball_level(e, &slope)) {
            if (++e->hits >= 2) {
                to_smoke(e);
                return;
            }
            if (e->xspeed < 0)
                slope = (s8)-slope;
            e->yspeed = (s8)kFireBounceSpeed[(u8)(slope + 4)];
            e->y -= (s32)kFireBounceLift[(u8)(slope + 4)] << 4;
        } else {
            e->hits = 0;
        }
    }
    e->x += e->xspeed;
    e->y += e->yspeed;
}

void Items_update(PlayerCore *mario, u16 cameraX, u16 cameraY, bool locked)
{
    u8 i;
    if (!locked) {
        s_frames++;
        update_glitter();
        update_dust();
    }
    for (i = 2; i-- > 0;)
        if (s_ext[i].id)
            update_ext(i, &s_ext[i], cameraX, cameraY, locked);
    for (i = 0; i < ITEM_SLOTS; i++) {
        Item *it = &s_item[i];
        if (!it->sprite)
            continue;
        if (!locked) {
            if (it->t_rise) it->t_rise--;
            if (it->t_contact) it->t_contact--;
        }
        if (!locked && mario->state == PLAYER_STATE_NORMAL && !it->t_contact && it->t_rise < 0x18 &&
            touches_mario(it, mario)) {
            if (it->t_rise && it->blockMx != NO_BLOCK)
                World_setBlockPriority(it->blockMx, it->blockMy, FALSE);
            collect(it, mario);
            continue;
        }
        if (it->falling) {
            if (!locked)
                it->y += 16;
            if ((it->y >> 4) > (s32)cameraY + 240)
                it->sprite = 0;
            continue;
        }
        if (it->t_rise) {
            /* sale del bloque, detrás de él */
            if (!locked) {
                it->yspeed = -4;
                it->y += it->yspeed;
            }
            if (it->blockMx != NO_BLOCK)
                World_setBlockPriority(it->blockMx, it->blockMy, it->t_rise > 1);
            continue;
        }
        if (locked)
            continue;
        move(it);
        /* SubOffscreen */
        {
            const s16 x = (s16)(it->x >> 4);
            if (x < (s16)cameraX - 64 || x > (s16)cameraX + SCREEN_W + 48 || (it->y >> 4) > LEVEL_BOTTOM)
                it->sprite = 0;
        }
    }
}

static u16 put(u16 n, s16 x, s16 y, u8 size, u8 pal, bool vflip, bool hflip, u16 tile)
{
    VDP_setSpriteFull(n, x, y, size, TILE_ATTR_FULL(pal, FALSE, vflip, hflip, ITEM_TILE + tile), (u8)(n + 1));
    return 1;
}

/* PowerUpAndItemDraw: una tesela de 16x16 un píxel más arriba; la flor se da la vuelta cada 8 cuadros.
 * La moneda (PowerUpAndItemGFXRt_DrawCoinSprite) gira: un 16x16 o dos 8x8 en x+4. */
u16 Items_render(u16 firstSprite, u16 cameraX, u16 cameraY)
{
    /* kExtSpr01_SmokePuff_Tiles ($66, $64, $60, $62) en el orden de SMW_ITEM_TILE_SMOKE ($60, $62, $64, $66) */
    static const u8 kSmokeFrame[4] = { 3, 2, 0, 1 };
    /* kPowerUpAndItemGFXRt_DrawCoinSprite_Tiles: $EA, $FA, $EA */
    static const u8 kCoinTile[3] = { 4, 5, 4 };
    /* kSmokeSpr03_TurnAroundSmoke_Tiles: $66, $66, $64, $62, $62 (la de arriba a la izquierda de cada humo) */
    static const u8 kDustTile[5] = { 3, 3, 2, 1, 1 };
    u16 n = firstSprite;
    u8 i;
    for (i = 0; i < DUST_SLOTS; i++) {
        const Glitter *d = &s_dust[i];
        const s16 sx = (s16)(d->x - cameraX), sy = (s16)(d->y - cameraY);
        if (!d->timer || sx < -8 || sx >= SCREEN_W || sy < -8 || sy >= 224)
            continue;
        n += put(n, sx, sy, SPRITE_SIZE(1, 1), SMW_EFFECT_PALETTE, FALSE, FALSE,
                 SMW_ITEM_TILE_SMOKE + kDustTile[d->timer >> 2] * 4);
    }
    for (i = 0; i < STAR_SLOTS; i++) {
        /* kMExtSpr02_SmallStar_Tiles: $66, $6E y nada */
        const Glitter *st = &s_star[i];
        const s16 sx = (s16)(st->x - cameraX), sy = (s16)(st->y - cameraY);
        if (!st->timer || (st->timer >> 3) >= 2 || sx < -8 || sx >= SCREEN_W || sy < -8 || sy >= 224)
            continue;
        n += put(n, sx, sy, SPRITE_SIZE(1, 1), SMW_EFFECT_PALETTE, FALSE, FALSE,
                 SMW_ITEM_TILE_STAR + (st->timer >> 3));
    }
    for (i = 0; i < 2; i++) {
        const ExtSprite *e = &s_ext[i];
        const s16 sx = (s16)(e->x - cameraX), sy = (s16)((e->y >> 4) - cameraY);
        if (!e->id || sx < -16 || sx >= SCREEN_W || sy < -16 || sy >= 224)
            continue;
        if (e->id == EXT_FIREBALL) {
            /* GenericExtendedSpriteGFXRt_FireballEntry: $2C/$2D y, la mitad del tiempo, dada la vuelta */
            const u8 v = (s_frames >> 2) & 3;
            const bool right = e->xspeed >= 0;
            n += put(n, sx, sy, SPRITE_SIZE(1, 1), SMW_ITEM_PALETTE, v >= 2, right ^ (v >= 2),
                     SMW_ITEM_TILE_FIREBALL + (v & 1));
        } else {
            const u8 f = (s_frames >> 2) & 3; /* kExtSpr01_SmokePuff_Prop: 0, X, XY, Y */
            n += put(n, sx, sy, SPRITE_SIZE(2, 2), SMW_EFFECT_PALETTE, f >= 2, f == 1 || f == 2,
                     SMW_ITEM_TILE_SMOKE + kSmokeFrame[e->timer >> 2] * 4);
        }
    }
    for (i = 0; i < ITEM_SLOTS; i++) {
        const Item *it = &s_item[i];
        s16 sx, sy;
        if (!it->sprite || it->t_rise >= 0x36 || (it->falling && !(s_frames & 0xC)))
            continue;
        sx = (s16)((it->x >> 4) - cameraX);
        sy = (s16)((it->y >> 4) - cameraY);
        if (sx < -16 || sx > SCREEN_W || sy < -16 || sy > 224)
            continue;
        if (it->sprite == ITEM_COIN) {
            const u8 phase = (u8)(((s_frames + i) >> 2) & 3);
            if (!phase) {
                n += put(n, sx, sy, SPRITE_SIZE(2, 2), SMW_EFFECT_PALETTE, FALSE, FALSE, SMW_ITEM_TILE_COIN);
            } else {
                const u16 t = SMW_ITEM_TILE_COIN + kCoinTile[phase - 1];
                n += put(n, sx + 4, sy, SPRITE_SIZE(1, 1), SMW_EFFECT_PALETTE, FALSE, FALSE, t);
                n += put(n, sx + 4, sy + 8, SPRITE_SIZE(1, 1), SMW_EFFECT_PALETTE, TRUE, FALSE, t);
            }
        } else if (it->sprite == ITEM_FLOWER) {
            n += put(n, sx, sy - 1, SPRITE_SIZE(2, 2), SMW_ITEM_PALETTE, FALSE, (s_frames & 8) == 0, SMW_ITEM_TILE_FLOWER);
        } else {
            n += put(n, sx, sy - 1, SPRITE_SIZE(2, 2), SMW_ITEM_PALETTE, FALSE, it->dir == 0,
                     it->sprite == ITEM_ONEUP ? SMW_ITEM_TILE_ONEUP : SMW_ITEM_TILE_MUSHROOM);
        }
    }
    return n - firstSprite;
}
