/* Touch calibration: five taps tell how the touch chip's positions relate to the picture. */
#pragma once

#include "common.h"

extern float tA;
extern float tB;
extern float tC;
extern float tD;
extern float tX;
extern float tY;
extern int cal_i;
extern int cal_n;
extern int cal_x;
extern int cal_y;
extern int cal_on;
extern int cal_bad;
extern int cal_raw[5][2];
extern float cal_sx;
extern float cal_sy;

void map_touch(int *x, int *y);

void cal_reset(void);

/* returns 1 when finished */
int cal_step(int touching, int x, int y);

void draw_calib(void);
