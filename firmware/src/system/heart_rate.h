/* Heart rate: the light sensor under the watch. */
#pragma once

#include "common.h"

extern int hn;
extern short hx[256]; /* times 8 */

typedef enum { H_OFF, H_WAIT, H_TUNE, H_RUN, H_FAIL } HeartState;

extern HeartState heart;
extern int h3;
extern int h8;
extern int h_i;
extern int h_ok;
extern int h_lim;
extern int h_level;
extern int bpm;
extern int bpm_good;
extern float h_rate;

#define PAST 16

/* the last readings, newest first: rate, minute of the day << 8, day << 19, month << 24 */
extern int past[PAST];

void heart_on(void);

void heart_off(void);

/* remove slow drift; oldest sample first; returns how many */
int heart_clean(void);

void heart_tick(void);

int worn(void);
