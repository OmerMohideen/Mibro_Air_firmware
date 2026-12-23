/* Draws the pages and the transitions, but only the parts that changed. */
#pragma once

#include "common.h"

extern short DL[24];
extern short DR[24];

void layer(int p);

void area(int l, int r_);

extern int last;

void render(void);
