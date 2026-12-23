/* Heart rate screen. */
#include "apps/heart.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/heart_rate.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

void draw_heart(void) {
    header("Heart Rate", PINK);
    char b[8];
    int ok = bpm_good > 1 && bpm;
    if (ok) {
        num(b, bpm, 1);
        big(b, "BPM", PINK, 107);
    } else {
        line(74, 86, 94, 86, 3, GREY, 1);
        line(106, 86, 126, 86, 3, GREY, 1);
        text(&F28, 136, 107, LEFT, "BPM", PINK);
    }
    if (heart == H_RUN && worn() && hn > 20) {
        int n = heart_clean(), f = n > 96 ? n - 96 : 0, m = n - f;
        float top = 30, py = 0, y = 0, x = 0;
        for (int i = f; i < n; i++) {
            top = maxf(top, fabsf_(hx[i]));
        }
        u32 dark = C(120, 20, 50);
        line(8, 150, 232, 150, 1, C(60, 14, 26), 1);
        for (int i = f; i < n; i++) {
            x = 14 + (i - f) * 2;
            y = 150 - hx[i] / top * 24;
            if (i > f) {
                line(x - 2, py, x, y, 1.5f, i - f < m / 3 ? dark : PINK, 1);
            }
            py = y;
        }
        dot(x, y, 5, PINK);
        dot(x, y, 3.2f, WHITE);
    } else {
        line(8, 150, 232, 150, 1.2f, C(90, 20, 38), 1);
    }
    text(&F14, 120, 205, MID,
         heart == H_FAIL  ? "Sensor not found"
         : heart != H_RUN ? "Starting"
         : !worn()        ? "Wear the watch snugly"
         : ok             ? "Estimate only"
                          : "Hold still",
         GREY);
}

SMALL_CODE_END
