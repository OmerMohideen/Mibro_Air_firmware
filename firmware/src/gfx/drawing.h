/* Drawing shapes into the picture "fb": lines, boxes, circles, arcs and triangles, all with smooth edges. */
#pragma once

#include "common.h"

#define ZX_(v) (119.5f + ((v) - 119.5f) * Z)
#define ZY_(v) (119.5f + ((v) - 119.5f) * Z + ZY)

/* a 16-bit colour spread out so that all three parts can be mixed in one step */
#define SPREAD 0x07E0F81Fu

extern u16 fb[57600];
extern u16 *S;
extern float Z;
extern float ZY;
/* first and last pixel that may be drawn in each row; nothing: 240 and 0 */
extern u8 CL[240];
extern u8 CR[240];
extern int YA;
extern int YB;

static inline __attribute__((always_inline)) float fabsf_(float v) {
    return v < 0 ? -v : v;
}

static inline __attribute__((always_inline)) float sqrt_(float v) {
    return __builtin_sqrtf(v);
}

static inline __attribute__((always_inline)) float clamp01(float v) {
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

static inline __attribute__((always_inline)) float minf(float a, float b) {
    return a < b ? a : b;
}

static inline __attribute__((always_inline)) float maxf(float a, float b) {
    return a > b ? a : b;
}

static inline __attribute__((always_inline)) int fl(float v) {
    int i = (int)v;
    return v < i ? i - 1 : i;
}

/* sine, angle in turns (1 = full circle) */
float sint(float t);

float cost(float t);

static inline __attribute__((always_inline)) u32 ink565(u32 c) {
    return (c >> 8 & 0xF800) | (c >> 5 & 0x7E0) | (c >> 3 & 31);
}

static inline __attribute__((always_inline)) u32 spread(u32 c) {
    u32 v = ink565(c);
    return (v | v << 16) & SPREAD;
}

/* k: 0..32 */
static inline __attribute__((always_inline)) void mix(u16 *p, u32 v, int k) {
    u32 d = *p;
    d = (d | d << 16) & SPREAD;
    d = (d + (((v - d) * k) >> 5)) & SPREAD;
    *p = (u16)(d | d >> 16);
}

static inline __attribute__((always_inline)) void blot(u16 *p, u32 v, float a) {
    int k = (int)(a * 32 + .5f);
    if (k >= 32) {
        *p = (u16)(v | v >> 16);
    } else if (k > 0) {
        mix(p, v, k);
    }
}

/* solid pixels p..e */
void flood(u16 *p, u16 *e, u32 v);

static inline __attribute__((always_inline)) void fill(int x0, int x1, int y, u32 c) {
    flood(&S[y * 240 + x0], &S[y * 240 + x1], ink565(c));
}

/* thick line, round ends */
void line(float x0, float y0, float x1, float y1, float hw, u32 c, float al);

/* rounded box, c0 to c1 downwards */
void rrect2(float x, float y, float w, float h, float r, u32 c0, u32 c1);

void rrect(float x, float y, float w, float h, float r, u32 c);

void dot(float x, float y, float r, u32 c);

/* turns, 0 = top, clockwise */
void arc(float cx, float cy, float r, float hw, float a0, float a1, u32 c);

void tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 c);
