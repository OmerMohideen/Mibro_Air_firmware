/* Quick panel: seven round buttons. */
#include "apps/quick_panel.h"

#include "apps/menu.h"
#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/state.h"
#include "ui/icons.h"
#include "ui/pages.h"

SMALL_CODE_BEGIN

/* vibration, do not disturb, torch, brightness, low power, pairing, settings */
const u8 KNOB[7][2] = {{82, 54}, {158, 54}, {44, 120}, {120, 120}, {196, 120}, {82, 186}, {158, 186}};

/* the closest button: there are no gaps between them */
int knob_at(int x, int y) {
    int best = 0, bd = 1 << 30;
    for (int i = 0; i < 7; i++) {
        int a = x - KNOB[i][0], b = y - KNOB[i][1], d = a * a + b * b;
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    return best;
}

#define Z(n)                  ((n) * 1.4f)
#define L(a, b, c, d, w)      line(x + Z(a), y + Z(b), x + Z(c), y + Z(d), Z(w), ink, 1)
#define BOX(a, b, w, h, r, c) rrect(x + Z(a), y + Z(b), Z(w), Z(h), Z(r), c)

COLD void draw_panel(void) {
    char b[8];
    for (int i = 0; i < 7; i++) {
        float x = KNOB[i][0] - .5f, y = KNOB[i][1] - .5f, r = i == squeezed ? 35 - 5 * squeeze : 35;
        int on = i == 0 ? vib_on : i == 1 ? dnd : i == 4 ? lowp : 0;
        u32 c = on             ? i == 0   ? C(48, 200, 88)
                                 : i == 1 ? PURPLE
                                          : YELLOW
                : i == pressed ? C(90, 90, 100)
                               : DARK,
            ink = on && i == 4 ? 0 : WHITE;
        if (i == 6) {
            icon(SETTINGS, x, y, r);
            break;
        }
        dot(x, y, r, c);
        switch (i) {
        case 0:
            BOX(-4.5f, -9, 10, 19, 3, ink);
            L(-10, -5, -10, 5, 1.2f);
            L(10, -5, 10, 5, 1.2f);
            break;
        case 1:
            dot(x - Z(1), y + Z(1), Z(10), ink);
            dot(x + Z(4), y - Z(4), Z(8.5f), c);
            break;
        case 2:
            tri(x - Z(8), y - Z(10), x + Z(8), y - Z(10), x, y + Z(3), ink);
            BOX(-3.5f, -3, 8, 15, 2, ink);
            break;
        case 3:
            dot(x, y, Z(5), ink);
            for (int k = 0; k < 8; k++) {
                float s = sint(k / 8.f), q = cost(k / 8.f);
                L(8.5f * s, 8.5f * q, 11 * s, 11 * q, 1.1f);
            }
            arc(x, y, r - 4, 2, 0, (bright + 1) / 5.f, YELLOW);
            break;
        case 4:
            y -= 9;
            BOX(-11, -6, 20, 13, 3.5f, ink);
            L(11.5f, -2, 11.5f, 2, 1.2f);
            BOX(-8.5f, -3.5f, 6, 8, 1.5f, c);
            put_s(num(b, percent < 0 ? 0 : percent, 1), "%");
            text(&F14, KNOB[4][0], KNOB[4][1] + 13, MID, b, usb && !on ? LIME : ink);
            break;
        default:
            for (int k = 0; k < 3; k++) {
                float a = k & 1 ? 2 : -9, e = k & 2 ? 2 : -9;
                BOX(a, e, 8, 8, 1.5f, ink);
                BOX(a + 2.5f, e + 2.5f, 3, 3, .5f, c);
            }
            BOX(2, 2, 3.5f, 3.5f, .5f, ink);
            BOX(6.5f, 6.5f, 3.5f, 3.5f, .5f, ink);
        }
    }
}

SMALL_CODE_END
