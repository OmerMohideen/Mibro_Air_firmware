/* The app menu: a field of round icons. */
#pragma once

#include "common.h"

#define APPS 17
#define GAP  72 /* distance between icons */

/* hx is in half steps: one in the middle, a ring of six, and six in the gaps around it */
typedef struct {
    u8 page;
    signed char hx, row;
} App;

extern const App APP[APPS];
extern float mx;
extern float my;
extern float vx;
extern float vy;
extern float tx_;
extern float ty_;
extern int pressed;

/* the button that was touched last, and how far it is pushed in, 0 to 1 */
extern int squeezed;
extern float squeeze;

/* where icon i is now; returns its radius */
float place(int i, float *x, float *y);

/* the icon under or closest to the finger, or -1; small ones get a little extra room */
int nearest(float x, float y);

/* after a drag: stop with the closest icon in the middle */
void settle(void);

void draw_menu(void);
