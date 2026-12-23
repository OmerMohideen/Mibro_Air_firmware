/* Settings: scrolling cards, sub-pages, switches. */
#pragma once

#include "common.h"

enum { NAV = 1, SWITCH, CHOICE, STEPPER, SUN, ACTION, INFO, HEAD, NOTE, LEAVE };

extern int leave_to;
extern u32 leave_at;
extern int armed;
extern u32 armed_at;

/* kind, where it leads or which symbol, words, the number it changes, limits */
typedef struct {
    u8 kind, to;
    const char *t;
    int *v;
    short lo, hi, by;
} Item;

extern const Item LIST[7][8];
extern float roll_y[7];
extern float roll_to[7];
extern int held_row;
extern u32 flip_at;

int set_id(int p);

float list_end(int id);

int row_at(int id, int y);

void draw_settings(int p);

void set_tap(int x, int y);

/* let go: choose the row that will stop in the middle */
void aim_roll(float v);

/* the list follows the finger; afterwards it glides to its place */
void set_roll(int touching, float dy, float s);
