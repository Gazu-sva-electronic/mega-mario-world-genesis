#include "physics_adapter.h"
#include "world.h"
#include "items.h"
#include "smw_level_105.h"

/* Static world query instance - using REAL Level 105 world */
static WorldQuery s_world_query = {
    .get_map16 = World_getMap16AtPixel,
    .level_width_px = WORLD_WIDTH_TILES * WORLD_TILE_SIZE,   /* 640 * 8 = 5120 */
    .level_height_px = WORLD_HEIGHT_TILES * WORLD_TILE_SIZE, /* 54 * 8 = 432 */
#ifdef SMW_TEST_START_X /* solo para pruebas: make EXTRA_FLAGS=-DSMW_TEST_START_X=1850 */
    .start_x_px = SMW_TEST_START_X,
#else
    .start_x_px = SMW_LEVEL_START_X,   /* 16 */
#endif
#ifdef SMW_TEST_START_Y
    .start_y_px = SMW_TEST_START_Y,
#else
    .start_y_px = SMW_LEVEL_START_Y,   /* 352 */
#endif
    .touch_point = World_touchPoint,
    .hit_block = World_hitBlock,
    .shoot_fireball = Items_shootFireball,
};

void PhysicsAdapter_init(PhysicsAdapter *adapter) {
    /* desde el principio o desde el punto de control (en las pruebas con SMW_TEST_START_X, el
     * punto de control tiene preferencia sobre el de la prueba) */
#ifdef SMW_TEST_START_X
    if (World_getStartX() != SMW_LEVEL_START_X)
#endif
    {
        s_world_query.start_x_px = World_getStartX();
        s_world_query.start_y_px = World_getStartY();
    }
    Physics_init(&adapter->core, &s_world_query);
    adapter->sprite_indices[0] = 0;
    adapter->sprite_indices[1] = 0;
}

void PhysicsAdapter_update(PhysicsAdapter *adapter, const InputState *input) {
    Physics_tick(&adapter->core, input, &s_world_query);
}

s16 PhysicsAdapter_get_screen_x(const PhysicsAdapter *adapter, u16 camera_x) {
    return Physics_get_pixel_x(&adapter->core) - (s16)camera_x;
}

/* The physics core keeps the CENTRE of the 32 px player box (top + 16, see Physics_init); the
 * sprite layout (kPlayerGFXRt_YDisp) and the camera/goal tests use SMW's player Y ($96), the TOP.
 * Using the centre drew Mario 16 px into the ground. */
#define PLAYER_CENTER_TO_TOP 16

s16 PhysicsAdapter_get_screen_y(const PhysicsAdapter *adapter, u16 camera_y) {
    return Physics_get_pixel_y(&adapter->core) - PLAYER_CENTER_TO_TOP - (s16)camera_y;
}

u8 PhysicsAdapter_get_pose(const PhysicsAdapter *adapter) {
    return adapter->core.pose;
}

u8 PhysicsAdapter_get_facing(const PhysicsAdapter *adapter) {
    return adapter->core.facing;
}

bool PhysicsAdapter_is_on_ground(const PhysicsAdapter *adapter) {
    return adapter->core.on_ground != 0;
}

s16 PhysicsAdapter_get_world_x(const PhysicsAdapter *adapter) {
    return Physics_get_pixel_x(&adapter->core);
}

s16 PhysicsAdapter_get_world_y(const PhysicsAdapter *adapter) {
    return Physics_get_pixel_y(&adapter->core) - PLAYER_CENTER_TO_TOP;
}

void PhysicsAdapter_reset_to_start(PhysicsAdapter *adapter) {
    Physics_reset_to_start(&adapter->core, &s_world_query);
}

/* World query implementation for Genesis */
u16 PhysicsAdapter_world_get_map16(s16 pixel_x, s16 pixel_y) {
    return World_getMap16AtPixel(pixel_x, pixel_y);
}