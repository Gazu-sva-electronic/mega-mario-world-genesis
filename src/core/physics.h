#ifndef PHYSICS_H
#define PHYSICS_H

#include <genesis.h>
#include "input.h"

/* ======== Fixed-point Q4.12 (16.16 would be overkill for 68000) ======== */
typedef s32 q4_t;        /* position: 4 fractional bits */
typedef s16 q4v_t;       /* velocity: 4 fractional bits */

/* ======== Player physics state (core, platform-agnostic) ======== */
typedef enum {
    PLAYER_STATE_NORMAL = 0,
    PLAYER_STATE_PIPE_ENTER_H = 1,
    PLAYER_STATE_PIPE_ENTER_V = 2,
    PLAYER_STATE_PIPE_EXIT    = 3,
    PLAYER_STATE_DEATH        = 4,
    PLAYER_STATE_CUTSCENE     = 5,
    PLAYER_STATE_YOSHI_WINGS  = 6,
    PLAYER_STATE_POWERUP      = 7,
    PLAYER_STATE_CAPE         = 8,
    PLAYER_STATE_SWIM         = 9,
    PLAYER_STATE_CLIMB        = 10,
    PLAYER_STATE_SLIDE        = 11,
    PLAYER_STATE_CARRY        = 12,
    PLAYER_STATE_DUCK         = 13,
    PLAYER_STATE_SPIN_JUMP    = 14,
} PlayerState;

typedef struct {
    /* Position / velocity (Q4.12) */
    q4_t x;
    q4_t y;
    q4v_t vx;
    q4v_t vy;
    q4v_t sub_x;      /* sub-pixel X (16-bit, matches SNES sub_xspeed) */
    q4v_t sub_y;      /* sub-pixel Y */

    /* Core state */
    PlayerState state;
    u8 powerup;           /* 0=small, 1=big, 2=cape, 3=fire, etc. */
    u8 facing;            /* 0=left, 1=right (SNES convention) */
    u8 on_ground;
    u8 in_air;            /* 0=ground, 11=jump, 12=pipe, 36=cape dive, etc. */
    u8 ducking;
    u8 carrying;
    u8 sliding;
    u8 turning;
    u8 spin_jump;
    u8 cape_flying;
    u8 cape_phase;
    u8 cape_glide_index;
    u8 cape_dive_stage;
    u8 pmeter;            /* P-meter (0-112) */
    u8 slope_state;       /* player_slope_player_is_on1 */
    u8 wall_walk_status;
    u8 can_jump_from_water;
    u8 jump_held;
    u8 run_held;
    u8 anim_frame;
    u8 pose;
    u8 pose_timer;
    
    /* Timers */
    u8 timer_turn_smoke;
    u8 timer_running_takeoff;
    u8 timer_cape_dive;
    u8 timer_end_level;
    u8 timer_pipe_warping;
    u8 timer_face_screen;
    u8 hurt_timer;        /* timer_player_hurt: invulnerable y parpadeando tras encogerse */
    u8 anim_timer;        /* player_anim_timer de las animaciones de crecer/encoger/fuego */
    u8 fire_pose_timer;   /* timer_display_player_shoot_fireball_pose */
    u8 spin_fire_timer;   /* player_spinjump_fireball_timer */
    u8 on_solid_sprite;
    u8 drop_reserve;      /* DamagePlayer llamó a DropReservedItem: lo hace main.c */   /* misc_player_on_solid_sprite: lo ponen los sprites (cuadro anterior) */
    u8 powerup_anim;      /* player_current_state 1 encoger, 2 crecer, 4 flor (en PLAYER_STATE_POWERUP) */

    /* Level flags */
    u8 underwater;
    u8 ice_level;
    s16 flag_underwater_level;  /* SNES uses int16 for this */
} PlayerCore;

/* ======== World query interface (implemented by platform layer) ======== */
typedef struct {
    /* Returns Map16 ID at pixel coordinates (0x0025 = empty) */
    u16 (*get_map16)(s16 pixel_x, s16 pixel_y);
    
    /* Level bounds */
    s16 level_width_px;
    s16 level_height_px;
    s16 start_x_px;
    s16 start_y_px;

    /* Monedas de la página 0 que toca un punto de Mario (puede ser NULL) */
    /* player: $94/$96. TRUE si tocó la barra de mitad de nivel */
    bool (*touch_point)(s16 pixel_x, s16 pixel_y, s16 player_x, s16 player_y);
    /* Golpe con la cabeza al bloque de ese punto (puede ser NULL) */
    void (*hit_block)(s16 pixel_x, s16 pixel_y, u8 powerup);
    /* SpawnPlayerFireball: FALSE si no hay hueco (puede ser NULL) */
    bool (*shoot_fireball)(s16 player_x, s16 player_y, u8 facing);
} WorldQuery;

/* ======== Public API ======== */
void Physics_init(PlayerCore *p, const WorldQuery *world);
void Physics_tick(PlayerCore *p, const InputState *input, const WorldQuery *world);
void Physics_reset_to_start(PlayerCore *p, const WorldQuery *world);

/* Movimiento normal fiel al SMW (player_smw.c) */
void PlayerSmw_tick(PlayerCore *p, u16 held, u16 pressed, const WorldQuery *world);
/* Muerte como en el SNES: pit = TRUE si cayó a un foso (sin el salto hacia arriba) */
void PlayerSmw_kill(PlayerCore *p, bool pit);
/* DamagePlayer_Hurt: grande se encoge, pequeño muere; nada si es invulnerable */
void PlayerSmw_hurt(PlayerCore *p);
/* Lo que dan los objetos (SprXXX_PowerUps_*): champiñón (crecer) y flor (fuego) */
void PlayerSmw_giveMushroom(PlayerCore *p);
void PlayerSmw_giveFire(PlayerCore *p);
/* PlayerStateXX_PowerupAnims: un cuadro de la animación (todo lo demás está parado) */
void PlayerSmw_powerup_tick(PlayerCore *p);
/* TRUE cuando acabó la animación de muerte y hay que reiniciar el nivel */
bool PlayerSmw_death_tick(PlayerCore *p);

/* ======== Helper function declarations ======== */
s16 Physics_get_pixel_x(const PlayerCore *p);
s16 Physics_get_pixel_y(const PlayerCore *p);
u8 Physics_get_slope_facing(u8 facing);
u16 Physics_get_target_speed(const PlayerCore *p, u8 state_index, u8 dir);
u16 Physics_get_accel(const PlayerCore *p, u8 state_index);
u16 Physics_get_speed_cap(u8 state_index);
bool Physics_map16_is_solid(u16 tile, s16 px, s16 py);
bool Physics_get_slope_surface(u16 tile, s16 px, s16 py, s16 *out_y, u8 *out_idx);

/* ======== Collision probe offsets (from decomp kGetPlayerLevelCollisionMap16ID_DATA) ======== */
extern const s16 kCollisionProbeX[54];
extern const s16 kCollisionProbeY[54];

/* ======== Physics tables (exact from SMW decomp) ======== */
extern const u16 kMarioAccel[124];
extern const u16 kMarioAccelIce[124];
extern const u8  kTargetSpeed[148];
extern const u16 kSpeedCap[17];
extern const s8  kPMeterInc[3];
extern const u8  kSlopeFacing[2];
extern const u8  kRunThreshold[2];
extern const u8  kYSpeedAdjust[10];
extern const u8  kGravityLimit[10];
extern const u8  kMaxFallSpeed[15];
extern const u8  kCapeFlightYLimit[7];
extern const u8  kCapeFlightPhaseTarget[5];
extern const u8  kCapeDiveStage[11];
extern const s8  kCapeSpeed[5];
extern const s8  kJumpHeightTable[16];
extern const u16 kDecelGround[30];
extern const u16 kDecelAirWater[30];
extern const u8  kSwimYSpeed[4];
extern const u8  kSwimPoses[4];
extern const u8  kClimbSpeed[4];
extern const u8  kJumpFromVineYSpeed[2];

#endif /* PHYSICS_H */