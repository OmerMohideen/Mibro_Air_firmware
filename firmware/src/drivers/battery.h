/* Measuring the battery, and noticing the charger. */
#pragma once

#include "common.h"

int plugged(void);

extern int battery_mine;

/* channel 10, the same steps as the original firmware */
int battery_raw(void);

/* the clock of the analog part (400A0000), which the battery converter and the radio share */
void analog_clock(int on);
