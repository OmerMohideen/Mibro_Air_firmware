/* Switching off, restarting, and what to do after a crash. */
#include "drivers/power.h"

#include "apps/settings.h"
#include "common.h"
#include "drivers/bluetooth.h"
#include "drivers/memory_map.h"
#include "storage/settings_store.h"
#include "storage/system_store.h"
#include "system/clock.h"

SMALL_CODE_BEGIN

#define ORIGINAL_HASH 0xc4ee755cu

/* reads only */
FAR static void start_chip(u32 at, u32 to, u32 n) {
    REG(0x40000084) &= ~0x80u;
    REG(SF0 + 4) = 1;
    REG(SF0 + 0x10) = 0x0B000000 | at;
    REG(SF0 + 0x14) = 0;
    REG(SF0 + 0x20) = to;
    __asm volatile("dsb");
    REG(SF0 + 0x0C) = n << 16 | 0x2801;
    for (int i = 0; i < 4000000 && !(REG(SF0 + 4) & 1); i++) {
    }
    REG(SF0 + 4) = 1;
    __asm volatile("dsb");
}

/* tells the clock block about new settings and waits until it has them */
FAR static void clocks_apply(u32 how, u32 ready) {
    for (int i = 0; i < 100000 && REG(0x4000100C); i++) {
        REG(0x4000100C) = 8;
    }
    REG(0x4000100C) = how;
    for (int i = 0; i < 100000 && !(REG(0x4000100C) & ready); i++) {
    }
}

/* Restarts the chip without the original: the same steps in the same order. The fast clock goes off, the
 * memory cache is emptied, the reason is noted, and then the processor resets. The chip's ROM loads the start
 * program again. Comes back only if it did not work. */
FAR static void restart(void) {
    REG(0x400E00EC) &= ~3u;
    REG(0x400E00EC) &= ~0x38u;
    u32 fast = REG(0x40001074), fast2 = REG(0x4000107C);
    if (fast) {
        REG(0x40001074) = fast & ~1u;
        clocks_apply(1, 0x10);
    }
    if (!(REG(0x400E0064) & 0x1000) && !(REG(0x400A0188) & 1)) {
        REG(0x400E0050) &= ~0x2000000u;
        REG(0x400A018C) &= ~0x30u;
        for (volatile int i = 0; i < 20000; i++) {
        }
        REG(0x400E0024) |= 0x1000000;
        for (int i = 0; i < 1000000 && !(REG(0x40001070) & 1); i++) {
        }
        REG(0x400A0188) |= 7;
        REG(0x400E006C) = 0x52200000;
        REG(0x400E006C) = 0x52280000;
        REG(0x400E0070) = 0x5200;
    }
    if (fast | fast2) {
        REG(0x40001074) = fast;
        REG(0x4000107C) = fast2;
        clocks_apply(3, 0x30);
    }
    REG(0xE0042004) = 1;
    REG(0xE0042008) = 0;
    for (int i = 0; i < 100000 && REG(0xE004200C) & 1; i++) {
    }
    REG(0xE0042020) = 1;
    REG(0x400E00EC) |= 8;
    REG(0x400E00F8) &= ~1u;
    REG(0x400E003C) |= 0x20;
    REG(0x400E003C) = (REG(0x400E003C) & ~0xFu) | 1;
    REG(0x400E00EC) |= 0x80;
    __asm volatile("dsb");
    REG(0xE000ED0C) = (REG(0xE000ED0C) & 0x700) | 0x05FA0001;
    for (volatile int i = 0; i < 5000000; i++) {
    }
}

/* The watchdog restarts the chip when nobody feeds it for 16 seconds. The original uses the same routine of
   the ROM. J-Link scripts and leave() pause it first (bit 27 of 400E0024). */
#define DOG_SECONDS 16

FAR void watchdog_start(void) {
    ((void (*)(int))0x0800B165)(DOG_SECONDS);
}

/* Once a second, with the ROM's own routine, as the original does. Writing the number (400F0018) is not
 * enough: only bit 3 of 400F0014 puts it in the counter (400F001C). */
FAR void watchdog_feed(void) {
    static u32 at;
    if (now - at >= 1000) {
        at = now;
        ((void (*)(void))0x0800B129)();
    }
}

FAR __attribute__((noreturn)) void leave(int how) {
    /* chosen by hand: not a failed start */
    __asm volatile("cpsid i");
    REG(0x400E0024) |= 1u << 27;
    if (leave_to) {
        TRIES = 0;
    }
    if (how == 3) {
        KEPT[9] = 0x4F524947;
    }
    /* still here (on a charger, maybe): dark until the button is held */
    if (how == 1) {
        REG(0x400E0018) |= 1;
        for (volatile int i = 0; i < 20000000; i++) {
        }
        for (int h = 0; h < 40;) {
            h = REG(0x41200000) >> 5 & 1 ? 0 : h + 1;
            for (volatile int i = 0; i < 200000; i++) {
            }
        }
    }
    /* the original switches this chip's power off when it is not needed */
    if (REG(0x400E0018) & 0x10) {
        REG(0x400E0058) |= 0x3F00;
        REG(0x400E0018) &= ~0x10u;
        for (volatile int i = 0; i < 500000; i++) {
        }
    }
    if (REG(0x2003EB54)) {
        REG(SF0 + 0x28) = REG(0x2003EB54);
        REG(SF0 + 0x2C) = REG(0x2003EB58);
    }
    /* wake the chip, in case it sleeps */
    REG(0x40000084) &= ~0x80u;
    REG(SF0 + 4) = 1;
    REG(SF0 + 0x10) = 0xAB000000;
    REG(SF0 + 0x14) = 0;
    REG(SF0 + 0x20) = 0;
    __asm volatile("dsb");
    REG(SF0 + 0x0C) = 0x0802;
    for (volatile int i = 0; i < 20000; i++) {
    }
    REG(0xE000E010) = 0;
    REG(0x400E0024) &= ~(1u << 27);
    restart();
    /* still here: the old way, with the original's own routine */
    REG(0x400E0024) |= 1u << 27;
    for (u32 a = 0; a < 0x2BD58; a += 4096) {
        u32 n = 0x2BD58 - a;
        start_chip(0x3000 + a, 0x20000000 + a, n > 4096 ? 4096 : n);
    }
    if (put_hash(0x1234567, (u32 *)0x20000000, 0x2BD00 / 4) == ORIGINAL_HASH) {
        REG(0x400E0024) &= ~(1u << 27);
        __asm volatile("dsb\n isb");
        ((void (*)(void))0x20023E29)();
    }
    REG(0x400E0018) |= 1;
    for (;;) {
    }
}

FAR __attribute__((used, noreturn)) static void crash(void) {
    u32 *f;
    __asm volatile("mov %0,sp" : "=r"(f));
    KEPT[7] = (KEPT[7] >> 16 == 0x4352 ? KEPT[7] : 0x43520000) + 1;
    KEPT[6] = REG(0xE000ED28);
    leave(2);
}

/* The interrupt table: 16 of the processor, then 48 of the chip. Bluetooth uses three: the radio (0), its
 * slow timer (7) and the lowest one of the processor (14). Anything else is not expected and counts as a
 * crash. */
__attribute__((section(".vec"), used)) static void (*const VECTORS[64])(void) = {
    (void (*)(void))0x20038AF0,
    [1 ... 13] = crash,
    [14] = bt_events,
    [15] = crash,
    [16] = bt_radio,
    [17 ... 22] = crash,
    [23] = (void (*)(void))0x08007F45,
    [24 ... 63] = crash,
};

SMALL_CODE_END
