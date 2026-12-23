/* Motion sensor: steps, tilt, shake, raise to wake. */
#pragma once

#include "common.h"

extern float gx;
extern float gy;
extern float gz;
extern int motion_ok;
extern int shaken;
extern int raised;
extern int walk;
extern int minute_steps;
extern u32 step_at;

void remember_view(void);

void motion_start(void);

void motion_read(void);
