#include "input.h"

static u16 previousButtons;

void Input_update(InputState *input)
{
    input->held = JOY_readJoypad(JOY_1);
    input->pressed = input->held & (u16)~previousButtons;
    previousButtons = input->held;
}
