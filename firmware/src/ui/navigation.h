/* Which page is shown, and moving between pages. */
#pragma once

#include "common.h"

typedef enum { STILL, SLIDE, REVEAL } Move;

extern Move move;

/* a switch, not a table: this code must run from two addresses */
void draw(int p);

extern int page;
extern int other;
extern u32 opened[37];
extern float pos;
extern float goal_;
extern float cx;
extern float cy;
extern int grow;
extern int finger;

void show(int p);

void reveal(int to, int growing, float x, float y);

int home(int p);

void icon_xy(int p, float *x, float *y);

int in(int x, int y, int cx_, int cy_, int r);

void go_home(void);

void slide_to(int p, int left);

int parent(int p);
