/* Calculator. */
#include "apps/calculator.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

/* calculator */
float c_a, c_b;

int c_op, c_new = 1, key = -1, c_err;

u32 key_at;

static void number(char *b, float v) {
    if (v < 0) {
        *b++ = '-';
        v = -v;
    }
    int w = (int)v;
    float f = v - w;
    int n = w < 1000 ? 1000 : w < 100000 ? 100 : 1, q = (int)(f * n + .5f);
    if (q >= n && n > 1) {
        w++;
        q = 0;
    }
    b = num(b, w, 1);
    if (n > 1 && q) {
        *b++ = '.';
        int d = n == 1000 ? 3 : 2;
        b = num(b, q, d);
        while (b[-1] == '0') {
            *--b = 0;
        }
    }
}

static const char CK[15] = {'7', '8', '9', '/', '4', '5', '6', 'x', '1', '2', '3', '-', '0', '=', '+'};

void draw_calc(void) {
    char b[20];
    if (c_err) {
        put_s(b, "---");
    } else {
        number(b, c_new && c_op ? c_a : c_b);
    }
    text(&F14, 120, 23, MID, "Calculator", YELLOW);
    text(&F28, 120, 51, MID, b, WHITE);
    if (c_op) {
        char o[2] = {CK[c_op], 0};
        text(&F18, 48, 50, LEFT, o, YELLOW);
    }
    int hit = view - key_at < 150 ? key : -1;
    for (int i = 0; i < 15; i++) {
        int q = i / 4, k = i % 4;
        float w = 46, x = q < 3 ? 24 + k * 49 : 49 + k * 49, y = 61 + q * 40;
        char t[2] = {CK[i], 0};
        int eq = i == 13, op = k == 3 || i == 14;
        pill(x, y, w, 34, t, i == hit ? C(95, 95, 102) : eq ? YELLOW : DARK, eq ? 0 : op ? YELLOW : WHITE);
    }
}

void calc_key(int i) {
    char k = CK[i];
    key = i;
    key_at = now;
    if (c_err) {
        c_err = 0;
        c_a = c_b = 0;
        c_op = 0;
        c_new = 1;
    }
    if (k >= '0' && k <= '9') {
        if (c_new) {
            c_b = 0;
            c_new = 0;
        }
        if (c_b < 1e6f) {
            c_b = c_b * 10 + (k - '0');
        }
        return;
    }
    if (c_op && !c_new) {
        char o = CK[c_op];
        if (o == '+') {
            c_a += c_b;
        } else if (o == '-') {
            c_a -= c_b;
        } else if (o == 'x') {
            c_a *= c_b;
        } else if (c_b == 0) {
            c_err = 1;
        } else {
            c_a /= c_b;
        }
    } else if (!c_op) {
        c_a = c_b;
    }
    if (c_a > 9999999 || c_a < -9999999) {
        c_err = 1;
    }
    c_b = c_a;
    c_op = k == '=' ? 0 : i;
    c_new = 1;
}

SMALL_CODE_END
