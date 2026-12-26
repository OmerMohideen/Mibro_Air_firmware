/* Draws the pages and the transitions, but only the parts that changed. */
#include "ui/render.h"

#include "apps/alert.h"
#include "apps/calculator.h"
#include "apps/calibration.h"
#include "apps/dice.h"
#include "apps/heart.h"
#include "apps/level.h"
#include "apps/menu.h"
#include "apps/notices.h"
#include "apps/settings.h"
#include "apps/stopwatch.h"
#include "apps/torch.h"
#include "apps/water.h"
#include "common.h"
#include "drivers/bluetooth.h"
#include "drivers/lcd.h"
#include "gfx/drawing.h"
#include "system/clock.h"
#include "system/heart_rate.h"
#include "system/motion.h"
#include "system/phone_link.h"
#include "system/state.h"
#include "ui/faces.h"
#include "ui/navigation.h"
#include "ui/pages.h"

short DL[24], DR[24]; /* changed columns in each strip of ten rows, for the screen driver */

static void changed(void) {
    for (int y = YA; y <= YB; y++) {
        if (CL[y] <= CR[y]) {
            int i = y / 10;
            if (CL[y] < DL[i]) {
                DL[i] = CL[y];
            }
            if (CR[y] > DR[i]) {
                DR[i] = CR[y];
            }
        }
    }
}

static void all_changed(void) {
    for (int i = 0; i < 24; i++) {
        DL[i] = 0;
        DR[i] = 239;
    }
}

static u8 RL[240]; /* the screen is round: nothing is drawn or sent outside it */

void layer(int p) {
    if (!RL[0]) {
        for (int y = 0; y < 240; y++) {
            int l = fl(119.5f - sqrt_(121 * 121 - (y - 119.5f) * (y - 119.5f))) + 1;
            RL[y] = l < 0 ? 0 : l;
        }
    }
    for (int y = YA; y <= YB; y++) {
        int l = RL[y];
        if (CL[y] < l) {
            CL[y] = l;
        }
        if (CR[y] > 239 - l) {
            CR[y] = 239 - l;
        }
    }
    changed();
    for (int y = YA; y <= YB; y++) {
        if (CL[y] <= CR[y]) {
            fill(CL[y], CR[y], y, 0);
        }
    }
    int t = (int)(view - opened[p]);
    T = t > 0 ? t * .001f : 0;
    draw(p);
}

void area(int l, int r_) {
    YA = 0;
    YB = 239;
    for (int y = 0; y < 240; y++) {
        CL[y] = l;
        CR[y] = r_;
    }
}

SMALL_CODE_BEGIN

/* allow a box as well */
static void add_box(float x0, float y0, float x1, float y1) {
    int a = fl(x0), b = fl(x1) + 1, c = fl(y0), d = fl(y1) + 1;
    if (a < 0) {
        a = 0;
    }
    if (b > 239) {
        b = 239;
    }
    if (c < 0) {
        c = 0;
    }
    if (d > 239) {
        d = 239;
    }
    if (c < YA) {
        YA = c;
    }
    if (d > YB) {
        YB = d;
    }
    for (int y = c; y <= d; y++) {
        if (a < CL[y]) {
            CL[y] = a;
        }
        if (b > CR[y]) {
            CR[y] = b;
        }
    }
}

/* allow the pixels around a clock hand */
static void add_hand(float a, float r0, float r1, float hw) {
    float s = sint(a), k = -cost(a);
    for (int i = 0; i < 12; i++) {
        float p = r0 + (r1 - r0) * i / 12, q = r0 + (r1 - r0) * (i + 1) / 12, x0 = 119.5f + s * p,
              x1 = 119.5f + s * q, y0 = 119.5f + k * p, y1 = 119.5f + k * q;
        add_box(minf(x0, x1) - hw, minf(y0, y1) - hw, maxf(x0, x1) + hw, maxf(y0, y1) + hw);
    }
}

int last = -1; /* the page in the picture, or -1 */

/* no transition: redraw only what can have changed */
static void still(void) {
    static float hs, hm, hh, ox, oy;
    static int om, os, op;
    static u32 ok;
    float t = (view - opened[page]) * .001f;
    int same = last == page,
        calm = t > 1 || (page != STEPS && page != WATER && page != BATTERY && page != SLEEP && t > .05f);
    last = page;
    u32 k = 0;
#define K(v) k = (k ^ (u32)(v)) * 16777619u
    area(240, 0);
    YA = 240;
    YB = -1;
    K(minute);
    K(hour);
    K(day);
    K(h24);
    /* k changes when something on the screen changes */
    switch (page) {
    case CLOCK:
        K(face);
        K(face < 2 && t < .8f ? view : 0); /* the rings fill */
        if (!SWEEP(face)) {
            goto facts;
        }
        {
            float m = (minute + second / 60.f) / 60, h = (hour % 12 + m) / 12, q = (second + ms) / 60;
            /* only what this face shows: a new picture at every step would make the hand stutter */
            if (face < 4) {
                K(steps * 250 / goal);
                K(active);
                K(water);
            }
            if (face == 3) {
                K(steps < 1000 ? steps : steps / 100);
            }
            if (face) {
                K(percent);
                K(goal);
                K(wgoal);
            }
            static int charge;
            same = same && minute == om && calm && (!face || k == ok) && charge == usb * 128 + percent;
            charge = usb * 128 + percent;
            if (same) {
                {
                    float e = face ? 112 : 102, w = face == 4 ? 6 : face ? 3.5f : 2.5f;
                    add_hand(hs, -26, e, w);
                    add_hand(q, -26, e, w);
                }
                add_box(112, 112, 127, 127);
                if (usb) {
                    add_box(110, 221, 129, 239);
                }
                if (!face && k != ok) {
                    add_box(98, 53, 141, 95);
                }
                if (second != os) {
                    float e = face ? 104 : 93, w = face ? 8.5f : 6, v = face ? 9.5f : 7;
                    add_hand(hm, 0, e, w);
                    add_hand(m, 0, e, w);
                    add_hand(hh, 0, 64, v);
                    add_hand(h, 0, 64, v);
                }
            }
            hs = q;
            hm = m;
            hh = h;
            om = minute;
            os = second;
            ok = k;
            break;
        }
    case MENU:
        K(percent);
        K((int)(squeeze * 40));
        same = same && k == ok && mx == ox && my == oy && pressed == op;
        ox = mx;
        oy = my;
        op = pressed;
        ok = k;
        if (same) {
            for (int i = 0; i < APPS; i++) {
                if (APP[i].page == CLOCK || (APP[i].page == STOPWATCH && sw_on)) {
                    float x, y, q = place(i, &x, &y);
                    add_box(x - q, y - q, x + q, y + q);
                }
            }
        }
        break;
    case STOPWATCH:
        K(sw_on);
        K(laps);
        K(sw_time(view) / 1000);
        K(sw_total);
        same = same && k == ok;
        ok = k;
        if (same && sw_on) {
            add_box(165, 86, 225, 116);
            add_box(92, 168, 147, 223);
        } else if (same) {
            return;
        }
        break;
    facts:
        if (page >= PICK) {
            K(second);
        } else if (face == 7) {
            static int was;
            int a = was, b = second;
            was = b;
            if (same && calm && b != a) {
                K(steps);
                K(active);
                K(water);
                K(goal);
                K(timer_on ? (timer_ms + 999) / 1000 : 0);
                K(al_on * 4096 + al_h * 60 + al_m);
                K(percent);
                K(usb);
                K(wgoal);
                K(walk >= 8 && view - step_at < 2500);
                if (k == ok) {
                    if (b < a) {
                        break;
                    }
                    for (int i = a; i <= b; i++) {
                        add_hand(i / 60.f, 111, 117, 2);
                    }
                    goto draw_;
                }
                k = 0;
                K(minute);
                K(hour);
                K(day);
                K(h24);
                K(face);
            }
        }
    case STEPS:
        K(steps);
        K(active);
        K(water);
        K(goal);
        K(timer_on ? (timer_ms + 999) / 1000 : 0);
        K(al_on * 4096 + al_h * 60 + al_m);
        K(percent);
        K(usb);
        K(wgoal);
        K(walk >= 8 && view - step_at < 2500);
        goto whole;
    case BATTERY:
        K(percent);
        K(volts / 10);
        K(usb);
        K(volts_old);
        goto whole;
    case TIMER:
        K(timer_on);
        K((timer_ms + 999) / 1000);
        K(timer_ms == (u32)timer_s * 1000);
        K(timer_s);
        if (same && k == ok && calm && timer_on) {
            add_box(92, 168, 147, 223); /* only the ring moves */
            break;
        }
        goto whole;
    case ALARM:
        K(al_on);
        K(tod / 60);
        K(al_h);
        K(al_m);
        goto whole;
    case CALC: {
        union {
            float f;
            u32 u;
        } a, b;

        a.f = c_a;
        b.f = c_b;
        K(a.u);
        K(b.u);
        K(c_op);
        K(c_new);
        K(c_err);
        K(view - key_at < 150 ? key : -1);
        goto whole;
    }
    case SETTINGS:
    case S_DISPLAY:
    case S_VIBRATE:
    case S_GOALS:
    case S_CLOCK:
    case S_POWER:
    case S_ABOUT:
        K(leave_to);
        K(armed > 0 && now - armed_at < 3000 ? armed : 0);
        K(day);
        K(month);
        K(year);
        K(bright);
        K(sleep_i);
        K(raise_on);
        K(aod);
        K(vib_on);
        K(goal);
        K(wgoal);
        K(strength);
        K(h24);
        K(lowp);
        K(held_row);
        K((int)(roll_y[set_id(page)] * 2));
        K(view - flip_at < 250 ? view : 0);
        if (page == S_ABOUT) {
            K(volts / 10);
            K(steps);
            K(view / 60000);
        }
        goto whole;
    case SPORT:
        K(sp_kind);
        K(sp_on);
        K(sp_ms / 1000);
        K(steps - sp_from);
        K((int)sp_kcal);
        K(bpm_good > 1 ? bpm : 0);
        goto whole;
    case SLEEP:
        K(sl_light);
        K(sl_deep);
        goto whole;
    case PHONE:
        K(bt_state);
        K(bt_why);
        K(phone_count);
        K(phone_rings);
        K(bt_visits + bt_end + bt_pairs);
        goto whole;
    case NOTES:
        K(notice_count);
        K(notice_shown);
        K(notice_state());
        goto whole;
    case SYSTEM:
        goto whole;
    case PANEL:
        K(pressed);
        K((int)(squeeze * 40));
        K(vib_on);
        K(dnd);
        K(lowp);
        K(bright);
        K(percent);
        K(usb);
        goto whole;
    case TORCH:
        K(torch);
        K(t < 2);
        goto whole;
    case DICE:
        K(die);
        K(view - roll_at < 750 ? view : 0);
        goto whole;
    case CALIB:
        K(cal_i);
        K(cal_on);
        K(cal_i < 5 ? 0 : cal_x * 256 + cal_y);
        K(cal_bad);
        goto whole;
    case HEART:
        K((int)(heart_roll * 240));
        if (heart_roll > 0) {
            K(past[0]);
            goto whole;
        }
        K(bpm);
        K(bpm_good > 1);
        K(heart);
        K(worn());
        {
            static int n;
            int m = hn / 2;
            same = same && k == ok && calm;
            ok = k;
            if (same) {
                if (m == n) {
                    return;
                }
                add_box(0, 121, 239, 180);
            }
            n = m;
        }
        break;
    case LEVEL: {
        float x, y;
        tilt(&x, &y);
        K((int)(x * 380 + 500));
        K((int)(y * 380 + 500));
        K(motion_ok);
        goto whole;
    }
    whole:
        if (same && k == ok && calm) {
            if (page != CLOCK || !usb) {
                return;
            }
            add_box(110, 221, 129, 239); /* only the lightning beats */
            break;
        }
        ok = k;
        same = 0;
        break;
    /* only the waves move */
    case WATER: {
        static float shown;
        int still_ = fabsf_(water - water_shown) < 2 && shown == wtop;
        shown = wtop;
        K(water);
        K(wgoal);
        same = same && k == ok && still_ && t > 1.2f;
        ok = k;
        if (same) {
            add_box(0, wtop - 8, 239, wtop + 6);
        }
        break;
    }
    case ALERT: {
        if (!alert) {
            return; /* already on its way out */
        }
        float a = (view - alert_at) * .001f;
        K(alert);
        K(percent);
        K(timer_s);
        K(notice_count);
        same = same && k == ok;
        ok = k;
        if (same) {
            if (alert == 2) {
                add_box(44, 121, 192, 167);
            } else if (alert == 1) {
                add_box(77, 55, 162, 141);
            } else if (a > 1.8f && alert != CHARGING) {
                return;
            } else {
                same = 0;
            }
        }
        break;
    }
    default:
        if (page >= PICK) {
            K(page);
            K(zoom_dir ? view : 0);
            K(face);
            goto facts;
        }
        same = 0;
    }
    if (!same) {
        area(0, 239);
    }
draw_:
    if (YA <= YB) {
        layer(page);
    }
}

SMALL_CODE_END

#define EDGES 768 /* a circle on this screen touches at most 766 pixels */

/* old pixels under the circle's edge: place, colour, share. They borrow the screen's strips */
#define EDGE  STRIP[0]
#define SHARE ((u8 *)STRIP[1])

void render(void) {
    /* what the last picture showed */
    static int begun, shown;
    static float X, Y, R;
    if (move == STILL) {
        begun = 0;
        view = now;
        still();
        return;
    }
    last = -1;
    if (move == SLIDE) {
        int o = ((int)pos) & ~1;
        if (o > 240) {
            o = 240;
        }
        if (o < -240) {
            o = -240;
        }
        if (!begun) {
            begun = 1;
            shown = 0;
            for (int y = 0; y < 240; y++) {
                int n = RL[y];
                if (n > 0) {
                    fill(0, n - 1, y, 0);
                    fill(240 - n, 239, y, 0);
                }
            }
        }
        int d = o - shown;
        shown = o;
        if (!d) {
            return;
        }
        all_changed();
        /* move the picture sideways by d pixels */
        int n = d < 0 ? -d : d;
        if (n > 240) {
            n = 240;
        }
        for (int y = 0; y < 240 && n < 240; y++) {
            u32 *p = (u32 *)(fb + y * 240);
            int k = n / 2, c = 120 - k;
            if (d > 0) {
                for (int i = 119; i >= k; i--) {
                    p[i] = p[i - k];
                }
            } else {
                for (int i = 0; i < c; i++) {
                    p[i] = p[i + k];
                }
            }
        }
        /* columns a..b are new: each belongs to one of the two pages */
        int a = d > 0 ? 0 : 240 - n, b = d > 0 ? n - 1 : 239;
        for (int y = 0; y < 240; y++) {
            fill(a, b, y, 0);
        }
        for (int w = 0; w < 2; w++) {
            int at = !w ? o : o > 0 ? o - 240 : o + 240, l = a > at ? a : at, q = b < at + 239 ? b : at + 239;
            if (l <= q) {
                S = fb + at;
                area(l - at, q - at);
                layer(w ? other : page);
            }
        }
        S = fb;
        return;
    }
    float g = pos * (2 - pos);
    if (!grow) {
        g = 1 - g;
    }
    float x = cx + (119.5f - cx) * g, y0 = cy + (119.5f - cy) * g, q = 6 + g * 175;
    if (!begun) {
        begun = 1;
        X = x;
        Y = y0;
        R = 0;
        if (!grow) {
            X = Y = 119.5f;
            R = 181;
        }
    }
    /* draw inside circle a, but not inside circle b */
    float ax = grow ? x : X, ay = grow ? y0 : Y, ar = (grow ? q : R) + .5f, bx = grow ? X : x,
          by = grow ? Y : y0, br = (grow ? R : q) - .5f;
    int edges = 0;
    u8 BL[240], BR[240]; /* nothing in a row: 240 and 0 */
    int ya = 240, yb = -1;
    for (int y = 0; y < 240; y++) {
        int l = 240, h = -1, bl = 0, bh = -1;
        float u = ar * ar - (y - ay) * (y - ay), v = br > 0 ? br * br - (y - by) * (y - by) : -1;
        if (u > 0) {
            u = sqrt_(u);
            l = fl(ax - u) + 1;
            h = fl(ax + u);
            if (l < 0) {
                l = 0;
            }
            if (h > 239) {
                h = 239;
            }
        }
        if (v > 0) {
            v = sqrt_(v);
            bl = fl(bx - v) + 1;
            bh = fl(bx + v);
            if (bl < 0) {
                bl = 0;
            }
            if (bh > 239) {
                bh = 239;
            }
        }
        if (bl > bh || h < 0) {
            CL[y] = l;
            CR[y] = h < 0 ? 0 : h;
            BL[y] = 240;
            BR[y] = 0;
        } else {
            CL[y] = bl ? l : 240;
            CR[y] = bl ? bl - 1 : 0;
            BL[y] = bh + 1;
            BR[y] = h;
        }
        if (CL[y] <= CR[y] || BL[y] <= BR[y]) {
            if (ya > y) {
                ya = y;
            }
            yb = y;
        }
        /* remember the old pixels on the new circle's edge, to blend them afterwards */
        float f = (q + .5f) * (q + .5f) - (y - y0) * (y - y0),
              e = (q - .5f) * (q - .5f) - (y - y0) * (y - y0);
        if (f <= 0 || q < 1) {
            continue;
        }
        f = sqrt_(f);
        e = e > 0 ? sqrt_(e) : -1;
        int i = fl(x - f) + 1, z = fl(x + f);
        if (i < 0) {
            i = 0;
        }
        if (z > 239) {
            z = 239;
        }
        for (; i <= z && edges < EDGES; i++) {
            float t = i - x;
            if (fabsf_(t) < e) {
                i = fl(x + e);
                continue;
            }
            float c = clamp01(q + .5f - sqrt_(t * t + (y - y0) * (y - y0)));
            if (!grow) {
                c = 1 - c;
            }
            EDGE[edges * 2] = y * 240 + i;
            EDGE[edges * 2 + 1] = fb[y * 240 + i];
            SHARE[edges] = (u8)((1 - c) * 32 + .5f);
            edges++;
        }
    }
    YA = ya;
    YB = yb;
    if (ya <= yb) {
        layer(page);
        for (int y = 0; y < 240; y++) {
            CL[y] = BL[y];
            CR[y] = BR[y];
        }
        layer(page);
    }
    for (int i = 0; i < edges; i++) {
        u32 o = EDGE[i * 2 + 1];
        mix(fb + EDGE[i * 2], (o | o << 16) & SPREAD, SHARE[i]);
    }
    X = x;
    Y = y0;
    R = q;
}
