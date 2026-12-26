/* The system on the PC, without the watch: reads commands, writes pictures of 240 x 240 x 16 bit.
   Used by simulator.py. */
#include "apps/menu.h"
#include "apps/notices.h"
#include "apps/settings.h"
#include "drivers/backlight.h"
#include "drivers/battery.h"
#include "drivers/lcd.h"
#include "drivers/i2c.h"
#include "drivers/memory_map.h"
#include "drivers/motor.h"
#include "gfx/drawing.h"
#include "system/clock.h"
#include "apps/heart.h"
#include "system/heart_rate.h"
#include "system/iphone.h"
#include "system/motion.h"
#include "system/state.h"
#include "system/watch.h"
#include "ui/faces.h"
#include "ui/navigation.h"
#include "ui/pages.h"
#include "ui/render.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
static float AX, AY, AZ = 1, HRb = 72, HRa = 160, HRn = 1, HRj, HRl = 15800, mode;
static int batt = 3850, USB, motorp, lightp, measured;
static double simt;
static int hc;
static int walkon;

static u16 strips[2][2400];
u16 *const STRIP[2] = {strips[0], strips[1]};

/* Bluetooth needs the real chip: tests/test_bluetooth.py. Here it only has a state for the screen. */
int bt_state, bt_why, bt_visits, bt_end, bt_pairs, bt_bond[8], lost;

void bt_note(u32 event) {
    (void)event;
}

const volatile u8 *bt_address(void) {
    static const u8 A[6] = {0x66, 0x55, 0x44, 0x33, 0x22, 0x11};
    return A;
}

void bt_send(const u8 *data, int n) {
    (void)data;
    (void)n;
}

void bt_ask(int what, const u8 *data, int n) {
}

void bt_pair(void) {
}

void time_note(void) {
}

void bt_start(void) {
    bt_state = 2;
}

void bt_stop(void) {
    bt_state = 0;
}

/* the same for both halves of a sample: -8 to 8 */
static int noise(u32 i) {
    for (int k = 0; k < 2; k++) {
        i = (i ^ i >> 16) * 0x45D9F3Bu;
    }
    return (int)((i ^ i >> 16) % 17) - 8;
}

static int hrsig(double t) {
    double p = fmod(t * HRb / 60, 1);
    /* beats of HRa steps, breathing, noise, and an arm movement every 7 seconds if asked for */
    double jump = HRj * exp(-pow((fmod(t, 7) - 5) / .3, 2));
    return HRl + (int)(HRa * (-exp(-pow((p - .25) / .09, 2)) - .4 * exp(-pow((p - .55) / .1, 2))) +
                       HRa * .75 * sin(t * .9) + jump + noise((u32)(t * 25 + .5)) * HRn);
}

static double hrt;
static int hstart;

int bus_get(int c, int r, u8 *b, int n) {
    if (c == MOTION) {
        if (r == 0xF) {
            *b = 0x11;
            return 1;
        }
        float w = walkon ? .28f * sinf(simt * 2 * 3.14159 * 1.8) + .1f * sinf(simt * 4 * 3.14159 * 1.8) : 0;
        float v[3] = {AX, AY, AZ};
        for (int i = 0; i < 3; i++) {
            int q = (int)((v[i] * (1 + w)) * 16384) + rand() % 200 - 100;
            if (q > 32767) {
                q = 32767;
            }
            b[2 * i] = q;
            b[2 * i + 1] = q >> 8;
        }
        return 1;
    }
    if (r == 0) {
        *b = 0x11;
        return 1;
    }
    if (r == 0x30) {
        *b = 1;
        return 1;
    }
    if (r == 0x3F) {
        int k = (int)((simt - hrt) * 25);
        if (k > 32) {
            k = 32;
        }
        *b = k;
        return 1;
    }
    /* one register per request, as the original asks: a longer read only repeats the first register */
    if (r == 0x20 || r == 0x21) {
        int s = hrsig(hrt);
        memset(b, r == 0x20 ? s >> 8 : s, n);
        if ((r == 0x21 || n > 1) && heart == H_RUN) {
            hrt += 1 / 25.;
        }
        return 1;
    }
    return 0;
}

int bus_put(int c, int r, int v) {
    if (c == PULSE && r == 0x31 && v == 0x12) {
        hrt = simt;
    }
    return 1;
}

void motor(int p) {
    motorp = p;
}

void light(int p) {
    lightp = p;
}

int battery_raw(void) {
    measured++;
    return batt;
}

int plugged(void) {
    return USB;
}

/* script lines: "f ms touching x y button shot" or "s name value" */
int main() {
    char k[8], n[16];
    tod = 10 * 3600 + 9 * 60 + 36;
    weekday = 3;
    day = 23;
    motion_start();
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY); /* pictures, not text */
#endif
    while (scanf("%7s", k) == 1) {
        if (*k == 's') {
            float v;
            scanf("%15s %f", n, &v);
            if (!strcmp(n, "ax")) {
                AX = v;
            }
            if (!strcmp(n, "ay")) {
                AY = v;
            }
            if (!strcmp(n, "az")) {
                AZ = v;
            }
            if (!strcmp(n, "walk")) {
                walkon = v;
            }
            if (!strcmp(n, "hr")) {
                HRb = v;
            }
            if (!strcmp(n, "beat")) {
                HRa = v;
            }
            if (!strcmp(n, "noise")) {
                HRn = v;
            }
            if (!strcmp(n, "jump")) {
                HRj = v;
            }
            if (!strcmp(n, "level")) {
                HRl = v;
            }
            if (!strcmp(n, "bt")) {
                bt_state = v;
                bt_why = v == 3 ? 2 : 0;
            }
            if (!strcmp(n, "iphone")) {
                iphone_step = v;
            }
            if (!strcmp(n, "why")) {
                iphone_why = v;
            }
            if (!strcmp(n, "news")) {
                iphone_news = v;
            }
            if (!strcmp(n, "roll")) {
                heart_roll = heart_to = v;
            }
            if (!strcmp(n, "past")) {
                for (int i = 0; i < 9; i++) {
                    past[i] = (int)(v + 14 * sinf(i * 1.7f)) | (609 - i * 40) << 8 | 23 << 19 | month << 24;
                }
            }
            if (!strcmp(n, "batt")) {
                batt = v;
            }
            if (!strcmp(n, "usb")) {
                USB = v;
            }
            if (!strcmp(n, "page")) {
                page = v;
                last = -1;
            }
            if (!strcmp(n, "h24")) {
                h24 = v;
            }
            if (!strcmp(n, "skipcal")) {
                page = CLOCK;
            }
            if (!strcmp(n, "sleep")) {
                sleep_i = v;
            }
            if (!strcmp(n, "tod")) {
                tod = v;
            }
            if (!strcmp(n, "steps")) {
                steps = v;
            }
            if (!strcmp(n, "active")) {
                active = v;
            }
            if (!strcmp(n, "water")) {
                water = v;
            }
            if (!strcmp(n, "face")) {
                face = v;
            }
            if (!strcmp(n, "aod")) {
                aod = v;
            }
            if (!strcmp(n, "wake")) {
                raise_on = v;
            }
            if (!strcmp(n, "dnd")) {
                dnd = v;
            }
            if (!strcmp(n, "quiet")) {
                quiet = v;
            }
            if (!strcmp(n, "light")) {
                sl_light = v;
            }
            if (!strcmp(n, "deep")) {
                sl_deep = v;
            }
            if (!strcmp(n, "move")) {
                move_on = v;
            }
            if (!strcmp(n, "kind")) {
                sp_kind = v;
            }
            /* a message from the phone; the number is the app's */
            if (!strcmp(n, "notice")) {
                static const char *const SAY[3] = {
                    "Sam\001Don\xE2\x80\x99t forget the caf\xC3\xA9 at 19:30 \xF0\x9F\x98\x80! Can you bring "
                    "the "
                    "blue bag & the tickets? I left them on the table.",
                    "\001Mum", "Your parcel arrives today between 14:00 and 16:00 (order @shop)."};
                const char *s = SAY[notice_count % 3];
                notice_add(v, (const u8 *)s, strlen(s), 0);
            }
            if (!strcmp(n, "alert")) {
                alert = v;
                alert_at = now;
            }
            continue;
        }
        int d, t, x, y, b, sh;
        scanf("%d %d %d %d %d %d", &d, &t, &x, &y, &b, &sh);
        simt += d * .001;
        if (move == STILL) {
            hour = tod / 3600;
            minute = tod / 60 % 60;
            second = tod % 60;
            ms = tod_ms * .001f;
            make_text();
        }
        if (turn(d, t, x, y, b)) {
            after_picture();
        }
        if (sh == 1) {
            static u16 z[57600];
            fwrite(lightp ? fb : z, 2, 57600, stdout);
        }
        if (sh == 2) {
            fprintf(stderr,
                    "t=%.1f page %d asleep %d steps %d active %d bpm %d good %d rate %.1f level %d pct %d mv "
                    "%d motor %d light %d alert %d timer %u roll %.1f v %.1f e %d fin %d held %d past %d "
                    "scroll %.2f leave %d measured %d menu %.2f\n",
                    simt, page, asleep, steps, active, bpm, bpm_good, h_rate, h_level, percent, volts, motorp,
                    lightp, alert, timer_ms, roll_y[0], 0.f, (int)list_end(0), finger, held_row,
                    past[0] & 255, heart_roll, leave_to, measured, mx);
        }
    }
}
