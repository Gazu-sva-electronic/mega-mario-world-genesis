/* mock_world.h - Mock world for testing (Biblia Map16 IDs) */
#ifndef MOCK_WORLD_H
#define MOCK_WORLD_H

#include <genesis.h>

/* Map16 IDs from decomp:
 *   0x0025 = empty/air
 *   0x0100 = solid ground block
 *   0x0170 = slope (grassland steep) */

#define MOCK_MAP16_WIDTH  40   /* 40 * 16px = 640px wide */
#define MOCK_MAP16_HEIGHT 27   /* 27 * 16px = 432px tall */

/* Initialize mock world: solid ground at bottom + floating platforms */
void MockWorld_init(void);

/* Mock world query function - returns Map16 ID at pixel coordinates */
u16 MockWorld_getMap16AtPixel(s16 pixel_x, s16 pixel_y);

#endif /* MOCK_WORLD_H */