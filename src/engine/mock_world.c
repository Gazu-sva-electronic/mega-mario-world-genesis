/* mock_world.c - Mock world implementation for testing */
#include "mock_world.h"

static u16 mock_map16[MOCK_MAP16_WIDTH * MOCK_MAP16_HEIGHT];

/* Initialize mock world: solid ground at bottom + floating platforms */
void MockWorld_init(void)
{
    u16 x, y;

    /* Fill with empty (0x0025) */
    for (y = 0; y < MOCK_MAP16_HEIGHT; y++)
    {
        for (x = 0; x < MOCK_MAP16_WIDTH; x++)
        {
            mock_map16[y * MOCK_MAP16_WIDTH + x] = 0x0025;
        }
    }

    /* Solid ground row at y=24 (pixel 384) - two rows thick */
    for (x = 0; x < MOCK_MAP16_WIDTH; x++)
    {
        mock_map16[24 * MOCK_MAP16_WIDTH + x] = 0x0100;  /* Solid block */
        mock_map16[25 * MOCK_MAP16_WIDTH + x] = 0x0100;  /* Solid block */
    }

    /* Floating platform 1: around x=10-14, y=18 */
    for (x = 10; x <= 14; x++)
    {
        mock_map16[18 * MOCK_MAP16_WIDTH + x] = 0x0100;
    }

    /* Floating platform 2: around x=20-24, y=14 */
    for (x = 20; x <= 24; x++)
    {
        mock_map16[14 * MOCK_MAP16_WIDTH + x] = 0x0100;
    }

    /* Floating platform 3: around x=30-33, y=10 */
    for (x = 30; x <= 33; x++)
    {
        mock_map16[10 * MOCK_MAP16_WIDTH + x] = 0x0100;
    }
}

/* Mock world query function - returns Map16 ID at pixel coordinates */
u16 MockWorld_getMap16AtPixel(s16 pixel_x, s16 pixel_y)
{
    u16 map_x = (u16)pixel_x / 16;
    u16 map_y = (u16)pixel_y / 16;

    if (pixel_x < 0 || pixel_y < 0 || map_x >= MOCK_MAP16_WIDTH || map_y >= MOCK_MAP16_HEIGHT)
        return 0x0025;

    return mock_map16[map_y * MOCK_MAP16_WIDTH + map_x];
}