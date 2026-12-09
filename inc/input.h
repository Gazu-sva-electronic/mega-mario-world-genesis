#ifndef INPUT_H
#define INPUT_H

#include <genesis.h>

/* ============================================================================
 * Genesis Controller Button Mapping (3-button + 6-button)
 * Matches SGDK's native joy.h definitions exactly:
 *   BUTTON_UP      = 0x0001 (1<<0)
 *   BUTTON_DOWN    = 0x0002 (1<<1)
 *   BUTTON_LEFT    = 0x0004 (1<<2)
 *   BUTTON_RIGHT   = 0x0008 (1<<3)
 *   BUTTON_B       = 0x0010 (1<<4)  // Run / Throw
 *   BUTTON_C       = 0x0020 (1<<5)  // Jump (Classic)
 *   BUTTON_A       = 0x0040 (1<<6)  // Spin Jump / Cape
 *   BUTTON_START   = 0x0080 (1<<7)
 * ============================================================================ */

typedef struct InputState
{
    u16 held;
    u16 pressed;
} InputState;

void Input_update(InputState *input);

#endif
