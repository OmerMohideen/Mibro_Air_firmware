/* Calculator. */
#pragma once

#include "common.h"

extern float c_a;
extern float c_b;
extern int c_op;
extern int c_new;
extern int key;
extern int c_err;
extern u32 key_at;

void draw_calc(void);

void calc_key(int i);
