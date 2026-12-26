/* Messages from the phone: the last seven are kept until the watch restarts. */
#include "apps/notices.h"

#include "common.h"
#include "drivers/bluetooth.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/iphone.h"
#include "system/state.h"
#include "ui/navigation.h"
#include "ui/pages.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

typedef struct {
    u8 kind, h, m;
    char text[121];
} Notice;

/* one more than we show: the interrupt fills the eighth while the screen reads the others */
static Notice box[8];
volatile int notice_count;
int notice_shown;
static volatile int seen; /* so many have popped up, or need not */

/* The phone sends UTF-8, our font has only plain letters: accents go, curly quotes become straight, and
 * emoji and other alphabets are left out */
COLD static int listed(const Notice *w) {
    for (int i = 0; i < 8; i++) {
        const char *a = box[i].text, *b = w->text;
        while (*a && *a == *b) {
            a++, b++;
        }
        if (*a == *b && &box[i] != w && box[i].kind == w->kind) {
            return 1;
        }
    }
    return 0;
}

#define EARLIER 99 /* as the hour: the phone had it already, we do not know since when */

FAR void notice_add(int kind, const u8 *p, int n, int old) {
    static const char PLAIN[65] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo-ouuuuyty";
    Notice *w = &box[(notice_count + 1) % 8];
    int o = 0;
    for (int i = 0; i < n && p[i] && o < (int)sizeof w->text - 3;) {
        u32 c = p[i++];
        if (c >= 0x80) {
            c &= c < 0xE0 ? 31 : c < 0xF0 ? 15 : 7;
            while (i < n && (p[i] & 0xC0) == 0x80) {
                c = c << 6 | (p[i++] & 63);
            }
            if (c - 0xC0 < 64) {
                c = PLAIN[c - 0xC0];
            } else if (c == 0x2018 || c == 0x2019) {
                c = '\'';
            } else if (c == 0x201C || c == 0x201D) {
                c = '"';
            } else if (c == 0x2013 || c == 0x2014) {
                c = '-';
            } else if (c == 0x2026) {
                w->text[o++] = '.';
                w->text[o++] = c = '.';
            } else if (c == 0xA0) {
                c = ' ';
            } else {
                continue;
            }
        }
        if (c <= ' ' && (c != NOTICE_FROM || o > 40)) {
            if (!o || w->text[o - 1] == ' ') {
                continue;
            }
            c = ' ';
        }
        w->text[o++] = c;
    }
    w->text[o] = 0;
    if (!o || w->text[o - 1] == NOTICE_FROM) {
        put_s(w->text + o, "New message");
    }
    w->kind = kind;
    w->h = tod / 3600;
    w->m = tod / 60 % 60;
    if (old && listed(w)) { /* the phone names them again at every connection */
        return;
    }
    if (old & 4) {
        w->h = EARLIER;
        for (int i = 0; i < 8 && kind >= NOTICE_OTHER; i++) {
            if (&box[i] != w && box[i].kind == kind && box[i].h == EARLIER) {
                /* one app's old advertisements must not push out all the others: keep only its last */
                for (int k = 0; k < (int)sizeof w->text; k++) {
                    box[i].text[k] = w->text[k];
                }
                return;
            }
        }
        seen++;
    }
    notice_count++;
}

FAR int notice_kept(void) {
    return notice_count < 7 ? notice_count : 7;
}

FAR int notice_state(void) {
    return (iphone_news * 8 + bt_state) * 65536 + iphone_step * 256 + iphone_why;
}

FAR void notice_work(void) {
    if (seen != notice_count) {
        seen = notice_count;
        notice_shown = 0;
        if (!dnd && page != CALIB && (!alert || alert >= NOTICE)) {
            alert = NOTICE;
            alert_at = now;
        }
    }
}

COLD void draw_notice(int back) {
    if (back >= notice_kept()) {
        /* nothing yet: say how far we are, so nobody has to guess */
        const char *a = "Bluetooth is off", *b = "Tap to open Bluetooth";
        if (bt_state != BT_OFF && iphone_why == OLD_KEY) {
            a = "Old pairing";
            b = "Forget it on the iPhone";
        } else if (bt_state == BT_VISIBLE) {
            a = "No phone connected";
            b = "Open Mibro Fit";
        } else if (bt_state == BT_CONNECTED) {
            static const char *const A[4] = {"Connected", "One moment", "Not paired yet", "Ready"};
            static const char *const B[4] = {"No iPhone found", "Asking the phone", "Tap Pair on the iPhone",
                                             "New ones appear here"};
            int i = iphone_step < 3 ? iphone_step : iphone_step == READY ? 3 : 1;
            a = A[i];
            b = B[i];
        }
        header("Messages", SKY);
        text(&F18, 120, 116, MID, a, WHITE);
        text(&F14, 120, 140, MID, b, GREY);
        char c[24], *q = put_s(num(c, iphone_step, 1), "-");
        q = put_s(num(q, iphone_why, 1), "-");
        num(q, iphone_news, 1);
        text(&F14, 120, 200, MID, c, DARK + C(40, 40, 40));
        return;
    }
    /* the original's numbers for the apps */
    static const char NAMES[] =
        "Message\0Call\0Missed call\0SMS\0Mail\0Calendar\0FaceTime\0QQ\0Skype\0WeChat\0"
        "WhatsApp\0Gmail\0Hangouts\0Inbox\0LINE\0X\0Facebook\0Messenger\0Instagram\0"
        "Weibo\0KakaoTalk\0Viber\0VK\0Telegram\0Snapchat\0TikTok\0YouTube\0Discord\0"
        "Teams\0Outlook\0WhatsApp";
    const Notice *w = &box[(notice_count - back) % 8];
    const char *s = NAMES;
    for (int i = w->kind < 31 ? w->kind : 0; i; i--) {
        while (*s++) {
        }
    }
    text(&F18, 120, 35, MID, s, w->kind == 1 || w->kind == 10 || w->kind == 30 ? GREEN : SKY);
    char b[64], *p = num(b, h24 ? w->h : (w->h + 11) % 12 + 1, h24 ? 2 : 1);
    *p++ = ':';
    num(p, w->m, 2);
    text(&F14, 120, 53, MID, w->h == EARLIER ? "Earlier" : b, GREY);
    s = w->text;
    int y = 84, from = 0;
    while (s[from] >= ' ') {
        from++;
    }
    if (s[from]) { /* the sender: one line, as much as fits */
        int room = 176;
        char *q = b;
        for (int i = 0; i < from; i++) {
            q[0] = s[i];
            q[1] = 0;
            room -= width(&F18, q);
            if (room < 0) {
                break;
            }
            q++;
        }
        *q = 0;
        text(&F18, 120, 80, MID, from ? b : "Unknown sender", WHITE);
        s += from + 1;
        y = 105;
    }
    for (; *s && y < 215; y += 19) {
        /* as many words as fit in the circle here */
        float far = fabsf_(y - 124.f) + 9;
        int room = 2 * sqrt_(112 * 112 - far * far), n = 0, cut = 0;
        while (s[n] && n < (int)sizeof b - 1) {
            char one[2] = {s[n], 0};
            room -= width(&F14, one);
            if (room < 0) {
                break;
            }
            b[n++] = one[0];
            if (!s[n] || s[n] == ' ') {
                cut = n;
            }
        }
        if (!cut) {
            cut = n;
        }
        b[cut] = 0;
        text(&F14, 120, y, MID, b, from ? C(200, 200, 208) : WHITE);
        s += cut;
        if (*s == ' ') {
            s++;
        }
    }
    for (int i = 0; page == NOTES && i < notice_kept(); i++) {
        dot(120 + (i * 2 - notice_kept() + 1) * 5, 228, 2.5f, i == back ? WHITE : DARK);
    }
}

SMALL_CODE_END
