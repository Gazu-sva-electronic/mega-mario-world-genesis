/* Movimiento normal de Mario, traducido de smw/src/smw_00.c con las mismas unidades y tablas.
 *
 * Orden de cada cuadro igual que PlayerState00_00CD24 (00cd24): mover (UpdatePlayerSpritePosition),
 * choques con el nivel, HandlePlayerPhysics (00d5f2: andar, correr, saltar, rozamiento, medidor P),
 * HandlePlayerPhysics_InAir (00d7e4: gravedad) y SetPlayerPose (00ceb1).
 *
 * Unidades del SNES:
 *   p->vx    = player_xspeed  ($7B), con signo, 1/16 de píxel por cuadro
 *   p->sub_x = player_sub_xspeed ($7A), parte fraccionaria: las tablas de aceleración suman a la
 *              palabra de 16 bits (xspeed << 8 | sub_xspeed)
 *   p->vy    = player_yspeed ($7D), con signo, 1/16 de píxel por cuadro
 *   p->x/y   = posición con 4 bits fraccionarios, como xpos + nibble alto de sub_xpos
 *
 * Aún no: capa, nadar, trepar, Yoshi, hielo, llevar objetos, deslizarse agachado. */
#include "physics.h"
#include "smw_player_physics_tables.h"
#include "smw_player.h"
#include "../generated/smw105_slope_tables.h"

/* Bits de io_controller_hold1/press1 (byetUDLR) y press2 (axlr----) */
#define SNES_RIGHT 0x01
#define SNES_LEFT  0x02
#define SNES_DOWN  0x04
#define SNES_UP    0x08
#define SNES_Y     0x40 /* correr */
#define SNES_B     0x80 /* saltar */
#define SNES_A     0x80 /* en press2: salto con giro */

#define IN_AIR_JUMP      11
#define IN_AIR_RUNJUMP   12
#define IN_AIR_FALL      36

static u16 speed_word(const PlayerCore *p)
{
    return (u16)(((u16)(u8)p->vx << 8) | (u8)p->sub_x);
}

static void set_speed_word(PlayerCore *p, u16 w)
{
    p->vx = (s8)(w >> 8);
    p->sub_x = (u8)w;
}

static u8 abs8(s16 v)
{
    return (u8)(v < 0 ? -v : v);
}

/* HandlePlayerPhysics_UpdatePMeterEx (00d96a) */
static u8 update_pmeter(PlayerCore *p, u8 j)
{
    s8 v = (s8)(smwPhysPMeterDelta[j] + p->pmeter);
    if (v < 0)
        v = 0;
    if ((u8)v >= 0x70) {
        j++;
        v = 0x70;
    }
    p->pmeter = (u8)v;
    return j;
}

/* HandlePlayerPhysics_00D76B/00D772: rozamiento hacia la velocidad de reposo del suelo (en cuesta
 * no es 0: se resbala). Fuera del agua siempre usa DATA_00D2CD. */
static void friction(PlayerCore *p)
{
    const u8 k = p->slope_state >> 2;
    u8 j = p->slope_state >> 1;
    const u16 target = smwPhysSlopeTargetSpeed[k >> 1];
    if ((s8)((u8)p->vx - (u8)(target >> 8)) < 0)
        j += 2;
    const u16 step = smwPhysFriction[j >> 1];
    u16 w = (u16)(speed_word(p) + step);
    if (((step ^ (u16)(w - target)) & 0x8000) == 0)
        w = target;
    set_speed_word(p, w);
}

/* HandlePlayerPhysics_00D742: acelera hacia la velocidad máxima j, o frena si ya la pasó */
static void accelerate(PlayerCore *p, u8 k, u8 j)
{
    const u8 top = smwPhysMaxSpeed[j];
    const u8 xs = (u8)p->vx;
    if (xs == top || ((top ^ (u8)(xs - top)) & 0x80) == 0) {
        friction(p);
        return;
    }
    set_speed_word(p, (u16)(speed_word(p) + smwPhysMarioAccel[k >> 1]));
}

/* HandlePlayerPhysics (00d5f2), sin capa, hielo ni deslizarse agachado por cuestas */
static void handle_physics(PlayerCore *p, u8 hold1, u8 press1, u8 press2)
{
    const u8 slope = p->slope_state; /* player_slope_player_is_on1 */

    if (!p->in_air) {
        p->ducking = 0;
        if (!p->sliding && (hold1 & SNES_DOWN))
            p->ducking = SNES_DOWN;
        if (((press2 | press1) & SNES_B) == 0) {
            if (p->ducking) {
                update_pmeter(p, 0);
                friction(p);
                return;
            }
        } else {
            u8 idx = (abs8(p->vx) >> 2) & 0xFE;
            if ((press2 & SNES_A) && !p->carrying) {
                p->spin_jump = 1;
                idx++;
            }
            if (idx > 15)
                idx = 15;
            p->vy = (s8)smwPhysJumpSpeed[idx];
            p->in_air = (p->pmeter >= 0x70) ? IN_AIR_RUNJUMP : IN_AIR_JUMP;
            p->sliding = 0;
        }
    }

    if ((hold1 & (SNES_RIGHT | SNES_LEFT)) == 0) {
        /* HandlePlayerPhysics_00D764 */
        update_pmeter(p, 0);
        if (!p->in_air)
            friction(p);
        return;
    }

    const u8 right = hold1 & SNES_RIGHT;
    p->facing = right;
    u8 k = (u8)(slope | (right << 2));
    if (p->vx && (((u8)(smwPhysMarioAccel[k >> 1] >> 8) ^ (u8)p->vx) & 0x80)) {
        p->turning = 13; /* derrapar al cambiar de sentido (humo: pendiente) */
        k = (u8)(k - 112);
    }

    u8 run = 0;
    if (hold1 & SNES_Y) {
        k += 2;
        run = 1;
        if (abs8(p->vx) >= 35) {
            if (!p->in_air) {
                p->timer_running_takeoff = 16;
                run = 2;
            } else if (p->in_air == IN_AIR_RUNJUMP) {
                run = 2;
            }
        }
    }
    run = update_pmeter(p, run);
    accelerate(p, k, (u8)(right | slope | (run << 1)));
}

/* HandlePlayerPhysics_InAir (00d7e4) para Mario sin capa: HandlePlayerPhysics_D930 */
static void handle_gravity(PlayerCore *p, u8 hold1)
{
    const u8 j = (hold1 & SNES_B) ? 1 : 0;
    u8 v = (u8)p->vy;
    if ((v & 0x80) == 0) {
        if (v >= smwPhysMaxFallSpeed[j])
            v = smwPhysMaxFallSpeed[j];
        if (p->in_air == IN_AIR_JUMP)
            p->in_air = IN_AIR_FALL;
    }
    p->vy = (s8)(u8)(smwPhysGravity[j] + v);
}

/* SetPlayerPose_Entry3 (00cfc3): pasos al andar */
static u8 walking_pose(PlayerCore *p, u8 hold1, u8 speed)
{
    u8 override = 0;
    if (!speed) {
        p->anim_frame = 0;
        if (hold1 & SNES_UP)
            override = 3; /* mirar arriba */
    } else if (!p->pose_timer) {
        s8 f = (s8)(p->anim_frame - 1);
        if (f < 0)
            f = (s8)smwPoseWalkingCount[p->powerup & 3];
        p->anim_frame = (u8)f;
        p->pose_timer = smwPoseAnimSpeed[speed >> 3];
    }
    u8 pose = (u8)(override + p->anim_frame);
    if (speed >= 0x2F)
        pose += 4; /* a toda velocidad: pasos de carrera */
    return pose;
}

/* CheckPowerUpSpecificPlayerAttacks (00d062), la parte del fuego: Y/X (B en la Genesis) dispara;
 * con el salto con giro sale una sola cada 16 cuadros, alternando el lado */
static void fire_attack(PlayerCore *p, u8 press1, const WorldQuery *w)
{
    if (p->powerup != 3 || p->ducking || !w->shoot_fireball)
        return;
    if (!(press1 & SNES_Y)) {
        if (!p->spin_jump || (++p->spin_fire_timer & 0xF) != 0)
            return;
        p->facing = (p->spin_fire_timer & 0x10) != 0;
    }
    if (w->shoot_fireball((s16)(p->x >> 4), (s16)((p->y >> 4) - 16), p->facing))
        p->fire_pose_timer = 10;
}

/* SetPlayerPose (00ceb1), sin capa ni objetos */
static void set_pose(PlayerCore *p, u8 hold1)
{
    u8 pose;
    if (p->ducking)
        pose = 0x3C;
    else if (p->fire_pose_timer && !p->spin_jump)
        pose = p->in_air ? 0x16 : 0x3F; /* lanzando una bola */
    else if (p->in_air && !p->timer_running_takeoff)
        pose = p->in_air;
    else if (!p->in_air && p->turning)
        pose = p->turning;
    else
        pose = walking_pose(p, hold1, abs8(p->vx));

    if (pose >= 0x40)
        pose = 0;
    p->pose = pose;
}

/* Copia para las pruebas con tools/emulators/lr_run.py --symshot (x, y, vx, vy, in_air, pose, pmeter) */
volatile struct { s32 x, y; s16 vx, vy; u8 in_air, pose, pmeter, pad; } g_smw_dbg __attribute__((used));

/* ---- Choques con el nivel ----
 * Puntos de kGetPlayerLevelCollisionMap16ID_DATA (smw_00.c), medidos desde la esquina superior
 * izquierda como player_xpos/player_ypos del SNES. Mario pequeño (o agachado): cabeza (8,$10),
 * costados ($E/2, $16 y $1A), pies (5/$B,$20). Grande: cabeza (8,8), costados ($F y $1A). Las cuestas
 * se miden en x+8. p->y guarda el centro (arriba + 16), de ahí top = y - 16. */
#define PROBE_SIDE_Y2  0x1A
#define PROBE_FEET_Y   0x20
/* RunPlayerBlockCode_EB77: el juego grande solo si tiene poder y no está agachado */
#define IS_BIG(p) ((p)->powerup && !(p)->ducking)
#define PROBE_HEAD_Y(p)  (IS_BIG(p) ? 0x08 : 0x10)
#define PROBE_SIDE_Y1(p) (IS_BIG(p) ? 0x0F : 0x16)
#define PROBE_RIGHT_X  0x0E
#define PROBE_LEFT_X   0x02

/* Clases de bloque como RunPlayerBlockCode_EB77 (smw_00.c): la página 0 (byte alto 0) nunca es
 * sólida (monedas, agua, decorado, el relleno de las colinas); en la página 1, $00-$10 son
 * repisas (solo pisables desde arriba), $11-$6D bloques macizos y $6E-$D7 cuestas. */
static bool tile_is_slope(u16 t)
{
    const u8 lo = (u8)t;
    return (t >> 8) == 1 && lo >= 0x6E && lo < 0xD8;
}

static bool tile_is_block(u16 t)
{
    const u8 lo = (u8)t;
    return (t >> 8) == 1 && lo >= 0x11 && lo < 0x6E;
}

static bool tile_is_floor(u16 t)
{
    return (t >> 8) == 1 && (u8)t < 0x6E;
}

static bool tile_is_wall(const WorldQuery *w, s16 x, s16 y)
{
    return tile_is_block(w->get_map16(x, y));
}

/* Pie sobre cuesta, como RunPlayerBlockCode_EB77 tras LABEL_73: posición del pie dentro del bloque
 * menos ShapeOfSlope[(x+8)&15 | 16*k]; si el bloque del pie es de apoyo ($D8-$FA) se usa la cuesta
 * de arriba con 16 más. Devuelve cuánto subirlo, o -1. */
static s16 slope_push(const WorldQuery *w, s16 px, s16 tile_x, s16 feet, u8 *k_out)
{
    u16 t = w->get_map16(tile_x, feet);
    u8 off = (u8)(feet & 0xF);
    if ((t >> 8) == 1 && (u8)t >= 0xD8) {
        if ((u8)t >= 0xFB)
            return -1;
        t = w->get_map16(tile_x, (s16)(feet - 16));
        if (!tile_is_slope(t))
            return -1;
        off += 16;
    }
    if (!tile_is_slope(t))
        return -1;
    const u8 k = smwSlopeSteepnessTileset0[(u8)t - 0x6E] /* YI1 es tileset 0 */;
    const u8 shape = kSlopeDataTables_ShapeOfSlope[(((px + 8) & 0xF)) | (k << 4)];
    const u8 v = (u8)(off - shape);
    if ((v & 0x80) || v >= kSlopeDataTables_Player_SnapToSlopeDistance[k])
        return -1;
    *k_out = k;
    return v;
}

/* Los seis puntos de Mario pequeño de kGetPlayerLevelCollisionMap16ID_DATA_00E832/E89C: todos
 * recogen monedas (RunPlayerBlockCode_00F309). El de los lados depende de en qué mitad del bloque
 * está Mario. */
static void touch_coins(PlayerCore *p, const WorldQuery *w)
{
    static const u8 kX[2][6] = { { 0x08, 0x0E, 0x0E, 0x08, 0x05, 0x0B }, { 0x08, 0x02, 0x02, 0x08, 0x0B, 0x05 } };
    static const u8 kY[2][6] = { { 0x18, 0x1A, 0x16, 0x10, 0x20, 0x20 }, { 0x12, 0x1A, 0x0F, 0x08, 0x20, 0x20 } };
    const s16 px = (s16)(p->x >> 4);
    const s16 top = (s16)((p->y >> 4) - 16);
    const u8 half = (px & 0xF) >= 8;
    u8 i;
    if (!w->touch_point)
        return;
    for (i = 0; i < 6; i++)
        if (w->touch_point(px + kX[half][i], top + kY[IS_BIG(p)][i], px, top) && !p->powerup)
            p->powerup = 1; /* la barra de mitad de nivel: grande sin animación */
}

static void collide_level(PlayerCore *p, const WorldQuery *w)
{
    p->slope_state = 0; /* ResetPlayerLevelCollisionRAM */
    s16 px = (s16)(p->x >> 4);
    s16 top = (s16)((p->y >> 4) - 16);

    /* Paredes (las cuestas no son pared) */
    if (p->vx > 0 && (tile_is_wall(w, px + PROBE_RIGHT_X, top + PROBE_SIDE_Y1(p)) ||
                      tile_is_wall(w, px + PROBE_RIGHT_X, top + PROBE_SIDE_Y2))) {
        px = (s16)(((px + PROBE_RIGHT_X) & ~0xF) - PROBE_RIGHT_X - 1);
        p->x = (q4_t)px << 4 | 0xF;
        p->vx = 0;
        p->sub_x = 0;
    } else if (p->vx < 0 && (tile_is_wall(w, px + PROBE_LEFT_X, top + PROBE_SIDE_Y1(p)) ||
                             tile_is_wall(w, px + PROBE_LEFT_X, top + PROBE_SIDE_Y2))) {
        px = (s16)(((px + PROBE_LEFT_X) & ~0xF) + 16 - PROBE_LEFT_X);
        p->x = (q4_t)px << 4;
        p->vx = 0;
        p->sub_x = 0;
    }
    if (px < 0) {
        px = 0;
        p->x = 0;
        p->vx = 0;
        p->sub_x = 0;
    } else if (px > w->level_width_px - 16) {
        px = (s16)(w->level_width_px - 16);
        p->x = (q4_t)px << 4;
        p->vx = 0;
        p->sub_x = 0;
    }

    /* Techo; los bloques $111-$12D reaccionan al golpe (CheckIfBlockWasHit) */
    if (p->vy < 0 && tile_is_wall(w, px + 8, top + PROBE_HEAD_Y(p))) {
        const s16 head = PROBE_HEAD_Y(p);
        if (w->hit_block)
            w->hit_block(px + 8, top + head, p->powerup);
        top = (s16)(((top + head) & ~0xF) + 16 - head);
        p->y = (q4_t)(top + 16) << 4;
        p->vy = 0;
        return;
    }

    /* Suelo (LABEL_73 y LABEL_95 de RunPlayerBlockCode_EB77): el primer pie mira cuestas y suelo
     * plano, el segundo solo suelo plano; en plano solo se posa si el pie entró menos de 8 px. */
    if (p->vy < 0)
        return;
    const s16 feet = (s16)(top + PROBE_FEET_Y);
    const s16 fx1 = ((px & 0xF) < 8) ? 0x05 : 0x0B;
    const s16 fx2 = (s16)(0x10 - fx1);
    s16 push = -1;
    u8 k = 0;
    bool slope = false;
    u16 t = w->get_map16(px + fx1, feet);
    if ((t >> 8) == 1 && (u8)t < 0x6E) {
        if ((feet & 0xF) < 8)
            push = feet & 0xF;
    } else if ((t >> 8) == 1) {
        push = slope_push(w, px, px + fx1, feet, &k);
        slope = push >= 0;
    }
    if (push < 0) {
        t = w->get_map16(px + fx2, feet);
        if (tile_is_floor(t) && (feet & 0xF) < 8)
            push = feet & 0xF;
    }
    if (push < 0)
        return;
    p->y -= (q4_t)push << 4;
    p->y &= ~(q4_t)0xF; /* el SNES deja el pie justo en la superficie */
    if (slope) {
        /* RunPlayerBlockCode_00EEE1: velocidad Y de reposo de la cuesta, para seguirla al bajar */
        const u8 rest = kSlopeDataTables_Player_StationaryYSpeed[k];
        if ((u8)p->vy >= rest)
            p->vy = (s8)rest;
        p->slope_state = kSlopeDataTables_Player[k];
    } else {
        p->vy = 0;
    }
    p->on_ground = 1;
    p->in_air = 0;
}


void PlayerSmw_tick(PlayerCore *p, u16 held, u16 pressed, const WorldQuery *world)
{
    /* Mando de 3 botones -> SNES: A agarra, corre y dispara (Y), B salta (B), C salto con giro (A).
     * Como en smw_00.c:591, el botón del giro mantenido también cuenta como salto mantenido. */
    u8 hold1 = 0, press1 = 0, press2 = 0;
    if (held & BUTTON_RIGHT) hold1 |= SNES_RIGHT;
    if (held & BUTTON_LEFT)  hold1 |= SNES_LEFT;
    if (held & BUTTON_DOWN)  hold1 |= SNES_DOWN;
    if (held & BUTTON_UP)    hold1 |= SNES_UP;
    if (held & BUTTON_A)     hold1 |= SNES_Y;
    if (held & (BUTTON_B | BUTTON_C)) hold1 |= SNES_B;
    if (pressed & BUTTON_A)  press1 |= SNES_Y;
    if (pressed & BUTTON_B)  press1 |= SNES_B;
    if (pressed & BUTTON_C)  press2 |= SNES_A;
    p->run_held = (hold1 & SNES_Y) ? 1 : 0;
    p->jump_held = (hold1 & SNES_B) ? 1 : 0;

    /* Temporizadores que el SNES descuenta una vez por cuadro (si los sprites no están parados) */
    if (p->hurt_timer)
        p->hurt_timer--;
    if (p->fire_pose_timer)
        p->fire_pose_timer--;
    if (p->pose_timer)
        p->pose_timer--;
    if (p->timer_running_takeoff)
        p->timer_running_takeoff--;

    /* UpdatePlayerSpritePosition + HandlePlayerLevelCollision */
    p->x += p->vx;
    p->y += p->vy;
    p->on_ground = 0;
    collide_level(p, world);
    touch_coins(p, world);
    if (!p->on_ground && p->on_solid_sprite && p->vy >= 0) {
        /* RunPlayerBlockCode_00EE1D -> 00EEE1(0x20): encima de un sprite sólido, como suelo plano */
        const u8 rest = kSlopeDataTables_Player_StationaryYSpeed[0x20];
        if ((u8)p->vy >= rest)
            p->vy = (s8)rest;
        p->slope_state = kSlopeDataTables_Player[0x20];
        p->on_ground = 1;
        p->in_air = 0;
    }
    if (p->on_ground) {
        p->spin_jump = 0;
    } else if (!p->in_air) {
        p->in_air = IN_AIR_FALL; /* RunPlayerBlockCode_00EE1D: sin suelo debajo */
    }

    p->turning = 0; /* PlayerState00_00CD39 */
    handle_physics(p, hold1, press1, press2);
    fire_attack(p, press1, world);
    handle_gravity(p, hold1);
    set_pose(p, hold1);
    g_smw_dbg.x = p->x; g_smw_dbg.y = p->y; g_smw_dbg.vx = p->vx; g_smw_dbg.vy = p->vy;
    g_smw_dbg.in_air = p->in_air; g_smw_dbg.pose = p->pose; g_smw_dbg.pmeter = p->pmeter;
}

/* ---- Muerte: DamagePlayer_Kill / DamagePlayer_PitFall (00f606) y PlayerState09_Death (00d0b6) ---- */
#define DEATH_POSE 0x3E

void PlayerSmw_kill(PlayerCore *p, bool pit)
{
    if (p->state == PLAYER_STATE_DEATH)
        return;
    if (!pit)
        p->vy = -112; /* DamagePlayer_Kill: salto hacia arriba; en un foso solo sigue cayendo */
    p->state = PLAYER_STATE_DEATH;
    p->spin_jump = 0;
    p->timer_end_level = 0x30; /* player_anim_timer: 0x30 pasos de 4 cuadros */
    p->pose_timer = 0;         /* aquí, el contador de cuadros (counter_global_frames & 3) */
    p->pose = DEATH_POSE;
}

/* ---- Crecer y encoger: DamagePlayer_Hurt (00f5b7) y PlayerStateXX_PowerupAnims (00d129-00d1ad) ---- */
/* kPlayerStateXX_PowerupAnims_GrowingAniImgs: pequeño, a medias ($3D) y grande ($46) */
static const u8 kGrowingPoses[12] = { 0x00, 0x3D, 0x00, 0x3D, 0x00, 0x3D, 0x46, 0x3D, 0x46, 0x3D, 0x46, 0x3D };

void PlayerSmw_hurt(PlayerCore *p)
{
    if (p->state != PLAYER_STATE_NORMAL || p->hurt_timer)
        return;
    if (!p->powerup) {
        PlayerSmw_kill(p, FALSE);
        return;
    }
    p->drop_reserve = 1;       /* DropReservedItem */
    p->powerup = 0;
    p->state = PLAYER_STATE_POWERUP;
    p->powerup_anim = 1;
    p->anim_timer = 0x2F;      /* DamagePlayer_SetHurtAnimationTimer: también para los sprites */
}

void PlayerSmw_giveMushroom(PlayerCore *p)
{
    if (p->powerup)
        return;                /* grande: solo va a la caja de reserva (items.c) */
    p->state = PLAYER_STATE_POWERUP;
    p->powerup_anim = 2;
    p->anim_timer = 47;
}

void PlayerSmw_giveFire(PlayerCore *p)
{
    p->state = PLAYER_STATE_POWERUP;
    p->powerup_anim = 4;
    p->anim_timer = 32;        /* timer_player_palette_cycle */
    p->powerup = 3;
}

void PlayerSmw_powerup_tick(PlayerCore *p)
{
    switch (p->powerup_anim) {
    case 1: /* PowerDownEntry */
        if (p->anim_timer) {
            p->pose = kGrowingPoses[p->anim_timer >> 2];
            p->anim_timer--;
        } else {
            p->hurt_timer = 127;
            p->state = PLAYER_STATE_NORMAL;
        }
        break;
    case 2: /* GrowAnimationEntry */
        if (p->anim_timer) {
            p->pose = kGrowingPoses[11 - (p->anim_timer >> 2)];
            p->anim_timer--;
        } else {
            p->powerup++;
            p->state = PLAYER_STATE_NORMAL;
        }
        break;
    default: /* GotFlower: Mario se queda quieto mientras la paleta parpadea */
        if (!p->anim_timer || !--p->anim_timer)
            p->state = PLAYER_STATE_NORMAL;
        break;
    }
    g_smw_dbg.pose = p->pose; g_smw_dbg.pad = p->anim_timer;
}

/* Devuelve TRUE cuando termina la animación y hay que volver a empezar el nivel */
bool PlayerSmw_death_tick(PlayerCore *p)
{
    p->pose = DEATH_POSE;
    if ((p->pose_timer++ & 3) == 0)
        p->timer_end_level--;
    if (!p->timer_end_level)
        return TRUE;
    if (p->timer_end_level < 0x26) {
        u8 v = (u8)p->vy;
        p->vx = 0;
        p->sub_x = 0;
        p->y += p->vy; /* UpdatePlayerSpritePosition */
        if ((v & 0x80) == 0 && v >= smwPhysMaxFallSpeed[0])
            v = smwPhysMaxFallSpeed[0];
        p->vy = (s8)(u8)(smwPhysGravity[0] + v); /* HandlePlayerPhysics_D930(0) */
        p->facing = (p->pose_timer & 4) != 0;
    }
    g_smw_dbg.y = p->y; g_smw_dbg.vy = p->vy; g_smw_dbg.pose = p->pose; g_smw_dbg.pad = p->timer_end_level;
    return FALSE;
}
