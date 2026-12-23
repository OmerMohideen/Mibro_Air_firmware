/* The watch faces, and choosing one. */
#pragma once

#include "common.h"

#define FACES    9
#define SWEEP(f) ((f) == 0 || ((f) >= 2 && (f) <= 5)) /* faces with a second hand that glides */
extern int face;
extern int zoom_dir;
extern float zoom;

void draw_face(int f);

void draw_pick(int f);
