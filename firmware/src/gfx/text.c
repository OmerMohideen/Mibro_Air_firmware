/* Drawing text, and turning numbers into text. */
#include "gfx/text.h"

#include "common.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"

static const Glyph *glyph(const Font *f, char ch) {
    for (int i = 0; f->set[i]; i++) {
        if (f->set[i] == ch) {
            return &f->g[i];
        }
    }
    return 0;
}

int width(const Font *f, const char *s) {
    int w = 0;
    for (; *s; s++) {
        const Glyph *g = glyph(f, *s);
        if (g) {
            w += g->adv;
        }
    }
    return w;
}

/* text at any size */
void textz(const Font *f, float x, float y, int align, const char *s, u32 c, float z) {
    x = ZX_(x);
    y = ZY_(y);
    z *= Z;
    float iz = 1 / z;
    if (align) {
        x -= width(f, s) * z * (align == MID ? .5f : 1);
    }
    u32 v = spread(c);
    int st = (int)(iz * 65536), up = z > 1 ? (int)(z * 1.3f * 256) : 0;
    static u8 rw[2][72];
    for (; *s; s++) {
        const Glyph *g = glyph(f, *s);
        if (!g) {
            continue;
        }
        const u8 *d = f->d + g->off;
        int gw = (g->w + 1) >> 1;
        float gx_ = x + g->x * z, gy_ = y + g->y * z;
        int a = fl(gx_), b = fl(gx_ + g->w * z) + 1, u = fl(gy_), w = fl(gy_ + g->h * z) + 1, was = -9;
        if (u < YA) {
            u = YA;
        }
        if (w > YB) {
            w = YB;
        }
        x += g->adv * z;
        for (int py = u; py <= w; py++) {
            int l = a < CL[py] ? CL[py] : a, q = b > CR[py] ? CR[py] : b;
            if (l > q) {
                continue;
            }
            float sy = (py + .5f - gy_) * iz - .5f;
            int j = fl(sy), fy = (int)((sy - j) * 16);
            /* unpack two rows, with an empty edge */
            if (j != was) {
                was = j;
                for (int k = 0; k < 2; k++) {
                    u8 *o = rw[k];
                    for (int i = 0; i < g->w + 4; i++) {
                        o[i] = 0;
                    }
                    if (j + k >= 0 && j + k < g->h) {
                        for (int i = 0; i < gw; i++) {
                            int n = d[(j + k) * gw + i];
                            o[2 * i + 2] = n >> 4;
                            o[2 * i + 3] = n & 15;
                        }
                    }
                }
            }
            u16 *R_ = &S[py * 240];
            int sx = (int)(((l + .5f - gx_) * iz + 1.5f) * 65536), end = (g->w + 2) << 16;
            /* 0..3840 */
            for (int px = l; px <= q; px++, sx += st) {
                if (sx < 0 || sx >= end) {
                    continue;
                }
                int i = sx >> 16, fx = sx >> 12 & 15;
                const u8 *A = rw[0] + i, *B = rw[1] + i;
                int k = (A[0] * (16 - fx) + A[1] * fx) * (16 - fy) + (B[0] * (16 - fx) + B[1] * fx) * fy;
                if (!k) {
                    continue;
                }
                if (up) {
                    k = ((k - 1920) * up >> 8) + 1920;
                    if (k <= 0) {
                        continue;
                    }
                }
                k = (k * 17 + 1024) >> 11;
                if (k >= 32) {
                    R_[px] = (u16)(v | v >> 16);
                } else if (k > 0) {
                    mix(R_ + px, v, k);
                }
            }
        }
    }
}

/* y = baseline */
void text(const Font *f, int x, int y, int align, const char *s, u32 c) {
    if (Z != 1) {
        textz(f, x, y, align, s, c, 1);
        return;
    }
    if (align) {
        x -= align == MID ? width(f, s) / 2 : width(f, s);
    }
    static const u8 K16[16] = {0, 2, 4, 6, 9, 11, 13, 15, 17, 19, 21, 23, 26, 28, 30, 32};
    u32 v = spread(c);
    u16 v1 = (u16)ink565(c);
    for (; *s; s++) {
        const Glyph *g = glyph(f, *s);
        if (!g) {
            continue;
        }
        int st = (g->w + 1) >> 1, x0 = x + g->x, j = 0, je = g->h, y0 = y + g->y;
        if (j < YA - y0) {
            j = YA - y0;
        }
        if (je > YB - y0 + 1) {
            je = YB - y0 + 1;
        }
        for (; j < je; j++) {
            int yy = y0 + j, a = CL[yy] - x0, b = CR[yy] - x0;
            if (a < 0) {
                a = 0;
            }
            if (b > g->w - 1) {
                b = g->w - 1;
            }
            if (a > b) {
                continue;
            }
            const u8 *d = f->d + g->off + j * st;
            u16 *R_ = &S[yy * 240 + x0];
            for (int i = a; i <= b; i++) {
                int n = d[i >> 1];
                if (!n) {
                    i |= 1;
                    continue;
                }
                n = i & 1 ? n & 15 : n >> 4;
                if (n == 15) {
                    R_[i] = v1;
                } else if (n) {
                    mix(R_ + i, v, K16[n]);
                }
            }
        }
        x += g->adv;
    }
}

SMALL_CODE_BEGIN

char *num(char *p, int v, int digits) {
    int d = 1;
    for (int t = v; t >= 10; t /= 10) {
        d++;
    }
    if (d < digits) {
        d = digits;
    }
    for (int i = d - 1; i >= 0; i--) {
        p[i] = '0' + v % 10;
        v /= 10;
    }
    p[d] = 0;
    return p + d;
}

char *put_s(char *p, const char *s) {
    while (*s) {
        *p++ = *s++;
    }
    *p = 0;
    return p;
}

SMALL_CODE_END
