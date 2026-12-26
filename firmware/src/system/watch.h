/* One turn of the main loop: button, touch, sleep and light. */
#pragma once

#include "common.h"

/* returns 1 if there may be a new picture to send */
int turn(u32 dt, int touching, int x, int y, int button);

void after_picture(void);

/* the light is still on its way to a new strength */
int light_moves(void);
