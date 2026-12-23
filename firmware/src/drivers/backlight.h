/* The screen light, and putting the screen chip to sleep. */
#pragma once

#include "common.h"

extern int lcd_off;

/* the screen chip sleeps too: off, 120 ms, sleep; and wake, 80 ms, on */
void light(int p);
