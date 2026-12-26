/* Heart rate: the light sensor under the watch. */
#include "system/heart_rate.h"

#include "common.h"
#include "drivers/i2c.h"
#include "drivers/memory_map.h"
#include "gfx/drawing.h"
#include "system/clock.h"

SMALL_CODE_BEGIN

#define HN 256

/* raw samples (ring), cleaned samples */
FAR_DATA static short hb[HN];

int hn;

short hx[HN];

HeartState heart;

int h3, h8, h_i, h_ok, h_lim, h_level, bpm, bpm_good;

static u32 h_at, h_total;

static int h_dec, h_acc, h_cnt;

float h_rate;

/* the last readings, newest first: rate, minute of the day << 8, day << 19, month << 24 */
FAR_DATA int past[PAST];

/* one reading every five minutes; until then the newest one is only improved */
FAR static void past_add(void) {
    static u32 at;
    if (!at || now - at > 300000) {
        at = now;
        for (int i = PAST - 1; i; i--) {
            past[i] = past[i - 1];
        }
    }
    past[0] = bpm | tod / 60 << 8 | day << 19 | month << 24;
}

/* One sample. The original asks for each half by itself; a longer read is not known to move on to the
   second half. */
static int h_sample(void) {
    u8 a = 0, b = 0;
    bus_get(PULSE, 0x20, &a, 1);
    bus_get(PULSE, 0x21, &b, 1);
    return (short)(a << 8 | b);
}

static void h_put(const u8 *p, int n) {
    for (int i = 0; i < n; i++) {
        bus_put(PULSE, p[2 * i], p[2 * i + 1]);
    }
}

void heart_on(void) {
    static const u8 a[] = {0, 0x10, 0x7F, 1, 1, 0xF0, 2, 0, 3, 1, 0x3D, 0x0F, 0x50, 0, 0x3C, 0, 0, 0x11},
                    b[] = {0,    0x10, 1,    0x10, 3,    0x0A, 5,    0,    6, 0,    7, 0x0F, 8, 0x55, 9,
                           0x75, 0x0A, 0x30, 0x0B, 0x17, 0x0C, 0x70, 0x31, 2, 0x3C, 0, 0x0D, 5, 0,    0x11};
    u8 id = 0;
    h_put(a, 9);
    heart = bus_get(PULSE, 0, &id, 1) && id == 0x11 ? H_TUNE : H_FAIL;
    if (heart == H_FAIL) {
        return;
    }
    h_put(b, 15);
    h3 = 0x0A;
    h8 = 0x55;
    h_i = h_ok = h_lim = 0;
    h_at = now;
    bpm = bpm_good = 0;
    hn = 0;
}

void heart_off(void) {
    static const u8 a[] = {0, 0x10, 0x31, 2, 1, 0, 2, 0, 0x3C, 0, 0x7F, 1};
    if (heart != H_OFF && heart != H_FAIL) {
        h_put(a, 6);
    }
    heart = H_OFF;
}

static void heart_run(void) {
    u8 b[] = {1, 0x10, 3, 0, 5, 0, 6, 0xFF, 8, 0, 0x3C, 0, 0x31, 0x12, 0x3C, 2, 0x0D, 1, 0, 0x11};
    h3 = (h3 & 0xF0) | 0x0A;
    b[3] = h3;
    b[9] = h8;
    h_put(b, 10);
    heart = H_RUN;
    h_at = now;
    h_total = 0;
    hn = 0;
    h_dec = 1;
    h_acc = h_cnt = 0;
    h_rate = 0;
}

/* choose light strength and gain, as the original firmware does; 1 = done */
static int heart_tune(int s) {
    int e = 16000 - s;
    if (e < 0) {
        e = -e;
    }
    h_i++;
    if (e < 3000) {
        if (++h_ok > 3) {
            return 1;
        }
        return h_i >= 50;
    }
    h_ok = 0;
    int x = ((h8 & 31) + 1) * 10 << ((h3 >> 4) & 3);
    x = x * 25 / 64;
    int q = s <= 0 ? 150 : 16000 * 100 / s;
    if (q < 50) {
        q = 50;
    }
    if (q > 250) {
        q = 250;
    }
    x = x * q / 100;
    int t = x / 10;
    if (t < 1) {
        x = 10;
        h_lim++;
    } else if (t > 50) {
        x = 500;
        h_lim++;
    } else {
        h_lim = 0;
    }
    int end = h_i >= 49 || h_lim >= 3;
    h3 &= 0xCF;
    int v;
    if (x < 125) {
        v = x * 4 / 5;
    } else if (x < 250) {
        h3 |= 0x10;
        v = x * 2 / 5;
    } else if (x < 500) {
        h3 |= 0x20;
        v = x / 5;
    } else {
        h3 |= 0x30;
        v = x / 10;
    }
    h8 = (h8 & 0xE0) | (v >= 100 ? 31 : v * 31 / 100);
    u8 b[] = {1, 0x10, 3, 0, 8, 0, 0, 0x11};
    b[3] = h3;
    b[5] = h8;
    h_put(b, 4);
    return end;
}

/* remove slow drift; oldest sample first; returns how many */
int heart_clean(void) {
    int n = hn < HN ? hn : HN, f = hn - n, w = (int)(h_rate / h_dec * .45f);
    if (w < 3) {
        w = 3;
    }
    float sum = 0;
    int a = 0, b = 0;
    for (int i = 0; i < n; i++) {
        while (b < n && b <= i + w) {
            sum += hb[(f + b++) % HN];
        }
        while (a < i - w) {
            sum -= hb[(f + a++) % HN];
        }
        int p = i ? i - 1 : i, q = i < n - 1 ? i + 1 : i;
        float v = ((hb[(f + p) % HN] + hb[(f + i) % HN] + hb[(f + q) % HN]) / 3.f - sum / (b - a)) * 8;
        hx[i] = v > 32000 ? 32000 : v < -32000 ? -32000 : (int)v;
    }
    return n;
}

static void heart_measure(void) {
    float fs = h_rate / h_dec;
    int n = heart_clean();
    if (fs < 10 || n < fs * 4) {
        return;
    }
    int a = (int)(fs * 60 / 200), b = (int)(fs * 60 / 42) + 1;
    if (b > n / 2) {
        b = n / 2;
    }
    if (b > 98) {
        b = 98;
    }
    float r0 = 0;
    for (int i = 0; i < n - b; i++) {
        r0 += hx[i] * hx[i];
    }
    float r[100], top = 0;
    for (int k = a - 1; k <= b + 1; k++) {
        float s = 0, e = 0;
        for (int i = 0; i < n - b - 1; i++) {
            s += hx[i] * hx[i + k];
            e += hx[i + k] * hx[i + k];
        }
        r[k] = s / (sqrt_(r0 * e) + 1);
        if (k >= a && k <= b && r[k] > top) {
            top = r[k];
        }
    }
    if (top < .5f) {
        if (bpm_good) {
            bpm_good--;
        }
        return;
    }
    for (int k = a; k <= b; k++) {
        if (r[k] > .85f * top && r[k] >= r[k - 1] && r[k] >= r[k + 1]) {
            float d = r[k - 1] - 2 * r[k] + r[k + 1], o = d < 0 ? .5f * (r[k - 1] - r[k + 1]) / d : 0;
            float v = 60 * fs / (k + o);
            if (v < 40 || v > 200) {
                break;
            }
            int w = (int)(v + .5f), e = w - bpm;
            if (bpm && (e > 12 || e < -12) && bpm_good > 1) {
                bpm_good--;
                break;
            }
            bpm = bpm ? (bpm * 2 + w + (w > bpm ? 2 : 0)) / 3 : w;
            if (bpm_good < 5) {
                bpm_good++;
            }
            if (bpm_good > 2) {
                past_add();
            }
            break;
        }
    }
}

void heart_tick(void) {
    static u32 last;
    if (heart == H_TUNE) {
        u8 b;
        if (!bus_get(PULSE, 0x30, &b, 1) || !(b & 1)) {
            if (now - h_at > 3000) {
                heart = H_FAIL;
            }
            return;
        }
        h_at = now;
        if (heart_tune(h_sample())) {
            heart_run();
        }
        return;
    }
    if (heart != H_RUN) {
        return;
    }
    u8 c = 0;
    if (!bus_get(PULSE, 0x3F, &c, 1)) {
        return;
    }
    if (c > 32) {
        c = 32;
    }
    while (c--) {
        int s = h_sample();
        h_total++;
        h_level += (s - h_level) / 8;
        h_acc += s;
        if (++h_cnt >= h_dec) {
            hb[hn++ % HN] = h_acc / h_cnt;
            h_acc = h_cnt = 0;
        }
    }
    u32 t = now - h_at;
    if (t > 1500 && !h_rate) {
        h_rate = h_total * 1000.f / t;
        int d = (int)(h_rate / 25 + .5f);
        if (d > 1) {
            h_dec = d;
            hn = 0;
        }
    }
    if (t > 4000) {
        h_rate = h_total * 1000.f / t;
    }
    if (now - last > 1000) {
        last = now;
        if (h_rate > 0) {
            heart_measure();
        }
        if (t > 2500 && (h_level > 31000 || h_level < 1500)) {
            static const u8 z[] = {0, 0x10};
            h_put(z, 1);
            heart = H_OFF;
            heart_on();
        }
    }
}

int worn(void) {
    return heart == H_RUN && h_level > 5000 && h_level < 31000;
}

SMALL_CODE_END
