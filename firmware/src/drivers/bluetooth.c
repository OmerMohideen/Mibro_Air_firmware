/* Bluetooth low energy. The radio software is in the chip's own memory (ROM); this file gives it memory and
   settings, starts it, shows the watch as "Mibro Air" and lets one phone connect. The phone and the watch
   then send each other short packets, over the same service ("Nordic UART") as in the original.

   The parts talk through messages: ask() sends one to the ROM, answer() receives what comes back.
   docs/HARDWARE.md, section 11, explains the addresses. Everything here runs in the lowest interrupt
   (bt_events), so a slow picture does not make the phone wait. */
#include "drivers/bluetooth.h"

#include "common.h"
#include "drivers/battery.h"
#include "drivers/memory_map.h"
#include "drivers/timing.h"
#include "system/clock.h"
#include "system/iphone.h"
#include "system/phone_link.h"

SMALL_CODE_BEGIN

int bt_state, bt_why, bt_visits, bt_end, bt_pairs;
__attribute__((section(".kept"))) int bt_bond[8];
__attribute__((used)) volatile u32 bt_log[32];

FAR void bt_note(u32 event) {
    static int next;
    bt_log[next++ & 31] = event;
}

/* the compiler calls this to empty an array */
FAR __attribute__((used)) void __aeabi_memclr(void *to, u32 n) {
    for (volatile u8 *p = to; n; n--) {
        *p++ = 0;
    }
}

/* ROM routines */
#define rom_init(at)    ((void (*)(int))((at) | 1))
#define rom_do(at)      ((void (*)(void))((at) | 1))
#define rom_new_message ((u8 * (*)(int, int, int, int))0x080163C1)
#define rom_send        ((void (*)(u8 *))0x080163FF)
#define rom_add_task    ((int (*)(int, const void *))0x0801687F)
#define rom_one_event   ((void (*)(void))0x08016A7D)
#define rom_add_service                                                                                      \
    ((int (*)(u16 *, const void *, const void *, int, void *, int, const void *, int))0x080193F3)
#define ROM_EVENTS  REG(0x2003EFDC)
#define ROM_STARTED (*(volatile u8 *)0x2003EC1F)
#define ROM_POOL    (*(void (*volatile *)(int, void *, int))0x2003EBCC)
#define ROM_FIXES   REG(0x2003FAF8)

/* the watch's Bluetooth address, which the starter keeps from the original */
#define ADDRESS ((const volatile u8 *)0x20037C83)

#define RADIO            0x41300000
#define ENABLE_INTERRUPT REG(0xE000E100)
#define FORGET_INTERRUPT REG(0xE000E280)

FAR const volatile u8 *bt_address(void) {
    return ADDRESS;
}

/* messages */
enum {
    RESET = 0xD02,
    SETUP = 0xD04,
    CREATE = 0xDA0,
    START = 0xDA1,
    DATA = 0xDA6,
    DONE = 0xD00,
    CREATED = 0xDA4,
    STOPPED = 0xDA5,
    CONNECTED = 0xE01,
    ACCEPT = 0xE02,
    GONE = 0xE03,
    INFO_WANTED = 0xE0A,
    INFO = 0xE0B,
    NEW_INFO = 0xE0C,
    NEW_INFO_DONE = 0xE0D,
    TIMING_WANTED = 0xE0F,
    TIMING = 0xE10,
    PAIR_WANTED = 0xE13,
    PAIR = 0xE14,
    PAIR_RESULT = 0xE15,
    ENCRYPTED = 0xE19,
    ASK_TO_PAIR = 0xE1A,
    ASK_TIMING = 0xE0E,
    KEY_WANTED = 0xE17,
    KEY = 0xE18,
    NOTIFY = 0xC10,
    READ_WANTED = 0xC13,
    READ = 0xC14,
    WRITTEN = 0xC15,
    WRITE_DONE = 0xC16,
    SIZE_WANTED = 0xC17,
    SIZE = 0xC18,
    ME = 3,
    ATTRIBUTES = 6,
    MANAGER = 7
};

/* the ROM's working memory: names, database, messages, scratch. A connected phone needs 1.4 KB in the test
   (tests/test_bluetooth.py); the original has much more because it can do more */
static const u16 POOL_SIZE[4] = {0x800, 0x300, 0xC00, 0x800};
__attribute__((section(".btpool"), aligned(8))) static u8 pools[0x800 + 0x300 + 0xC00 + 0x800];

FAR_DATA static u32 begun, advert;

/* the service: the phone writes in one place and is notified from the other */
/* versions of clang-format do not agree on the next line */
/* clang-format off */
#define UART(n) {0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0, 0x93, 0xF3, 0xA3, 0xB5, n, 0, 0x40, 0x6E}
/* clang-format on */
static const u8 SERVICE[16] = UART(1);

static const struct {
    u8 kind[16];
    u16 allowed, more, longest;
} PARTS[6] = {
    {{0x00, 0x28}, 0x0200}, {{0x03, 0x28}, 0x0200}, {UART(3), 0x1000, 0xC000, 244},
    {{0x02, 0x29}, 0x0A00}, {{0x03, 0x28}, 0x0200}, {UART(2), 0x0400, 0x4000, 244},
};

enum { NOTIFY_PART = 2, SWITCH_PART = 3, WRITE_PART = 5 };

FAR_DATA static u16 service, listening;
FAR_DATA static u32 hello;    /* when the phone began to listen, until we have greeted it */
FAR_DATA static u32 calm;     /* when the phone came, until we have asked it for calmer visits */
FAR_DATA static u8 fresh[28]; /* the new key, until the pairing has succeeded */

/* the ROM asks for stored settings: there are none, it keeps its own */
FAR static int no_setting(void) {
    return 1;
}

FAR static void tell(int to, int what, const u8 *data, int used_, int size) {
    u8 *m = rom_new_message(what, to, ME, size); /* filled with zeros */
    for (int i = 0; i < used_; i++) {
        m[i] = data[i];
    }
    rom_send(m);
}

FAR static void ask(int what, const u8 *data, int used_, int size) {
    tell(MANAGER, what, data, used_, size);
}

FAR static void show_advert(void) {
    u8 m[2] = {0xA4, advert};
    ask(START, m, 2, 6);
}

FAR void bt_send(const u8 *data, int n) {
    u8 m[10 + 20] = {0x12, 0, 0, 0, service + NOTIFY_PART, 0, n};
    if (bt_state != BT_CONNECTED || !listening || n > 20) {
        return;
    }
    m[5] = (service + NOTIFY_PART) >> 8;
    for (int i = 0; i < n; i++) {
        m[8 + i] = data[i];
    }
    tell(ATTRIBUTES, NOTIFY, m, 8 + n, 10 + n);
}

FAR void bt_ask(int what, const u8 *data, int n) {
    tell(ATTRIBUTES, what, data, n, n);
}

FAR void bt_pair(void) {
    static const u8 PLEASE[2] = {12, 1}; /* and remember it */
    bt_note(0xE9000000);
    tell(8, ASK_TO_PAIR, PLEASE, 2, 2);
}

FAR static void failed(int why) {
    bt_stop();
    bt_why = why;
    bt_state = BT_FAILED;
}

/* what the advert says, as in the original: the name, and a block with the address (filled in at the start)
 */
FAR_DATA static u8 NAME[] = {0,   0,   21, 0,    10,   9,    'M', 'i', 'b', 'r', 'o', ' ', 'A',
                             'i', 'r', 9,  0xFF, 0xF0, 0xFF, 0,   0,   0,   0,   0,   0};
/* what a phone gets when it asks for more: the services */
static const u8 MORE[] = {0,    0,    26,   0,    3,    3,    0xE7, 0xFE, 3,    3,
                          0x12, 0x18, 0x11, 7,    0xD0, 0x00, 0x2D, 0x12, 0x1E, 0x4B,
                          0x0F, 0xA4, 0x99, 0x4E, 0xCE, 0xB5, 0x31, 0xF4, 0x05, 0x79};

/* chance for the keys: the exact moments at which radio packets came, to 8 ns */
FAR_DATA static u32 chance[4];

FAR static void stir(void) {
    u32 h = REG(0xE000E018) ^ now << 24;
    for (int i = 0; i < 4; i++) {
        h = (h ^ chance[i]) * 16777619u;
        chance[i] = h ^= h >> 15;
    }
}

FAR static int same(const u8 *a, const u8 *b, int n) {
    while (n && *a == *b) {
        a++, b++, n--;
    }
    return !n;
}

/* Pairing as in the original: the watch has no way to ask its wearer, so it says yes. Bluetooth is only on
   when the wearer switched it on. The phone gets a key, with which it encrypts later visits. */
FAR static void pair(const u8 *data, int from) {
    static const u8 YES[8] = {1, 1, 3, 0, 5, 16, 2, 1};
    u8 m[34];
    bt_pairs++;
    bt_note(0xE5000000 | data[0]);
    for (int i = 0; i < 34; i++) {
        m[i] = !data[0] && i < 8 ? YES[i] : 0;
    }
    if (!data[0]) {
        /* yes, as above */
    } else if (data[0] == 7) { /* our key: 16 bytes, then 2 and 8 that name it */
        m[0] = 7;
        m[1] = 1;
        for (int i = 2; i < 28; i++) {
            if (i % 4 == 2) {
                stir();
            }
            m[i] = ((u8 *)chance)[i & 15];
        }
        for (int i = 0; i < 26; i++) {
            fresh[i] = m[2 + i];
        }
    } else {
        m[0] = data[0];
    }
    tell(from, PAIR, m, 34, 34);
}

/* questions and news from a connected phone */
FAR static void phone_says(int what, const u8 *data, int from) {
    u8 m[16] = {data[0], data[1]};
    int part = (data[0] | data[1] << 8) - service;
    switch (what) {
    case CONNECTED:
        bt_state = BT_CONNECTED;
        bt_visits++;
        listening = hello = 0;
        calm = now | 1;
        bt_note(0xE1000000);
        u8 *yes = rom_new_message(ACCEPT, from, ME, 44);
        yes[0x28] = 5; /* pairing allowed, as in the original */
        rom_send(yes);
        iphone_begin();
        break;
    case INFO_WANTED: /* 0 name, 1 kind of device, 2 timing it likes */
        m[1] = 0;
        if (!data[0]) {
            m[2] = 9;
            for (int i = 0; i < 9; i++) {
                m[4 + i] = NAME[6 + i];
            }
        } else if (data[0] == 2) {
            m[2] = 8;
            m[4] = 10;
            m[8] = 200;
        }
        tell(from, INFO, m, 13, 28);
        break;
    case NEW_INFO:
        m[1] = 0x48;
        tell(from, NEW_INFO_DONE, m, 2, 2);
        break;
    case TIMING_WANTED:
        m[0] = 1;
        m[1] = 0;
        m[4] = m[5] = 0xFF;
        tell(from, TIMING, m, 6, 6);
        break;
    case PAIR_WANTED:
        pair(data, from);
        break;
    case PAIR_RESULT:
        bt_note(0xE6000000 | data[2] << 8 | data[0]);
        if (data[0] == 2) {
            for (int i = 0; i < 28; i++) {
                ((u8 *)bt_bond)[i] = fresh[i];
            }
            bt_bond[7] = BOND_MARK;
            iphone_why = 0;
            iphone_ready();
        }
        break;
    case ENCRYPTED:
        iphone_why = 0;
        iphone_ready();
        break;
    case KEY_WANTED: { /* a phone that paired before: do we still have its key? */
        const u8 *b = (const u8 *)bt_bond;
        u8 k[18];
        k[0] = bt_bond[0] && same(data, b + 16, 10);
        for (int i = 0; i < 16; i++) {
            k[1 + i] = k[0] ? b[i] : 0;
        }
        k[17] = k[0] ? 16 : 0;
        bt_note(0xE7000000 | (bt_bond[7] == BOND_MARK) << 8 | k[0]);
        if (!k[0]) {
            iphone_why = OLD_KEY; /* paired with the original, or with another phone since */
        }
        tell(from, KEY, k, 18, 18);
        break;
    }
    case WRITTEN:
        if (part == SWITCH_PART) {
            listening = data[6] & 1;
            hello = listening ? now | 1 : 0;
        } else if (part == WRITE_PART) {
            phone_packet(data + 6, data[4] | data[5] << 8);
        }
        tell(from, WRITE_DONE, m, 2, 4);
        break;
    case READ_WANTED:
        m[2] = 2;
        m[4] = part == SWITCH_PART ? 0 : 0x80;
        m[5] = listening;
        tell(from, READ, m, 6, 8);
        break;
    case SIZE_WANTED:
        m[2] = part == SWITCH_PART ? 2 : 0;
        tell(from, SIZE, m, 4, 6);
        break;
    default:
        iphone_says(what, data);
    }
}

/* after every step the ROM says how it went; then comes the next step */
FAR static int answer(int what, const u8 *data, int to, int from) {
    (void)to;
    if (what == CREATED) {
        advert = data[0];
    }
    if (what == GONE) {
        bt_end = data[2];
        bt_note(0xE3000000 | bt_end);
        bt_state = BT_VISIBLE;
        show_advert();
    } else if (what != DONE) {
        phone_says(what, data, from);
    }
    if (what != DONE) {
        return 0;
    }
    if (data[1]) {
        if (bt_state == BT_CONNECTED) {
            return 0;
        }
        bt_why = data[0] << 8 | data[1];
        return 0;
    }
    u8 m[52];
    for (int i = 0; i < 52; i++) {
        m[i] = 0;
    }
    m[0] = data[0];
    switch (data[0]) {
    case 1: /* reset done: settings, as in the original */
        m[0] = 3;
        m[1] = 0x0A;
        for (int i = 0; i < 6; i++) {
            m[4 + i] = ADDRESS[i];
        }
        m[0x1A] = m[0x1B] = m[0x2E] = m[0x2F] = 1;
        m[0x20] = 0x40;
        m[0x22] = 0xFB;
        m[0x24] = 0x90;
        m[0x25] = 0x42;
        m[0x27] = m[0x29] = 8;
        ask(SETUP, m, 52, 52);
        break;
    case 3: /* our service, then an advert that a phone can connect to, every 200 ms */
        service = 0;
        if (rom_add_service(&service, SERVICE, 0, 6, 0, ME, PARTS, 0x40)) {
            bt_why = 5;
            break;
        }
        m[0] = 0xA0;
        m[5] = 1;
        m[6] = 3;
        m[8] = 4;
        m[0x14] = m[0x18] = 0x40;
        m[0x15] = m[0x19] = 1;
        m[0x1C] = 7;
        m[0x1D] = 1;
        ask(CREATE, m, 40, 40);
        break;
    case 0xA0:
    case 0xA9: {
        int first = data[0] == 0xA0, n = first ? sizeof NAME : sizeof MORE;
        for (int i = 0; i < n; i++) {
            m[i] = first ? NAME[i] : MORE[i];
        }
        for (int i = 0; first && i < 6; i++) {
            m[19 + i] = ADDRESS[5 - i];
        }
        m[0] = first ? 0xA9 : 0xAA;
        m[1] = advert;
        ask(DATA, m, n, n);
        break;
    }
    case 0xAA:
        show_advert();
        break;
    case 0xA4:
        bt_state = bt_state == BT_CONNECTED ? bt_state : BT_VISIBLE;
        break;
    }
    return 0;
}

FAR_DATA static struct {
    u32 what;
    int (*answer)(int, const u8 *, int, int);
} HANDLERS[1] = {{0xFFFF, answer}};

FAR_DATA static u8 my_state[4];

FAR_DATA static struct {
    void *handlers;
    u8 *state;
    u16 states, count;
} TASK = {HANDLERS, my_state, 1, 1};

/* waits for a bit that the radio clears; without this a sleeping radio would freeze the watch */
FAR static int cleared(u32 at) {
    REG(at) |= 1u << 31;
    for (int i = 0; i < 2000; i++) {
        if (!(REG(at) >> 31)) {
            return 1;
        }
        wait_us(1);
    }
    return 0;
}

/* waits until the chip has taken over a change of the ROM repairs */
FAR static int waited(u32 bits, u32 value) {
    for (int i = 0; i < 2000; i++) {
        if ((REG(0x4000100C) & bits) == value) {
            return 1;
        }
        wait_us(1);
    }
    return 0;
}

FAR static u32 radio_time(void) {
    return cleared(RADIO + 0x1C) ? REG(RADIO + 0x1C) & 0xFFFFFFF : 0;
}

FAR static int running(void) {
    return bt_state != BT_OFF && bt_state != BT_FAILED;
}

/* the analog part of the radio, as in the original (23B68). Its clock stays on as long as Bluetooth runs */
FAR static void analog(int on) {
    analog_clock(1);
    if (on) {
        REG(0x400A00D0) |= 0x21E18;
        REG(0x400A0030) |= 4;
    } else {
        REG(0x400A00D0) &= ~0x21E18u;
        REG(0x400A0030) &= ~4u;
        analog_clock(0);
    }
}

FAR void bt_stop(void) {
    __asm volatile("cpsid i");
    if (running()) {
        REG(RADIO + 0x0C) = 0;
        REG(RADIO) &= ~0x100u;
        cleared(RADIO);
        REG(RADIO + 0x18) = ~0u;
        REG(0xE000E180) = REG(0xE000E184) = ~0u;
        analog(0);
    }
    bt_state = BT_OFF;
}

FAR void bt_start(void) {
    if (running()) {
        return;
    }
    bt_why = 0;
    int any = 0;
    for (int i = 0; i < 6; i++) {
        any |= ADDRESS[i];
    }
    if (!any) {
        failed(1);
        return;
    }
    /* nothing left over from the original: no interrupts, and its clock and switch for the radio on */
    __asm volatile("cpsid i");
    REG(0xE000E180) = REG(0xE000E184) = ~0u;
    REG(0x400E0060) |= 0x800;
    u32 t = 0;
    for (int again = 0; again < 2 && (t < 5 || t > 20); again++) {
        if (again) { /* maybe it sleeps: ask it to wake up */
            REG(0x400E0080) = 1;
            wait_us(20000);
            REG(RADIO + 0x30) &= ~(1u << 31);
        }
        REG(RADIO + 0x0C) = 0;
        REG(RADIO) &= ~0x100u;
        if (cleared(RADIO)) {
            REG(RADIO + 0x18) = ~0u;
            t = radio_time();
            wait_us(3000);
            t = (radio_time() - t) & 0xFFFFFFF; /* 3 ms is 9 or 10 steps of its clock */
        }
    }
    if (t < 5 || t > 20) {
        failed(2);
        return;
    }
    /* the original's five repairs of the ROM point into memory that is ours now */
    REG(0x40001008) &= ~8u;
    REG(0x40008000) = REG(0x40008004) = 0;
    ROM_FIXES = 0;
    REG(0x4000100C) = 8;
    int ok = waited(0xFFFFFFFF, 0);
    REG(0x4000100C) = 1;
    if (!ok || !waited(0x10, 0x10)) {
        failed(4);
        return;
    }

    analog(1);

    /* the ROM's own radio helpers instead of the original's. Not its whole set-up (08016B8C): that also tunes
     * the radio, with slightly other settings than the original, and writes over our notes at 2003FFD0 */
    static const u32 HELPER[][2] = {{0x00, 0x08016B87}, {0x04, 0x08016B89}, {0x14, 0x08016B71},
                                    {0x18, 0x08016B31}, {0x1C, 0x08016B2D}, {0x20, 0x08016B25},
                                    {0x24, 0x08016B29}, {0x28, 0x08016B8B}};
    for (int i = 0; i < 8; i++) {
        REG(0x2003ECE8 + HELPER[i][0]) = HELPER[i][1];
    }
    REG(0x2003EC10) = REG(0x2003EC14) = REG(0x2003EC18) = (u32)no_setting;
    REG(0x2003EC50) = 0;

    /* the same order as in the original */
    ROM_STARTED = 0;
    rom_do(0x08016AA4)();
    u8 *p = pools;
    for (int i = 0; i < 4; i++) {
        ROM_POOL(i, p, POOL_SIZE[i]);
        p += POOL_SIZE[i];
    }
    rom_init(0x080142EC)(0);
    rom_init(0x08015798)(0);
    rom_init(0x08010E62)(0);
    rom_do(0x08010D34)();
    rom_init(0x08025F28)(0);
    rom_init(0x08025F48)(0);
    rom_init(0x08016F34)(0);
    rom_do(0x0800BF88)();
    ROM_STARTED = 1;
    rom_add_task(ME, &TASK);

    begun = now;
    bt_state = BT_STARTING;
    static const u8 ALL[1] = {1};
    ask(RESET, ALL, 1, 1);
    REG(0xE000ED20) |= 0xFF0000; /* bt_events waits for every other interrupt */
    FORGET_INTERRUPT = 1;
    ENABLE_INTERRUPT = 1;
    __asm volatile("cpsie i");
}

/* the radio's interrupt: the ROM does the urgent part, bt_events the rest */
FAR void bt_radio(void) {
    stir();
    ((void (*)(void))0x08025F7B)();
    REG(0xE000ED04) = 1u << 28;
}

/* the original waits this long too */
FAR static int greeting_due(void) {
    return hello && bt_state == BT_CONNECTED && now - hello > 100 && now - hello < 1u << 31;
}

/* Ten seconds after a phone came, as in the original, we ask it to call less often: that saves battery.
   180 to 195 ms, no visits skipped, given up after 5 s. The original asks for 45 ms and skips up to 30, but
   for skipping it repairs the ROM (docs/HARDWARE.md, section 11), and we do not. */
FAR static int calm_due(void) {
    return calm && bt_state == BT_CONNECTED && now - calm > 10000 && now - calm < 1u << 31;
}

FAR void bt_events(void) {
    if (calm_due()) {
        static const u8 PLEASE[14] = {9, 0, 144, 0, 156, 0, 0, 0, 0xF4, 1, 0xFF, 0xFF, 0xFF, 0xFF};
        calm = 0;
        tell(8, ASK_TIMING, PLEASE, 14, 14);
    }
    if (greeting_due()) {
        hello = 0;
        phone_hello();
    }
    if (iphone_due()) {
        iphone_ready();
    }
    if (phone_due()) {
        phone_say();
    }
    for (int i = 0; i < 50 && ROM_EVENTS && running() && !bt_why; i++) {
        rom_one_event();
    }
}

FAR void bt_work(void) {
    if (!running()) {
        return;
    }
    if (ROM_EVENTS || calm_due() || greeting_due() || iphone_due() || phone_due()) {
        REG(0xE000ED04) = 1u << 28;
    }
    if (bt_why) {
        failed(bt_why);
    } else if (bt_state == BT_STARTING && now - begun > 3000) {
        failed(3);
    }
}

SMALL_CODE_END
