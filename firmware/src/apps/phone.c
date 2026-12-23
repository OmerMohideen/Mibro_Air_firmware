/* Pairing code for the phone, and going back to the original system. */
#include "apps/phone.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

#ifdef SIMULATOR
static u32 PAIR[3] = {0x66000000, 0x22334455, 0x00000011}; /* 11:22:33:44:55:66, an example */
#else
/* the watch's Bluetooth address, read by the PC script from the original firmware */
#define PAIR ((volatile u32 *)0x20037C80)
#endif
/* the code's dark squares, and the squares with a fixed job; one bit each */
static u32 QR[29], QF[29];

int qr_ok;

static void qdot(int x, int y, int v) {
    if (x < 0 || y < 0 || x > 28 || y > 28) {
        return;
    }
    QF[y] |= 1u << x;
    if (v) {
        QR[y] |= 1u << x;
    } else {
        QR[y] &= ~(1u << x);
    }
}

static u8 gmul(u8 a, u8 b) {
    int p = 0;
    for (int i = 7; i >= 0; i--) {
        p = p << 1 ^ (p >> 7) * 0x11D;
        if (b >> i & 1) {
            p ^= a;
        }
    }
    return p;
}

/* the same text as the original firmware: {"Mac":"..","Name":"Mibro Air"} */
COLD static void qr_make(void) {
    char t[56];
    char *p = put_s(t, "{\"Mac\":\"");
    int any = 0;
    for (int i = 0; i < 6; i++) {
        int o = 8 - i, v = PAIR[o >> 2] >> (o & 3) * 8 & 255;
        if (v && v != 255) {
            any = 1;
        }
        for (int k = 4; k >= 0; k -= 4) {
            int d = v >> k & 15;
            *p++ = d < 10 ? '0' + d : 'A' + d - 10;
        }
        if (i < 5) {
            *p++ = ':';
        }
    }
    p = put_s(p, "\",\"Name\":\"Mibro Air\"}");
    qr_ok = any;
    int n = (int)(p - t);
    u8 d[70];
    for (int i = 0; i < 70; i++) {
        d[i] = 0;
    }
    d[0] = 0x40 | n >> 4;
    d[1] = n << 4;
    for (int i = 0; i < n; i++) {
        d[i + 1] |= (u8)t[i] >> 4;
        d[i + 2] = t[i] << 4;
    }
    for (int i = n + 2, k = 0; i < 55; i++) {
        d[i] = k++ & 1 ? 0x11 : 0xEC;
    }
    /* error correction */
    u8 g[15];
    for (int i = 0; i < 15; i++) {
        g[i] = i == 14;
    }
    u8 a = 1;
    for (int i = 0; i < 15; i++) {
        for (int j = 0; j < 15; j++) {
            g[j] = gmul(g[j], a);
            if (j < 14) {
                g[j] ^= g[j + 1];
            }
        }
        a = gmul(a, 2);
    }
    for (int i = 0; i < 55; i++) {
        u8 f = d[i] ^ d[55];
        for (int j = 0; j < 14; j++) {
            d[55 + j] = d[56 + j];
        }
        d[69] = 0;
        for (int j = 0; j < 15; j++) {
            d[55 + j] ^= gmul(g[j], f);
        }
    }
    for (int i = 0; i < 29; i++) {
        QR[i] = QF[i] = 0;
    }
    for (int i = 0; i < 29; i++) {
        qdot(6, i, !(i & 1));
        qdot(i, 6, !(i & 1));
    }
    for (int c = 0; c < 3; c++) {
        for (int y = -4; y < 5; y++) {
            for (int x = -4; x < 5; x++) {
                int m = x < 0 ? -x : x, e = y < 0 ? -y : y;
                if (e > m) {
                    m = e;
                }
                qdot((c == 1 ? 25 : 3) + x, (c == 2 ? 25 : 3) + y, m != 2 && m != 4);
            }
        }
    }
    for (int y = -2; y < 3; y++) {
        for (int x = -2; x < 3; x++) {
            qdot(22 + x, 22 + y, (x | y) == 0 || x == 2 || x == -2 || y == 2 || y == -2);
        }
    }
    for (int i = 0; i < 15; i++) {
        int b = 0x77C4 >> i & 1;
        if (i < 6) {
            qdot(8, i, b);
        } else if (i < 8) {
            qdot(8, i + 1, b);
        } else if (i == 8) {
            qdot(7, 8, b);
        } else {
            qdot(14 - i, 8, b);
        }
        if (i < 8) {
            qdot(28 - i, 8, b);
        } else {
            qdot(8, 14 + i, b);
        }
    }
    qdot(8, 21, 1);
    int bit = 0;
    for (int r = 28; r > 0; r -= 2) {
        if (r == 6) {
            r = 5;
        }
        for (int v = 0; v < 29; v++) {
            for (int j = 0; j < 2; j++) {
                int x = r - j, y = (r + 1) & 2 ? v : 28 - v;
                if (QF[y] >> x & 1) {
                    continue;
                }
                int b = bit < 560 ? d[bit >> 3] >> (7 - (bit & 7)) & 1 : 0;
                bit++;
                if (!((x + y) & 1)) {
                    b ^= 1;
                }
                if (b) {
                    QR[y] |= 1u << x;
                }
            }
        }
    }
}

COLD void draw_phone(void) {
    text(&F18, 120, 34, MID, "Pair", SKY);
    if (!QR[0]) {
        qr_make();
    }
    if (!qr_ok) {
        text(&F14, 120, 125, MID, "Address not found", GREY);
        return;
    }
    rrect(46, 46, 148, 148, 10, WHITE);
    for (int y = 0; y < 29; y++) {
        for (int x = 0; x < 29; x++) {
            if (QR[y] >> x & 1) {
                int e = x;
                while (e < 28 && QR[y] >> (e + 1) & 1) {
                    e++;
                }
                for (int j = 62 + y * 4; j < 66 + y * 4; j++) {
                    if (j >= YA && j <= YB) {
                        int a = 62 + x * 4, b = 65 + e * 4;
                        if (a < CL[j]) {
                            a = CL[j];
                        }
                        if (b > CR[j]) {
                            b = CR[j];
                        }
                        if (a <= b) {
                            fill(a, b, j, 0);
                        }
                    }
                }
                x = e;
            }
        }
    }
    text(&F14, 120, 212, MID, "Tap to pair", GREY);
}

COLD void draw_system(void) {
    header("Pair", SKY);
    static const char *const W[5] = {"Bluetooth needs the", "original system.", "Start it now",
                                     "To come back, choose", "off and on again."};
    for (int i = 0; i < 5; i++) {
        text(i == 2 ? &F18 : &F14, 120, 82 + i * 19 + (i > 1) * 5 + (i > 2) * 2, MID, W[i],
             i == 2 ? WHITE : GREY);
    }
    two_buttons(SKY);
}

SMALL_CODE_END
