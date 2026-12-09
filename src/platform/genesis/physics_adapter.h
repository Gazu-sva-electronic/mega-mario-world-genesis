#ifndef PHYSICS_ADAPTER_H
#define PHYSICS_ADAPTER_H

#include <genesis.h>
#include "../../core/physics.h"
#include "world.h"

/* Adapter to connect PhysicsCore (platform-agnostic) to Player (Genesis SGDK) */

typedef struct {
    PlayerCore core;
    /* Genesis-specific rendering state */
    u8 sprite_indices[2];
} PhysicsAdapter;

/* Initialize adapter */
void PhysicsAdapter_init(PhysicsAdapter *adapter);

/* Update physics using Genesis input and world query */
void PhysicsAdapter_update(PhysicsAdapter *adapter, const InputState *input);

/* Get render position (screen coordinates) */
s16 PhysicsAdapter_get_screen_x(const PhysicsAdapter *adapter, u16 camera_x);
s16 PhysicsAdapter_get_screen_y(const PhysicsAdapter *adapter, u16 camera_y);

/* Get current animation pose */
u8 PhysicsAdapter_get_pose(const PhysicsAdapter *adapter);

/* Get facing direction (0=left, 1=right) */
u8 PhysicsAdapter_get_facing(const PhysicsAdapter *adapter);

/* Check if on ground */
bool PhysicsAdapter_is_on_ground(const PhysicsAdapter *adapter);

/* Get world position in pixels */
s16 PhysicsAdapter_get_world_x(const PhysicsAdapter *adapter);
s16 PhysicsAdapter_get_world_y(const PhysicsAdapter *adapter);

/* Reset to level start */
void PhysicsAdapter_reset_to_start(PhysicsAdapter *adapter);

/* World query implementation for Genesis */
u16 PhysicsAdapter_world_get_map16(s16 pixel_x, s16 pixel_y);

#endif /* PHYSICS_ADAPTER_H */