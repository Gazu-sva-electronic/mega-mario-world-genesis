#include <genesis.h>
#include "physics.h"
#include "../generated/smw105_slope_tables.h"

/* Forward declarations */
s16 Physics_get_pixel_x(const PlayerCore *p);
s16 Physics_get_pixel_y(const PlayerCore *p);
u16 Physics_get_target_speed(const PlayerCore *p, u8 state_index, u8 dir);
u16 Physics_get_accel(const PlayerCore *p, u8 state_index);
u16 Physics_get_speed_cap(u8 state_index);
bool Physics_map16_is_solid(u16 tile, s16 px, s16 py);
bool Physics_get_slope_surface(u16 tile, s16 px, s16 py, s16 *out_y, u8 *out_idx);

/* Collision result structure */
typedef struct {
    bool hit;
    u16 tile;
    s16 surface_y;
    u8 slope_idx;
    u8 probe_idx;
    bool is_slope;
    bool is_redirect;
} CollisionHit;

const u16 kDecelGround[30] = {0xff00,0x0100,0xff00,0x0100,0xff00,0x0100,0xfe80,0x00c0,0xff40,0x0180,0xfe00,0x0040,0xffc0,0x0200,0xfe00,0x0040,0xfe00,0x0040,0xffc0,0x0200,0xffc0,0x0200,0xfc00,0xff00,0x0100,0x0400,0xff00,0x0100,0xff00,0x0100};
const u16 kDecelAirWater[30] = {0xffe0,0x0020,0xffe0,0x0020,0xffe0,0x0020,0xffc0,0x0020,0xffe0,0x0040,0xff80,0x0020,0xffe0,0x0080,0xff80,0x0020,0xff80,0x0020,0xffe0,0x0080,0xffe0,0x0080,0xfe00,0xff80,0x0080,0x0200,0xff00,0x0100,0xff00,0x0100};
const u8 kTargetSpeed[148] = {0xec,0x14,0xdc,0x24,0xdc,0x24,0xd0,0x30,0xec,0x14,0xdc,0x24,0xdc,0x24,0xd0,0x30,0xec,0x14,0xdc,0x24,0xdc,0x24,0xd0,0x30,0xe8,0x12,0xdc,0x20,0xdc,0x20,0xd0,0x2c,0xee,0x18,0xe0,0x24,0xe0,0x24,0xd4,0x30,0xdc,0x10,0xdc,0x1c,0xdc,0x1c,0xd0,0x28,0xf0,0x24,0xe4,0x24,0xe4,0x24,0xd8,0x30,0xdc,0x10,0xdc,0x1c,0xdc,0x1c,0xd0,0x28,0xdc,0x10,0xdc,0x1c,0xdc,0x1c,0xd0,0x28,0xf0,0x24,0xe4,0x24,0xe4,0x24,0xd8,0x30,0xf0,0x24,0xe4,0x24,0xe4,0x24,0xd8,0x30,0xdc,0xf0,0xdc,0xf8,0xdc,0xf8,0xd0,0xfc,0x10,0x24,0x08,0x24,0x08,0x24,0x04,0x30,0xd0,0x08,0xd0,0x08,0xd0,0x08,0xd0,0x08,0xf8,0x30,0xf8,0x30,0xf8,0x30,0xf8,0x08,0xf0,0x10,0xf4,0x04,0xe8,0x08,0xf0,0x10,0xe0,0x20,0xec,0x0c,0xd8,0x18,0xd8,0x28,0xd4,0x2c,0xd0,0x30,0xd0,0xd0,0x30,0x30,0xe0,0x20};
const u16 kMarioAccelIce[124] = {0xff80,0xfe80,0x0080,0x0180,0xff80,0xfe80,0x0080,0x0180,0xff80,0xfe80,0x0080,0x0180,0xfe80,0xfe80,0x0080,0x0140,0xff80,0xfec0,0x0180,0x0180,0xfe80,0xfe80,0x0080,0x0100,0xff80,0xff00,0x0180,0x0180,0xfe80,0xfe80,0x0080,0x0100,0xfe80,0xfe80,0x0080,0x0100,0xff80,0xff00,0x0180,0x0180,0xff80,0xff00,0x0180,0x0180,0xfc00,0xfc00,0xfe00,0xfd00,0x0300,0x0300,0x0400,0x0400,0xfc00,0xfc00,0x0080,0x0080,0xff80,0xff80,0x0400,0x0400,0xff80,0x0080,0xff00,0x0100,0xfe80,0x0180,0xfe80,0xfe80,0x0180,0x0180,0xfe80,0x0280,0xffc0,0xfd80,0x0040,0x0280,0xffc0,0xfd80,0x0040,0x0280,0xffc0,0xfd80,0x0040,0x0280,0xff80,0xfd40,0x0040,0x0240,0xffc0,0xfdc0,0x0080,0x02c0,0xfd00,0xfd00,0x0040,0x0200,0xffc0,0xfe00,0x0300,0x0300,0xfd00,0xfd00,0x0040,0x0200,0xfd00,0xfd00,0x0040,0x0200,0xffc0,0xfe00,0x0300,0x0300,0xffc0,0xfe00,0x0300,0x0300,0xfd00,0xfd00,0xfd00,0xfd00,0x0300,0x0300,0x0300,0x0300};
const u16 kMarioAccel[124] = {0xfe80,0xfe80,0x0180,0x0180,0xfe80,0xfe80,0x0180,0x0180,0xfe80,0xfe80,0x0180,0x0180,0xfe80,0xfe80,0x0140,0x0140,0xfec0,0xfec0,0x0180,0x0180,0xfe80,0xfe80,0x0100,0x0100,0xff00,0xff00,0x0180,0x0180,0xfe80,0xfe80,0x0100,0x0100,0xfe80,0xfe80,0x0100,0x0100,0xff00,0xff00,0x0180,0x0180,0xff00,0xff00,0x0180,0x0180,0xfc00,0xfc00,0xfd00,0xfd00,0x0300,0x0300,0x0400,0x0400,0xfc00,0xfc00,0x0600,0x0600,0xfa00,0xfa00,0x0400,0x0400,0xff80,0x0080,0xff00,0x0100,0xfe80,0x0180,0xfe80,0xfe80,0x0180,0x0180,0xfe80,0x0280,0xfd80,0xfb00,0x0280,0x0500,0xfd80,0xfb00,0x0280,0x0500,0xfd80,0xfb00,0x0280,0x0500,0xfd40,0xfa80,0x0240,0x0480,0xfdc0,0xfb80,0x02c0,0x0580,0xfd00,0xfa00,0x0200,0x0400,0xfe00,0xfc00,0x0300,0x0600,0xfd00,0xfa00,0x0200,0x0400,0xfd00,0xfa00,0x0200,0x0400,0xfe00,0xfc00,0x0300,0x0600,0xfe00,0xfc00,0x0300,0x0600,0xfd00,0xfa00,0xfd00,0xfa00,0x0300,0x0600,0x0300,0x0600};
const u16 kSpeedCap[17] = {0x0000,0x0000,0x0000,0x0000,0x0000,0xf000,0x1000,0x0000,0x0000,0x0000,0x0000,0xe000,0x2000,0x0000,0x0000,0xf000,0xf800};
const s8 kPMeterInc[3] = {-1, -1, 2};
const u8 kSlopeFacing[2] = {0x68, 0x70};
const u8 kRunThreshold[2] = {0x1c, 0x0c};
const u8 kYSpeedAdjust[10] = {0x06,0x03,0x04,0x10,0xf4,0x01,0x03,0x04,0x05,0x06};
const u8 kGravityLimit[10] = {0x40,0x40,0x20,0x40,0x40,0x40,0x40,0x40,0x40,0x40};
const u8 kMaxFallSpeed[15] = {0x10,0xc8,0xe0,0x02,0x03,0x03,0x04,0x03,0x02,0x00,0x01,0x00,0x00,0x00,0x00};
const u8 kCapeFlightYLimit[7] = {0x01,0x10,0x30,0x30,0x38,0x38,0x40};
const u8 kCapeFlightPhaseTarget[5] = {0x01,0x06,0x03,0x01,0x00};
const u8 kCapeDiveStage[11] = {0x00,0x00,0x00,0xf8,0xf8,0xf8,0xf4,0xf0,0xc8,0x02,0x01};
const s8 kCapeSpeed[5] = {-1, 1, 1, -1, -1};
const s8 kJumpHeightTable[16] = {-0x50,-0x4a,-0x52,-0x4c,-0x55,-0x4e,-0x57,-0x50,-0x5a,-0x52,-0x5c,-0x55,-0x5f,-0x57,-0x61,-0x5a};
const u8 kSwimYSpeed[4] = {0xe8,0xf8,0xd0,0xd0};
const u8 kSwimPoses[4] = {0x16,0x1a,0x1a,0x18};
const u8 kClimbSpeed[4] = {0x10,0x08,0xf0,0xf8};
const u8 kJumpFromVineYSpeed[2] = {0xb0,0xf0};
const s16 kCollisionProbeX[54] = {0x0008,0x000E,0x000E,0x0008,0x0005,0x000B,0x0008,0x0002,0x0002,0x0008,0x000B,0x0005,0x0008,0x000E,0x000E,0x0008,0x0005,0x000B,0x0008,0x0002,0x0002,0x0008,0x000B,0x0005,0x0008,0x000E,0x000E,0x0008,0x0005,0x000B,0x0008,0x0002,0x0002,0x0008,0x000B,0x0005,0x0008,0x000E,0x000E,0x0008,0x0005,0x000B,0x0008,0x0002,0x0002,0x0008,0x000B,0x0005,0x0010,0x0020,0x0007,0x0000,0xFFF0,0x0008};
const s16 kCollisionProbeY[54] = {0x0018,0x001A,0x0016,0x0010,0x0020,0x0020,0x0018,0x001A,0x0016,0x0010,0x0020,0x0020,0x0012,0x001A,0x000F,0x0008,0x0020,0x0020,0x0012,0x001A,0x000F,0x0008,0x0020,0x0020,0x001D,0x0028,0x0019,0x0013,0x0030,0x0030,0x001D,0x0028,0x0019,0x0013,0x0030,0x0030,0x001A,0x0028,0x0016,0x0010,0x0030,0x0030,0x001A,0x0028,0x0016,0x0010,0x0030,0x0030,0x0018,0x0018,0x0018,0x0018,0x0018,0x0018};

/* Ceiling probes (upper body/head) - negative Y offsets for ceiling detection */
/* Based on SMW decomp: uses upper-body probes (indices 12-15, 39-42) with negated Y for head collision */
const s16 kCeilingProbeX[8] = {0x0008,0x000E,0x000E,0x0008,  0x0008,0x000E,0x000E,0x0008};
const s16 kCeilingProbeY[8] = {0xFFF8,0xFFF0,0xFFF0,0xFFF8,  0xFFF8,0xFFF0,0xFFF0,0xFFF8};  /* -8, -16, -16, -8 (head/shoulder level) */

const u8 * const kSlopeSteepness = kSlopeSteepness_e55e;
const u8 * const kShapeOfSlope = kSlopeDataTables_ShapeOfSlope;
const u8 * const kSlopePlayer = kSlopeDataTables_Player;
const u8 * const kSlopePlayerStationaryY = kSlopeDataTables_Player_StationaryYSpeed;
const u8 * const kSlopePlayerTowardsPeakY = kSlopeDataTables_Player_TowardsPeakYSpeed;
const u8 * const kSlopePlayerSnapDist = kSlopeDataTables_Player_SnapToSlopeDistance;
const u8 * const kSlopeType = kSlopeDataTables_SlopeType;
/* ============================================================================
 * HELPER FUNCTIONS
 * ============================================================================ */

s16 Physics_get_pixel_x(const PlayerCore *p) { return (s16)(p->x >> 4); }
s16 Physics_get_pixel_y(const PlayerCore *p) { return (s16)(p->y >> 4); }
u16 Physics_get_target_speed(const PlayerCore *p, u8 state_index, u8 dir) { return kTargetSpeed[state_index * 2 + (dir & 1)]; }
u16 Physics_get_accel(const PlayerCore *p, u8 state_index) { if (p->ice_level && p->on_ground) return kMarioAccelIce[state_index]; return kMarioAccel[state_index]; }
u16 Physics_get_speed_cap(u8 state_index) { return kSpeedCap[state_index & 0x0F]; }
u8 Physics_get_slope_facing(u8 facing) { return kSlopeFacing[facing & 1]; }
bool Physics_map16_is_solid(u16 tile, s16 px, s16 py) { u8 lo = (u8)tile; if (tile == 0x0025) return false; if (tile == 0x0100) return true; if (lo >= 0x11 && lo < 0x6E) return true; if ((tile >> 8) && lo >= 0xD8 && lo < 0xFA) return false; if ((tile >> 8) && lo >= 0x6E && lo < 0xD8) return true; return false; }
bool Physics_get_slope_surface(u16 tile, s16 px, s16 py, s16 *out_y, u8 *out_idx) { u8 lo = (u8)tile; if ((tile >> 8) && lo >= 0xD8 && lo < 0xFA) return false; if (!(tile >> 8) || lo < 0x6E || lo >= 0xD8) return false; u8 k = kSlopeSteepness_e55e[lo - 0x6E]; u8 shape = kSlopeDataTables_ShapeOfSlope[(k << 4) | ((u16)px & 0x0F)]; if (shape >= 16) return false; *out_y = (s16)((py & 0xFFF0) + shape); *out_idx = k; return true; }
static bool Physics_is_slope_tile(u16 tile) { u8 lo = (u8)tile; return (tile >> 8) && lo >= 0x6E && lo < 0xD8; }
static bool Physics_is_redirect_tile(u16 tile) { u8 lo = (u8)tile; return (tile >> 8) && lo >= 0xD8 && lo < 0xFA; }

/* ============================================================================
 * COMPLETE COLLISION SYSTEM
 * ============================================================================ */

static bool Physics_collide_horizontal(PlayerCore *p, const WorldQuery *world, CollisionHit *hit) {
    s16 px = Physics_get_pixel_x(p);
    s16 py = Physics_get_pixel_y(p);
    q4v_t vx = p->vx;
    hit->hit = false; hit->tile = 0; hit->surface_y = 0; hit->slope_idx = 0; hit->probe_idx = 0xFF; hit->is_slope = false; hit->is_redirect = false;
    bool wall_run_detected = false;
    if (vx == 0) return false;
    bool moving_right = vx > 0;
    int start_probe, end_probe, probe_dir;
    if (moving_right) { start_probe = 0; end_probe = 27; probe_dir = 1; } else { start_probe = 27; end_probe = 53; probe_dir = 1; }
    for (int i = start_probe; i != end_probe + probe_dir; i += probe_dir) {
        /* Skip foot-level probes (Y > 8) for horizontal collision - only use upper body */
        if (kCollisionProbeY[i] > 8) continue;
        s16 probe_x = px + kCollisionProbeX[i];
        s16 probe_y = py + kCollisionProbeY[i];
        u16 tile = world->get_map16(probe_x, probe_y);
        if (Physics_map16_is_solid(tile, probe_x, probe_y)) {
            hit->hit = true; hit->tile = tile; hit->probe_idx = i;
            /* Wall run detection: hitting solid wall while falling */
            if (!p->on_ground && p->vy > 0 && !Physics_is_slope_tile(tile) && !Physics_is_redirect_tile(tile)) {
                wall_run_detected = true;
            }
            if (Physics_is_slope_tile(tile)) {
                s16 surface_y; u8 slope_idx;
                if (Physics_get_slope_surface(tile, probe_x, probe_y, &surface_y, &slope_idx)) {
                    hit->is_slope = true; hit->surface_y = surface_y; hit->slope_idx = slope_idx;
                }
            } else if (Physics_is_redirect_tile(tile)) {
                hit->is_redirect = true;
            }
            return wall_run_detected;
        }
    }
    return false;
}

static void Physics_collide_vertical(PlayerCore *p, const WorldQuery *world, CollisionHit *hit) {
    s16 px = Physics_get_pixel_x(p);
    s16 py = Physics_get_pixel_y(p);
    q4v_t vy = p->vy;
    hit->hit = false; hit->tile = 0; hit->surface_y = 0; hit->slope_idx = 0; hit->probe_idx = 0xFF; hit->is_slope = false; hit->is_redirect = false;
    if (vy == 0) return;
    bool moving_down = vy > 0;
    
    if (moving_down) {
        /* Downward collision: use standard foot/body probes (indices 0-53) */
        int start_probe = 0, end_probe = 53, probe_dir = 1;
        for (int i = start_probe; i != end_probe + probe_dir; i += probe_dir) {
            s16 probe_x = px + kCollisionProbeX[i];
            s16 probe_y = py + kCollisionProbeY[i];
            u16 tile = world->get_map16(probe_x, probe_y);
            if (Physics_map16_is_solid(tile, probe_x, probe_y)) {
                hit->hit = true; hit->tile = tile; hit->probe_idx = i;
                if (Physics_is_slope_tile(tile)) {
                    s16 surface_y; u8 slope_idx;
                    if (Physics_get_slope_surface(tile, probe_x, probe_y, &surface_y, &slope_idx)) {
                        hit->is_slope = true; hit->surface_y = surface_y; hit->slope_idx = slope_idx;
                    }
                } else if (Physics_is_redirect_tile(tile)) {
                    hit->is_redirect = true;
                } else {
                    /* Regular solid tile - surface is at tile top (16-pixel aligned) */
                    hit->surface_y = (s16)(probe_y & ~0xF);
                }
                return;
            }
        }
    } else {
        /* Upward collision (ceiling detection): use ceiling probes at head/shoulder level */
        /* SMW decomp: checks 8 ceiling probes at head/shoulder level (negative Y offsets) */
        for (int i = 0; i < 8; i++) {
            s16 probe_x = px + kCeilingProbeX[i];
            s16 probe_y = py + kCeilingProbeY[i];  /* Negative Y offsets (above center) */
            u16 tile = world->get_map16(probe_x, probe_y);
            if (Physics_map16_is_solid(tile, probe_x, probe_y)) {
                hit->hit = true; hit->tile = tile; hit->probe_idx = i;
                hit->is_slope = false; hit->is_redirect = false;
                /* Ceiling surface is at tile bottom (tile top + 16) */
                hit->surface_y = (s16)((probe_y & ~0xF) + 16);
                return;
            }
        }
    }
}

static bool Physics_check_wall_run(PlayerCore *p, const WorldQuery *world) {
    s16 px = Physics_get_pixel_x(p);
    s16 py = Physics_get_pixel_y(p);
    if (!p->on_ground && p->vy > 0) {
        for (int i = 0; i < 54; i++) {
            s16 probe_x = px + kCollisionProbeX[i];
            s16 probe_y = py + kCollisionProbeY[i];
            u16 tile = world->get_map16(probe_x, probe_y);
            if (Physics_map16_is_solid(tile, probe_x, probe_y) && !Physics_is_slope_tile(tile)) return true;
        }
    }
    return false;
}

static bool Physics_check_cape_dive(PlayerCore *p, const WorldQuery *world) {
    if (p->cape_flying && p->cape_dive_stage > 0 && p->vy > 0) {
        s16 px = Physics_get_pixel_x(p);
        s16 py = Physics_get_pixel_y(p);
        u16 tile = world->get_map16(px + 8, py + 32);
        return Physics_map16_is_solid(tile, px + 8, py + 32);
    }
    return false;
}

void Physics_collide(PlayerCore *p, const WorldQuery *world) {
    CollisionHit h_hit, v_hit;
    bool wall_run = Physics_collide_horizontal(p, world, &h_hit);
    if (h_hit.hit) {
        if (h_hit.is_slope) {
            if (p->vx > 0) p->x = ((q4_t)(h_hit.surface_y - 16)) << 4; else p->x = ((q4_t)(h_hit.surface_y + 1)) << 4;
            p->vx = 0; p->turning = 0;
        } else if (h_hit.is_redirect) {
            p->vx = 0;
        } else {
            p->vx = 0;
        }
    }
    Physics_collide_vertical(p, world, &v_hit);
    if (v_hit.hit) {
        if (v_hit.is_slope) {
            p->y = ((q4_t)v_hit.surface_y) << 4;
            p->vy = 0; p->on_ground = 1; p->in_air = 0;
            u8 slope_dir = (v_hit.slope_idx & 1) ? 1 : 0;
            if ((p->vx > 0 && slope_dir) || (p->vx < 0 && !slope_dir)) {
                s16 adj = kSlopePlayerTowardsPeakY[v_hit.slope_idx];
                if (adj != 0) p->vy = adj;
            } else {
                s16 adj = kSlopePlayerStationaryY[v_hit.slope_idx];
                if (adj != 0) p->vy = adj;
            }
            p->slope_state = v_hit.slope_idx + 1;
        } else if (v_hit.is_redirect) {
            p->vy = 0; p->y &= ~0xF;
        } else {
            /* Determine if this was a ceiling hit (upward) or floor hit (downward) */
            /* Ceiling hits have surface_y at tile bottom (tile top + 16), floor hits at tile top */
            /* We can check: if the hit came from upward movement, it's a ceiling hit */
            bool was_moving_up = (p->vy < 0);
            if (was_moving_up) {
                /* Ceiling hit: zero vertical velocity, position just below ceiling */
                /* surface_y is ceiling bottom (tile top + 16), player center should be at surface_y - 16 */
                p->y = ((q4_t)(v_hit.surface_y - 16)) << 4;
                p->vy = 0;
                /* Do NOT set on_ground for ceiling hits */
            } else {
                /* Floor hit: standard floor collision */
                /* Subtract 1 sub-pixel (1/16 px) to prevent horizontal probes from hitting floor block */
                p->y = ((q4_t)(v_hit.surface_y - 16 - 1)) << 4;
                p->vy = 0; p->on_ground = 1; p->in_air = 0;
                /* If player was cape diving, end the dive on ground contact */
                if (p->state == PLAYER_STATE_CAPE && p->cape_flying && p->cape_dive_stage > 0) {
                    p->cape_dive_stage = 0;
                }
            }
        }
    }
    /* Wall run status from horizontal collision detection */
    p->wall_walk_status = wall_run ? 1 : 0;
    if (Physics_check_cape_dive(p, world)) { p->cape_dive_stage = 0; p->vy = 0; p->on_ground = 1; p->in_air = 0; }
}

/* ============================================================================
 * PUBLIC API
 * ============================================================================ */

void Physics_init(PlayerCore *p, const WorldQuery *world) {
    p->x = ((q4_t)world->start_x_px) << 4;
    /* SMW player Y ($94) is TOP of hitbox. Physics uses center Y.
     * Small Mario = 32px tall → center = top + 16 = 368.
     * Ground at Map16 row 24 = pixel 384 (tile top).
     * Mario bottom = center + 16. For ground contact: center + 16 = 384 → center = 368.
     * 
     * Start at CORRECT ground position (center=368) so first frame shows on ground.
     * vy=0, collision will confirm on_ground immediately. */
    p->y = ((q4_t)(world->start_y_px + 16)) << 4;  /* 368 << 4 = center at pixel 368 */
    p->vx = 0; p->vy = 0; p->sub_x = 0; p->sub_y = 0;
    p->state = PLAYER_STATE_NORMAL; p->powerup = 0; p->facing = 1;
    p->on_ground = 1; p->in_air = 0; p->ducking = 0; p->carrying = 0;
    p->sliding = 0; p->turning = 0; p->spin_jump = 0; p->cape_flying = 0;
    p->cape_phase = 0; p->cape_glide_index = 0; p->cape_dive_stage = 0;
    p->pmeter = 0; p->slope_state = 0; p->wall_walk_status = 0;
    p->can_jump_from_water = 0; p->jump_held = 0; p->run_held = 0;
    p->anim_frame = 0; p->pose = 0; p->pose_timer = 0;
    p->timer_turn_smoke = 0; p->timer_running_takeoff = 0; p->timer_cape_dive = 0;
    p->timer_end_level = 0; p->timer_pipe_warping = 0; p->timer_face_screen = 0;
    p->hurt_timer = 0; p->anim_timer = 0; p->powerup_anim = 0;
    p->fire_pose_timer = 0; p->spin_fire_timer = 0; p->on_solid_sprite = 0; p->drop_reserve = 0;
#ifdef SMW_TEST_POWERUP /* solo para pruebas: make "EXTRA_FLAGS=-DSMW_TEST_POWERUP=1" (1 grande, 3 fuego) */
    p->powerup = SMW_TEST_POWERUP;
#endif
    p->underwater = 0; p->ice_level = 0; p->flag_underwater_level = 0;
}

void Physics_reset_to_start(PlayerCore *p, const WorldQuery *world) { Physics_init(p, world); }

/* ============================================================================
 * STATE MACHINE HELPER FUNCTIONS
 * ============================================================================ */

static void Physics_state_swim(PlayerCore *p, const InputState *input, const WorldQuery *world, u16 hold1, u16 press1) {
    if (hold1 & (BUTTON_C | BUTTON_B)) {
        p->vy = kSwimYSpeed[p->anim_frame & 3];
        p->pose = kSwimPoses[p->anim_frame & 3];
        p->anim_frame++;
    } else {
        if (p->vy > -0x100) p->vy -= 0x10;
        p->pose = 0x18;
    }
    p->vx = 0;
    p->underwater = 1;
}

static void Physics_state_climb(PlayerCore *p, const InputState *input, const WorldQuery *world, u16 hold1, u16 press1) {
    if (hold1 & BUTTON_UP) {
        p->vy = -kClimbSpeed[0];
        p->pose = 0x12;
    } else if (hold1 & BUTTON_DOWN) {
        p->vy = kClimbSpeed[1];
        p->pose = 0x13;
    } else {
        p->vy = 0;
        p->pose = 0x11;
    }
    if (press1 & (BUTTON_C | BUTTON_A)) {
        p->state = PLAYER_STATE_NORMAL;
        p->vy = (s8)kJumpFromVineYSpeed[p->facing];
        p->in_air = 11;
        p->on_ground = 0;
    }
    p->vx = 0;
    p->underwater = 0;
}

static void Physics_state_slide(PlayerCore *p, const InputState *input, const WorldQuery *world, u16 hold1, u16 press1) {
    /* kDecelGround contains signed values (alternating sign for direction), take magnitude */
    s16 decel_signed = (s16)kDecelGround[0];
    u16 decel = (decel_signed < 0) ? -decel_signed : decel_signed;
    decel >>= 2;
    if (p->vx > 0) p->vx = (p->vx > decel) ? p->vx - decel : 0;
    else if (p->vx < 0) p->vx = (p->vx < -decel) ? p->vx + decel : 0;
    p->ducking = 1;
    p->pose = 0x0E;
    p->underwater = 0;
}

static void Physics_state_duck(PlayerCore *p, const InputState *input, const WorldQuery *world, u16 hold1, u16 press1) {
    p->vx = 0;
    p->ducking = 1;
    p->pose = 0x0F;
    if (!(hold1 & BUTTON_DOWN)) {
        p->state = PLAYER_STATE_NORMAL;
        p->ducking = 0;
    }
    p->underwater = 0;
}

static void Physics_state_carry(PlayerCore *p, const InputState *input, const WorldQuery *world, u16 hold1, u16 press1) {
    u8 state_index = 0;
    if (hold1 & (1 << 0)) { p->facing = 1; if (p->vx < 0) p->turning = 13; s16 accel = (s16)Physics_get_accel(p, state_index); if (p->vx < Physics_get_target_speed(p, state_index, 1)) p->vx += accel; }
    else if (hold1 & (1 << 1)) { p->facing = 0; if (p->vx > 0) p->turning = 13; s16 accel = (s16)Physics_get_accel(p, state_index); if (p->vx > -Physics_get_target_speed(p, state_index, 0)) p->vx -= accel; }
    else { if (p->on_ground) { u16 decel = kDecelGround[state_index]; if (p->vx > 0) p->vx = (p->vx > decel) ? p->vx - decel : 0; else if (p->vx < 0) p->vx = (p->vx < -decel) ? p->vx + decel : 0; } else { u16 decel = kDecelAirWater[state_index]; if (p->vx > 0) p->vx = (p->vx > decel) ? p->vx - decel : 0; else if (p->vx < 0) p->vx = (p->vx < -decel) ? p->vx + decel : 0; } }
    u16 cap = Physics_get_speed_cap(state_index); if (p->vx > cap) p->vx = cap; if (p->vx < -cap) p->vx = -cap;
    if (press1 & BUTTON_B) { p->carrying = 0; p->state = PLAYER_STATE_NORMAL; }
    p->pose = (p->vx == 0) ? 0x10 : 0x11;
    p->underwater = 0;
}

static void Physics_state_spin_jump(PlayerCore *p, const InputState *input, const WorldQuery *world, u16 hold1, u16 press1) {
    u8 grav_limit = kGravityLimit[1];
    if (p->vy < grav_limit) p->vy += 2; else p->vy += 4;
    if (p->vy > 0x30) p->vy = 0x30;
    p->spin_jump = 1; p->pose = 0x14; p->underwater = 0;
}

static void Physics_state_pipe_enter_h(PlayerCore *p, const InputState *input, const WorldQuery *world, u16 hold1, u16 press1) {
    p->vx = (p->facing) ? 0x100 : -0x100; p->vy = 0;
    p->on_ground = 1; p->in_air = 12; p->timer_pipe_warping++;
    if (p->timer_pipe_warping > 30) { p->state = PLAYER_STATE_PIPE_EXIT; p->timer_pipe_warping = 0; }
}

static void Physics_state_pipe_enter_v(PlayerCore *p, const InputState *input, const WorldQuery *world, u16 hold1, u16 press1) {
    p->vx = 0; p->vy = 0x200; p->on_ground = 0; p->in_air = 12; p->timer_pipe_warping++;
    if (p->timer_pipe_warping > 20) { p->state = PLAYER_STATE_PIPE_EXIT; p->timer_pipe_warping = 0; }
}

static void Physics_state_pipe_exit(PlayerCore *p, const InputState *input, const WorldQuery *world, u16 hold1, u16 press1) {
    p->vx = (p->facing) ? 0x180 : -0x180; p->vy = -0x100; p->timer_pipe_warping++;
    if (p->timer_pipe_warping > 15) { p->state = PLAYER_STATE_NORMAL; p->timer_pipe_warping = 0; p->in_air = 11; }
}


static void Physics_state_cutscene(PlayerCore *p, const InputState *input, const WorldQuery *world, u16 hold1, u16 press1) {
    p->vx = 0; p->vy = 0; /* Frozen, external controls pose */
}

static void Physics_state_yoshi_wings(PlayerCore *p, const InputState *input, const WorldQuery *world, u16 hold1, u16 press1) {
    if (hold1 & BUTTON_C) { p->vy = -0x40; p->cape_flying = 1; p->cape_phase = 2; }
    else { p->vy += 4; }
    p->pose = 0x18; p->underwater = 0;
}

/* ============================================================================
 * MAIN PHYSICS TICK WITH STATE MACHINE
 * ============================================================================ */

void Physics_tick(PlayerCore *p, const InputState *input, const WorldQuery *world) {
    u16 hold1 = 0, press1 = 0;
    if (input->held & BUTTON_RIGHT) hold1 |= (1 << 0);
    if (input->held & BUTTON_LEFT)  hold1 |= (1 << 1);
    if (input->held & BUTTON_DOWN)  hold1 |= (1 << 2);
    if (input->held & BUTTON_UP)    hold1 |= (1 << 3);
    if (input->held & BUTTON_B)     hold1 |= (1 << 4);
    if (input->held & BUTTON_C)     hold1 |= (1 << 5);
    if (input->held & BUTTON_A)     hold1 |= (1 << 6);
    if (input->held & BUTTON_START) hold1 |= (1 << 7);
    if (input->pressed & BUTTON_RIGHT) press1 |= (1 << 0);
    if (input->pressed & BUTTON_LEFT)  press1 |= (1 << 1);
    if (input->pressed & BUTTON_DOWN)  press1 |= (1 << 2);
    if (input->pressed & BUTTON_UP)    press1 |= (1 << 3);
    if (input->pressed & BUTTON_B)     press1 |= (1 << 4);
    if (input->pressed & BUTTON_C)     press1 |= (1 << 5);
    if (input->pressed & BUTTON_A)     press1 |= (1 << 6);
    if (input->pressed & BUTTON_START) press1 |= (1 << 7);
    p->run_held = (hold1 & (1 << 4)) ? 1 : 0;
    p->jump_held = (hold1 & (1 << 5)) ? 1 : 0;

    switch (p->state) {
        case PLAYER_STATE_NORMAL: PlayerSmw_tick(p, input->held, input->pressed, world); break;
        case PLAYER_STATE_SWIM: Physics_state_swim(p, input, world, hold1, press1); break;
        case PLAYER_STATE_CLIMB: Physics_state_climb(p, input, world, hold1, press1); break;
        case PLAYER_STATE_SLIDE: Physics_state_slide(p, input, world, hold1, press1); break;
        case PLAYER_STATE_DUCK: Physics_state_duck(p, input, world, hold1, press1); break;
        case PLAYER_STATE_CARRY: Physics_state_carry(p, input, world, hold1, press1); break;
        case PLAYER_STATE_SPIN_JUMP: Physics_state_spin_jump(p, input, world, hold1, press1); break;
        case PLAYER_STATE_PIPE_ENTER_H: Physics_state_pipe_enter_h(p, input, world, hold1, press1); break;
        case PLAYER_STATE_PIPE_ENTER_V: Physics_state_pipe_enter_v(p, input, world, hold1, press1); break;
        case PLAYER_STATE_PIPE_EXIT: Physics_state_pipe_exit(p, input, world, hold1, press1); break;
        case PLAYER_STATE_DEATH: if (p->timer_end_level) PlayerSmw_death_tick(p); break; /* en 0: reiniciar (main.c) */
        case PLAYER_STATE_POWERUP: PlayerSmw_powerup_tick(p); break;
        case PLAYER_STATE_CUTSCENE: Physics_state_cutscene(p, input, world, hold1, press1); break;
        case PLAYER_STATE_YOSHI_WINGS: Physics_state_yoshi_wings(p, input, world, hold1, press1); break;
        case PLAYER_STATE_CAPE: {
            /* Cape flight and dive handling */
            if (p->cape_flying) {
                if (p->cape_dive_stage > 0) {
                    /* Cape dive: check for ground collision to end dive */
                    if (p->on_ground) {
                        p->cape_dive_stage = 0;
                        p->vy = 0;
                    } else {
                        /* Apply dive gravity/speed based on stage */
                        p->vy += 6;  /* Dive gravity */
                        u8 max_fall = kMaxFallSpeed[0]; if (p->vy > max_fall) p->vy = max_fall;
                    }
                } else if (hold1 & (1 << 6)) {
                    /* Cape flight: hold action button (A) to glide */
                    u8 grav_limit = kGravityLimit[p->jump_held ? 0 : 1];
                    if (p->vy < grav_limit) p->vy += 3; else p->vy += 6;
                    u8 max_fall = kMaxFallSpeed[0]; if (p->vy > max_fall) p->vy = max_fall;
                }
            }
            break;
        }
        default: p->state = PLAYER_STATE_NORMAL; break;
    }

    /* Crecer, encoger y coger la flor congelan a Mario donde está (PlayerStateXX_PowerupAnims) */
    if (p->state != PLAYER_STATE_DEATH && p->state != PLAYER_STATE_CUTSCENE && p->state != PLAYER_STATE_NORMAL &&
        p->state != PLAYER_STATE_POWERUP) {
        if (p->vx != 0) p->x += p->vx;
        if (p->vy != 0) p->y += p->vy;
        Physics_collide(p, world);
    }

    s16 py = Physics_get_pixel_y(p);
    if (py > world->level_height_px)
        PlayerSmw_kill(p, TRUE); /* cayó a un foso */

    if (0) { /* NORMAL: la pose la pone PlayerSmw_tick */
        /* Look-up pose: hold UP while standing still on ground */
        if (p->on_ground && p->vx == 0 && (hold1 & (1 << 3))) {
            p->pose = 4;
        } else if (p->on_ground) {
            if (p->vx == 0) p->pose = 0;
            else if (p->vx < 0x200 && p->vx > -0x200) p->pose = 1;
            else p->pose = 2;
        } else {
            p->pose = 3;
        }
    }
}
