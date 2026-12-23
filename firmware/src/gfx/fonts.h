/* The fonts of the watch. The pixels are in fonts.c, made by firmware/fonts/make_fonts.py. */
#pragma once

typedef struct {
    unsigned char w, h;
    signed char x, y;
    unsigned char adv;
    unsigned short off;
} Glyph;

typedef struct {
    const char *set;
    const Glyph *g;
    const unsigned char *d;
} Font;

extern const Font F64, F28, F18, F14;
