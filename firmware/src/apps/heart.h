/* Heart rate screen. */
#pragma once

#include "common.h"

/* scrolled down: 0 = the pulse now, 1 = the history. heart_to: where it glides to */
extern float heart_roll, heart_to;

/* the finger moved dy since it touched; start = it only just began to scroll */
void heart_drag(int dy, int start);

/* the finger left. Returns 0 if this was not a scroll of this page */
int heart_drop(int dy);

void heart_glide(float s);

void draw_heart(void);
