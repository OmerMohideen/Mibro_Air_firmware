/* Notifications from an iPhone. The app does not pass them on: the watch asks the iPhone itself, through the
   "Apple Notification Center Service" (ANCS), as the original does. Here the watch is the one who asks:

   search the service -> its parts -> listen to both -> for every notification: ask its app, title and text.
   The iPhone refuses to be listened to until it is paired; then we ask for that and it shows its question.
   Other phones do not have the service, and the search simply ends. */
#include "system/iphone.h"

#include "apps/notices.h"
#include "common.h"
#include "drivers/bluetooth.h"
#include "system/clock.h"

SMALL_CODE_BEGIN

enum {
    DONE = 0xC00,
    SEARCH = 0xC03,
    SERVICE = 0xC04,
    PART = 0xC07,
    WRITE = 0xC0A,
    NEWS = 0xC0C,
    LISTEN = 0xC0F
};

enum { BY_NAME = 3, PARTS = 7, WRITE_IT = 12, LISTEN_IT = 16 };

enum { SOURCE, CONTROL, DATA }; /* the three parts; [3] is where a value goes that we do not need */

static const u8 NAME[16] = {0xD0, 0x00, 0x2D, 0x12, 0x1E, 0x4B, 0x0F, 0xA4,
                            0x99, 0x4E, 0xCE, 0xB5, 0x31, 0xF4, 0x05, 0x79};
/* the bundle names of the apps as hashes, in the order of the original's numbers (notices.c), from 1 */
static const u16 APPS_[30] = {
    0xEA4B, 0x0000, 0xA136, 0xC93A, 0xBFEB, 0x8ACB, 0x5837, 0x00D1, 0x8087, 0x805D, 0x69D6, 0x33FF, 0x01DE,
    0x43BA, 0x9E08, 0x39E1, 0xFF58, 0x6E22, 0xBFD0, 0xEC80, 0x964F, 0x04EC, 0x4ACC,
    /* not in the original: Snapchat, TikTok, YouTube, Discord, Teams, Outlook, WhatsApp Business */
    0x20AD, 0xA337, 0x739A, 0x7A98, 0x7AF1, 0xDA88, 0x07AB};

int iphone_step, iphone_why, iphone_news;
static u32 searched_at;
static u8 skip, /* answers to "off", which do not matter */
    tries, asked, busy, part, head, tail;
static u16 first, last_;
/* filled before they are read, so they may lie in memory that nobody clears */
UNCLEARED static u16 value[4], switch_[4];
static u32 ask_at;

/* an iPhone names everything in its Notification Center at once: 14 were seen */
static u32 wanted[32];
UNCLEARED static u8 about[32]; /* its category, and 16 * old */

/* the answer to a question, byte by byte */
static u8 at, attribute, used_, text_[156];
static u16 left, hash;
static int app, old;

COLD static void next(void);

COLD static void search(int how, int length) {
    u8 m[24] = {how, length, 0, 0, first, first >> 8, last_, last_ >> 8};
    for (int i = 0; i < 16; i++) {
        m[8 + i] = NAME[i];
    }
    bt_ask(SEARCH, m, 24);
}

COLD static void write(int where, const u8 *data, int n) {
    u8 m[24] = {WRITE_IT, 1, 0, 0, where, where >> 8, 0, 0, n};
    for (int i = 0; i < n; i++) {
        m[12 + i] = data[i];
    }
    bt_ask(WRITE, m, 12 + n);
}

COLD static void go(int to) {
    static const u8 ON[2] = {1, 0};
    iphone_step = to;
    bt_note(0xA0000000 | to);
    if (to == SEARCHING) {
        searched_at = now;
        first = 1;
        last_ = 0xFFFF;
        part = 3;
        for (int i = 0; i < 4; i++) {
            value[i] = switch_[i] = 0;
        }
        search(BY_NAME, 16);
    } else if (to == DATA_ON || to == SOURCE_ON) {
        write(switch_[to == DATA_ON ? DATA : SOURCE], ON, 2);
    }
}

COLD void iphone_begin(void) {
    asked = busy = head = tail = tries = skip = iphone_news = 0;
    if (iphone_why != OLD_KEY) {
        iphone_why = 0;
    }
    go(SEARCHING);
}

/* Two reasons to begin again. The iPhone may offer the service a little later. And it says yes to listening
   before its owner has tapped "Allow", but then never tells anything: so we repeat it until the first news.
   ponytail: every 8 s, 75 times (10 minutes), then only after a new connection */
int iphone_due(void) {
    if (iphone_step == READY && busy && head != tail && now - ask_at > 3000) {
        return bt_state == BT_CONNECTED; /* an answer got lost: go on with the next */
    }
    return bt_state == BT_CONNECTED && (iphone_step == NOTHING || (iphone_step == READY && !iphone_news)) &&
           tries < 75 && now - searched_at > 8000 && now - searched_at < 1u << 31;
}

COLD void iphone_ready(void) {
    static const u8 OFF[2];
    if (iphone_step == NOTHING) {
        tries++;
        go(SEARCHING);
        return;
    }
    if (iphone_step == READY && iphone_news) {
        next();
    } else if (iphone_step == READY && iphone_due()) {
        tries++;
        searched_at = now;
        skip = 2;
        write(switch_[SOURCE], OFF, 2);
        write(switch_[DATA], OFF, 2);
        iphone_step = REFUSED;
    }
    if (iphone_step == REFUSED) {
        go(DATA_ON);
    }
}

/* asks for the app, the title (32 bytes at most) and the text (120) of the next notification */
COLD static void next(void) {
    if (head == tail || (busy && now - ask_at < 3000)) {
        return;
    }
    u32 id = wanted[tail % 32];
    u8 m[12] = {0, id, id >> 8, id >> 16, id >> 24, 0, 1, 32, 0, 3, 120, 0};
    app = about[tail % 32] & 15;
    old = about[tail % 32] >> 4;
    tail++;
    busy = 1;
    ask_at = now;
    at = used_ = hash = 0;
    write(value[CONTROL], m, 12);
}

/* the answer: 0, number (4), then for each part its kind, length (2) and the bytes; cut in pieces anywhere */
COLD static void take(int b) {
    if (at < 5) {
        at++;
        return;
    }
    if (at == 5) {
        attribute = b;
        at++;
        return;
    }
    if (at == 6) {
        left = b;
        at++;
        return;
    }
    if (at == 7) {
        left |= b << 8;
        at++;
    } else {
        left--;
        if (!attribute) {
            hash = hash * 31 + b;
        } else if (used_ < sizeof text_ - 2) {
            text_[used_++] = b;
        }
    }
    if (left) {
        return;
    }
    at = 5;
    if (attribute == 1) {
        text_[used_++] = NOTICE_FROM;
    }
    if (attribute == 3) {
        int kind = NOTICE_OTHER | (hash & 127);
        bt_note(0xC3000000 | used_ << 16 | hash);
        for (int i = 0; i < 30; i++) {
            if (APPS_[i] == hash) {
                kind = i + 1;
            }
        }
        notice_add(kind == 1 && app == 2 ? 2 : kind, text_, used_, old);
        busy = 0;
        next();
    }
}

COLD static void news(const u8 *data) {
    int n = data[2] | data[3] << 8, from = data[4] | data[5] << 8;
    const u8 *v = data + 6;
    if (from == value[SOURCE]) {
        iphone_news++;
        bt_note(0xC0000000 | v[0] << 16 | v[1] << 8 | v[2]);
    }
    if (from == value[DATA] && busy) {
        for (int i = 0; i < n && busy; i++) {
            take(v[i]);
        }
    } else if (from == value[SOURCE] && n >= 8 && v[0] < 2) {
        /* v[0]: 0 = new, 1 = changed. v[1] & 4: it was there before we came. v[2]: 1 = a call, 2 = a missed
         * call */
        if ((u8)(head - tail) > 31) {
            tail++;
        }
        wanted[head % 32] = v[4] | v[5] << 8 | v[6] << 16 | (u32)v[7] << 24;
        about[head++ % 32] = ((v[1] & 4) | v[0]) << 4 | (v[2] & 15);
        next();
    }
}

COLD static void done(int how, int why) {
    if (how == WRITE_IT && skip) {
        skip--;
        return;
    }
    if (why) {
        bt_note(0xAE000000 | how << 8 | why);
        if (iphone_why != OLD_KEY) {
            iphone_why = why;
        }
    }
    if (how == BY_NAME) {
        if (first == 1) {
            iphone_step = NOTHING;
        } else {
            search(PARTS, 2);
        }
    } else if (how == PARTS) {
        if (!value[CONTROL] || !switch_[SOURCE] || !switch_[DATA]) {
            iphone_step = NOTHING;
            return;
        }
        u8 m[8] = {LISTEN_IT, 0, 0, 0, first, first >> 8, last_, last_ >> 8};
        bt_ask(LISTEN, m, 8);
    } else if (how == LISTEN_IT) {
        go(DATA_ON);
    } else if (how == WRITE_IT && iphone_step == READY) {
        if (why) { /* that notification is gone already */
            busy = 0;
            next();
        }
    } else if (how == WRITE_IT && iphone_step >= DATA_ON) {
        if (!why) {
            go(iphone_step + 1);
            return;
        }
        iphone_step = REFUSED;
        if (!asked) {
            asked = 1;
            bt_pair();
        }
    }
}

COLD void iphone_says(int what, const u8 *data) {
    int where = data[0] | data[1] << 8;
    if (what == SERVICE) {
        first = where;
        last_ = data[2] | data[3] << 8;
    } else if (what == PART && data[2] == 16) {
        part = data[3] == 0xBD ? SOURCE : data[3] == 0xD9 ? CONTROL : data[3] == 0xFB ? DATA : 3;
        value[part] = where;
    } else if (what == PART && data[2] == 2 && data[3] == 2 && data[4] == 0x29) {
        switch_[part] = where;
    } else if (what == NEWS) {
        news(data);
    } else if (what == DONE) {
        done(data[0], data[1]);
    }
}

SMALL_CODE_END
