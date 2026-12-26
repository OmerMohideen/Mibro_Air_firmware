/* Drawing shapes into the picture "fb": lines, boxes, circles, arcs and triangles, all with smooth edges. */
#include "gfx/drawing.h"

#include "common.h"
#include "gfx/colours.h"

u16 fb[240 * 240] __attribute__((aligned(4)));

u16 *S = fb; /* where pixel 0,0 goes (moves sideways during a slide) */

/* size of what is drawn (1 = normal) and a shift down: used to shrink watch faces */
float Z = 1, ZY;

/* the part we may draw in: first and last pixel of each row */
u8 CL[240], CR[240];

int YA = 0, YB = 239;

/* sine, angle in turns (1 = full circle) */
float sint(float t) {
    t -= fl(t);
    float s = 1;
    if (t >= .5f) {
        t -= .5f;
        s = -1;
    }
    if (t > .25f) {
        t = .5f - t;
    }
    float x = t * 6.2831853f, x2 = x * x;
    return s * x * (1 - x2 * (.16666667f - x2 * (.0083333f - x2 * .000198f)));
}

float cost(float t) {
    return sint(t + .25f);
}

/* solid pixels p..e */
void flood(u16 *p, u16 *e, u32 v) {
    v |= v << 16;
    if (p <= e && ((u32)(unsigned long)p & 2)) {
        *p++ = v;
    }
    u32 *q = (u32 *)p;
    int n = (int)(e - p) + 1;
    for (; n >= 16; n -= 16, q += 8) {
        q[0] = v;
        q[1] = v;
        q[2] = v;
        q[3] = v;
        q[4] = v;
        q[5] = v;
        q[6] = v;
        q[7] = v;
    }
    for (; n >= 2; n -= 2) {
        *q++ = v;
    }
    if (n > 0) {
        *(u16 *)q = v;
    }
}

#define BOX(ax, ay, bx, by)                                                                                  \
    int xa = fl(ax), xb = fl(bx) + 1, ya = fl(ay), yb = fl(by) + 1;                                          \
    if (ya < YA)                                                                                             \
        ya = YA;                                                                                             \
    if (yb > YB)                                                                                             \
    yb = YB

#define ROW(y)                                                                                               \
    int xl = xa < CL[y] ? CL[y] : xa, xr = xb > CR[y] ? CR[y] : xb;                                          \
    if (xl > xr)                                                                                             \
    continue

/* thick line, round ends */
void line(float x0, float y0, float x1, float y1, float hw, u32 c, float al) {
    if (Z != 1) {
        x0 = ZX_(x0);
        x1 = ZX_(x1);
        y0 = ZY_(y0);
        y1 = ZY_(y1);
        hw *= Z;
        if (hw < .55f) {
            hw = .55f;
        }
    }
    BOX(minf(x0, x1) - hw - 1, minf(y0, y1) - hw - 1, maxf(x0, x1) + hw + 1, maxf(y0, y1) + hw + 1);
    if (ya > yb) {
        return;
    }
    float bx = x1 - x0, by = y1 - y0, l = bx * bx + by * by, il = l > 0 ? 1 / l : 0,
          o = (hw + .5f) * (hw + .5f), in = hw > .5f && al >= 1 ? (hw - .5f) * (hw - .5f) : -1;
    u32 v = spread(c);
    /* skip pixels far from a slanted line */
    float slope = 0, half = 1e4f;
    if (fabsf_(by) > .05f) {
        slope = bx / by;
        half = (hw + 1) * sqrt_(l) / fabsf_(by) + 1;
    }
    for (int y = ya; y <= yb; y++) {
        ROW(y);
        float py0 = y - y0;
        if (half < 240) {
            float m = x0 + py0 * slope;
            int a = fl(m - half), b = fl(m + half) + 1;
            if (a > xl) {
                xl = a;
            }
            if (b < xr) {
                xr = b;
            }
        }
        u16 *R_ = &S[y * 240];
        float hy = py0 * by * il, hx = bx * il;
#define DIST(x, d)                                                                                           \
    float d;                                                                                                 \
    {                                                                                                        \
        float px = x - x0, py = py0, h = clamp01(px * hx + hy);                                              \
        px -= h * bx;                                                                                        \
        py -= h * by;                                                                                        \
        d = px * px + py * py;                                                                               \
    }
        for (int x = xl; x <= xr; x++) {
            DIST(x, d) if (d >= o) continue;
            if (d >= in) {
                blot(R_ + x, v, al * clamp01(hw + .5f - sqrt_(d)));
                continue;
            }
            /* the solid middle is one piece: find its other end */
            int e = xr;
            for (; e > x; e--) {
                DIST(e, q) if (q < in) break;
                if (q < o) {
                    blot(R_ + e, v, al * clamp01(hw + .5f - sqrt_(q)));
                }
            }
            flood(R_ + x, R_ + e, ink565(c));
            break;
        }
    }
}

/* rounded box, c0 to c1 downwards */
void rrect2(float x, float y, float w, float h, float r, u32 c0, u32 c1) {
    if (Z != 1) {
        x = ZX_(x - .5f) + .5f;
        y = ZY_(y - .5f) + .5f;
        w *= Z;
        h *= Z;
        r *= Z;
    }
    BOX(x - 1, y - 1, x + w + 1, y + h + 1);
    float cx = x + w * .5f - .5f, cy = y + h * .5f - .5f, hx = w * .5f - r, hy = h * .5f - r,
          ir = r > 4 ? .5f / r : 0;
    for (int j = ya; j <= yb; j++) {
        ROW(j);
        u32 c = c0;
        if (c0 != c1) {
            float t = clamp01((j - y) / h);
            int q = (int)(t * 256);
            c = C(((c0 >> 16 & 255) * (256 - q) + (c1 >> 16 & 255) * q) >> 8,
                  ((c0 >> 8 & 255) * (256 - q) + (c1 >> 8 & 255) * q) >> 8,
                  ((c0 & 255) * (256 - q) + (c1 & 255) * q) >> 8);
        }
        u16 *R_ = &S[j * 240];
        u32 v = spread(c);
        float qy = fabsf_(j - cy) - hy, m = qy > 0 ? qy : 0, e2 = (r - .5f) * (r - .5f) - m * m,
              o2 = (r + .5f) * (r + .5f) - m * m;
        if (o2 < 0) {
            continue;
        }
        /* the row's outer ends */
        float o = hx + sqrt_(o2);
        int a = fl(cx - o), b = fl(cx + o) + 1;
        if (a > xl) {
            xl = a;
        }
        if (b < xr) {
            xr = b;
        }
        int sa = xr + 1, sb = xr;
        if (e2 > 0 && r >= .5f) {
            float e = hx + sqrt_(e2);
            sa = -fl(e - cx);
            sb = fl(cx + e);
            if (sa < xl) {
                sa = xl;
            }
            if (sb > xr) {
                sb = xr;
            }
            if (sa <= sb) {
                fill(sa, sb, j, c);
            } else {
                sa = xr + 1;
                sb = xr;
            }
        }
        for (int i = xl; i <= xr; i++) {
            if (i == sa) {
                i = sb;
                continue;
            }
            float qx = fabsf_(i - cx) - hx, d;
            if (qx > 0 && qy > 0) {
                d = r > 4 ? (qx * qx + qy * qy - r * r) * ir : sqrt_(qx * qx + qy * qy) - r;
            } else {
                d = maxf(qx, qy) - r;
            }
            blot(R_ + i, v, clamp01(.5f - d));
        }
    }
}

void rrect(float x, float y, float w, float h, float r, u32 c) {
    rrect2(x, y, w, h, r, c, c);
}

void dot(float x, float y, float r, u32 c) {
    if (r > 1) {
        rrect(x - r + .5f, y - r + .5f, 2 * r, 2 * r, r, c);
    } else {
        line(x, y, x, y, r, c, 1);
    }
}

/* turns, 0 = top, clockwise */
void arc(float cx, float cy, float r, float hw, float a0, float a1, u32 c) {
    float sw = a1 - a0;
    if (sw <= 0) {
        return;
    }
    int full = sw >= .999f;
    float sx = sint(a0), sy = -cost(a0), ex = sint(a1), ey = -cost(a1);
    if (!full) {
        dot(cx + r * sx, cy + r * sy, hw, c);
        dot(cx + r * ex, cy + r * ey, hw, c);
    }
    if (Z != 1) {
        cx = ZX_(cx);
        cy = ZY_(cy);
        r *= Z;
        hw *= Z;
        if (hw < .55f) {
            hw = .55f;
        }
    }
    /* only the part of the circle that is needed */
    float x0 = -1, x1 = 1, y0 = -1, y1 = 1;
    if (!full) {
        x0 = minf(sx, ex);
        x1 = maxf(sx, ex);
        y0 = minf(sy, ey);
        y1 = maxf(sy, ey);
        for (int q = fl(a0 * 4) + 1; q <= fl(a1 * 4); q++) {
            switch (q & 3) {
            case 0:
                y0 = -1;
                break;
            case 1:
                x1 = 1;
                break;
            case 2:
                y1 = 1;
                break;
            default:
                x0 = -1;
            }
        }
    }
    BOX(cx + x0 * r - hw - 1, cy + y0 * r - hw - 1, cx + x1 * r + hw + 1, cy + y1 * r + hw + 1);
    if (ya > yb) {
        return;
    }
    float lo = r - hw - .5f, hi = r + hw + .5f, li = r - hw + .5f, hi_ = r + hw - .5f;
    if (lo < 0) {
        lo = 0;
    }
    if (li < 0) {
        li = 0;
    }
    lo *= lo;
    hi *= hi;
    li *= li;
    hi_ *= hi_;
    if (hi_ <= li) {
        hi_ = li = -1;
    }
    float rr = r * r, ro = (r + hw) * (r + hw), io = .5f / (r + hw), ri = (r - hw) * (r - hw),
          ii = r > hw ? .5f / (r - hw) : 0;
    u32 v = spread(c);
    u16 v1 = (u16)ink565(c);
    /* ha..hb: the hole in this row */
    for (int y = ya; y <= yb; y++) {
        ROW(y);
        u16 *R_ = &S[y * 240];
        float py = y - cy, p2 = py * py;
        if (p2 >= hi) {
            continue;
        }
        {
            float q = sqrt_(hi - p2);
            int a = fl(cx - q), b = fl(cx + q) + 1;
            if (a > xl) {
                xl = a;
            }
            if (b < xr) {
                xr = b;
            }
        }
        int ha = 999, hb = 0;
        if (lo > p2) {
            float q = sqrt_(lo - p2);
            ha = fl(cx - q) + 1;
            hb = fl(cx + q);
        }
        /* s0..s1 and s2..s3: solid pieces left and right (whole rings only) */
        float A0 = sx * py, B0 = -py * ex;
        int s0 = 999, s1 = 0, s2 = 999, s3 = 0;
        if (hi_ > p2) {
            float q = sqrt_(hi_ - p2), w = li > p2 ? sqrt_(li - p2) : 0;
            s0 = fl(cx - q) + 1;
            s3 = fl(cx + q);
            s1 = fl(cx - w);
            s2 = fl(cx + w) + 1;
            if (w == 0) {
                s1 = s3;
                s2 = 999;
            }
            if (s0 < xl) {
                s0 = xl;
            }
            if (s1 > xr) {
                s1 = xr;
            }
            if (s2 < xl) {
                s2 = xl;
            }
            if (s3 > xr) {
                s3 = xr;
            }
            if (s0 > s1) {
                s0 = 999;
            }
            if (s2 > s3) {
                s2 = 999;
            }
        }
        /* which side of the two ends of the arc */
#define SIDE_A(x) (A0 >= sy * ((x) - cx))
#define SIDE_B(x) (((x) - cx) * ey + B0 >= 0)
        for (int x = xl; x <= xr; x++) {
            int e = full ? x : x >= s0 && x <= s1 ? s1 : x >= s2 && x <= s3 ? s3 : x;
            if (e > x + 3) {
                /* a solid piece that no end of the arc crosses is drawn or skipped at once */
                int a = SIDE_A(x), b = SIDE_B(x);
                if (e > x + 15 && (a != SIDE_A(e) || b != SIDE_B(e))) {
                    e = x + 15;
                }
                if (a == SIDE_A(e) && b == SIDE_B(e)) {
                    if (sw <= .5f ? a && b : a || b) {
                        flood(R_ + x, R_ + e, v1);
                    }
                    x = e;
                    continue;
                }
            }
            if (full && x == s0) {
                flood(R_ + x, R_ + s1, v1);
                x = s1;
                continue;
            }
            if (full && x == s2) {
                flood(R_ + x, R_ + s3, v1);
                x = s3;
                continue;
            }
            if (x >= ha && x < hb) {
                x = hb - 1;
                ha = 999;
                continue;
            }
            float px = x - cx, d = px * px + p2;
            if (d <= lo || d >= hi) {
                continue;
            }
            if (!full) {
                int A = SIDE_A(x), B = SIDE_B(x);
                if (sw <= .5f ? !(A && B) : !(A || B)) {
                    continue;
                }
            }
            if (d > li && d < hi_) {
                R_[x] = v1;
            } else {
                blot(R_ + x, v,
                     hw > 1 && r - hw > 4 ? clamp01(d > rr ? .5f - (d - ro) * io : .5f + (d - ri) * ii)
                                          : clamp01(hw + .5f - fabsf_(sqrt_(d) - r)));
            }
        }
    }
}

void tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 c) {
    if (Z != 1) {
        x0 = ZX_(x0);
        x1 = ZX_(x1);
        x2 = ZX_(x2);
        y0 = ZY_(y0);
        y1 = ZY_(y1);
        y2 = ZY_(y2);
    }
    BOX(minf(x0, minf(x1, x2)), minf(y0, minf(y1, y2)), maxf(x0, maxf(x1, x2)), maxf(y0, maxf(y1, y2)));
    float X[4] = {x0, x1, x2, x0}, Y[4] = {y0, y1, y2, y0}, A[3], B[3], K[3];
    float s = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0) < 0 ? -1 : 1;
    for (int i = 0; i < 3; i++) {
        float dx = X[i + 1] - X[i], dy = Y[i + 1] - Y[i], n = s / sqrt_(dx * dx + dy * dy);
        A[i] = -dy * n;
        B[i] = dx * n;
        K[i] = -(A[i] * X[i] + B[i] * Y[i]);
    }
    u32 v = spread(c);
    for (int y = ya; y <= yb; y++) {
        ROW(y);
        u16 *R_ = &S[y * 240];
        float k0 = B[0] * y + K[0], k1 = B[1] * y + K[1], k2 = B[2] * y + K[2];
        int seen_ = 0;
#define DEEP(x) minf(A[0] * (x) + k0, minf(A[1] * (x) + k1, A[2] * (x) + k2))
        for (int x = xl; x <= xr; x++) {
            float m = DEEP(x);
            if (m <= -.5f) {
                if (seen_) {
                    break;
                }
                continue;
            }
            seen_ = 1;
            if (m < .5f) {
                blot(R_ + x, v, m + .5f);
                continue;
            }
            int e = xr;
            for (; e > x; e--) {
                float q = DEEP(e);
                if (q >= .5f) {
                    break;
                }
                if (q > -.5f) {
                    blot(R_ + e, v, q + .5f);
                }
            }
            flood(R_ + x, R_ + e, ink565(c));
            break;
        }
    }
}
