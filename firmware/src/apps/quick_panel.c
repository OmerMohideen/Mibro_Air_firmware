/* Quick panel: seven round buttons. */
#include "apps/quick_panel.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/state.h"
#include "ui/icons.h"
#include "ui/pages.h"

SMALL_CODE_BEGIN

/* vibration, do not disturb, torch, brightness, low power, pairing, settings */
const u8 KNOB[7][2] = {{60, 96}, {120, 96}, {180, 96}, {60, 152}, {120, 152}, {180, 152}, {120, 206}};

COLD void draw_panel(void) {
    char b[12];
    text(&F18, 120, 36, MID, clock_, WHITE);
    put_s(num(b, percent < 0 ? 0 : percent, 1), usb ? "% charging" : "%");
    text(&F14, 120, 54, MID, b, lowp ? YELLOW : LIME);
    for (int i = 0; i < 7; i++) {
        float x = KNOB[i][0] - .5f, y = KNOB[i][1] - .5f;
        int on = i == 0 ? vib_on : i == 1 ? dnd : i == 4 ? lowp : 0;
        u32 c = on ? i == 0   ? C(48, 200, 88)
                     : i == 1 ? PURPLE
                              : YELLOW
                   : DARK,
            ink = on && i == 4 ? 0 : WHITE;
        if (i == 6) {
            icon(SETTINGS, x, y, 19);
            break;
        }
        dot(x, y, 25, c);
        switch (i) {
        case 0:
            rrect(x - 4.5f, y - 9, 10, 19, 3, ink);
            line(x - 10, y - 5, x - 10, y + 5, 1.2f, ink, 1);
            line(x + 10, y - 5, x + 10, y + 5, 1.2f, ink, 1);
            break;
        case 1:
            dot(x - 1, y + 1, 10, ink);
            dot(x + 4, y - 4, 8.5f, c);
            break;
        case 2:
            tri(x - 8, y - 10, x + 8, y - 10, x, y + 3, ink);
            rrect(x - 3.5f, y - 3, 8, 15, 2, ink);
            break;
        case 3:
            dot(x, y, 5, ink);
            for (int k = 0; k < 8; k++) {
                float s = sint(k / 8.f), q = cost(k / 8.f);
                line(x + 8.5f * s, y + 8.5f * q, x + 11 * s, y + 11 * q, 1.1f, ink, 1);
            }
            arc(x, y, 21.5f, 1.4f, 0, (bright + 1) / 5.f, YELLOW);
            break;
        case 4:
            rrect(x - 11, y - 6, 20, 13, 3.5f, ink);
            line(x + 11.5f, y - 2, x + 11.5f, y + 2, 1.2f, ink, 1);
            rrect(x - 8.5f, y - 3.5f, 6, 8, 1.5f, c);
            break;
        default:
            for (int k = 0; k < 3; k++) {
                float a = x + (k & 1 ? 2 : -9), e = y + (k & 2 ? 2 : -9);
                rrect(a, e, 8, 8, 1.5f, ink);
                rrect(a + 2.5f, e + 2.5f, 3, 3, 0.5f, c);
            }
            rrect(x + 2, y + 2, 3.5f, 3.5f, .5f, ink);
            rrect(x + 6.5f, y + 6.5f, 3.5f, 3.5f, .5f, ink);
        }
    }
}

SMALL_CODE_END
