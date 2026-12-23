/* Drawing text, and turning numbers into text. */
#pragma once

#include "common.h"
#include "gfx/fonts.h"

int width(const Font *f, const char *s);

enum { LEFT, MID, RIGHT };

/* text at any size */
void textz(const Font *f, float x, float y, int align, const char *s, u32 c, float z);

/* y = baseline */
void text(const Font *f, int x, int y, int align, const char *s, u32 c);

char *num(char *p, int v, int digits);

char *put_s(char *p, const char *s);
