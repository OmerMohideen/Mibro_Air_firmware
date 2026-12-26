/* Parts that several screens share: title, buttons, rings, big numbers. */
#pragma once

#include "common.h"

float part(int v, int of);

/* 0 to 1 while a page opens: quick at first, then gently to a stop */
float grown(void);

/* steps, active minutes, water: all real */
void rings(float x, float y, float r, float hw);

void header(const char *t, u32 c);

void hand(float a, float r0, float r1, float hw, u32 c);

void pill(float x, float y, float w, float h, const char *t, u32 bg, u32 fg);

void play_icon(float x, float y, int on, u32 c);

/* the round button with a progress ring */
void main_button(int on, float part_, u32 c, u32 dark);

void reset_button(float x, float y);

/* one big white number with a coloured unit */
void big(const char *b, const char *unit, u32 c, int y);

void minus_(float x, float y);

void plus_(float x, float y);

char *mmss(char *p, u32 s);

void cross_(float x, float y, float r, u32 c);

void two_buttons(u32 c);

/* lightning, 32 * k high */
void bolt(float x, float y, float k, u32 c);

/* on the watch face: a ring as long as the battery is full, with lightning */
void charge_sign(void);

void chevron(float x, float y, int d, u32 c);

void facts3(int avg);
