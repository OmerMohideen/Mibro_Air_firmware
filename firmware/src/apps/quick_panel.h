/* Quick panel: seven round buttons. */
#pragma once

#include "common.h"

extern const u8 KNOB[7][2];

int knob_at(int x, int y);
void draw_panel(void);
