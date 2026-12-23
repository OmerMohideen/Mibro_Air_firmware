/* Switching off, restarting, and what to do after a crash. */
#include "drivers/power.h"

#include "apps/settings.h"
#include "common.h"
#include "drivers/memory_map.h"
#include "storage/settings_store.h"
#include "storage/system_store.h"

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
    for (u32 a = 0; a < 0x2BD58; a += 4096) {
        u32 n = 0x2BD58 - a;
        start_chip(0x3000 + a, 0x20000000 + a, n > 4096 ? 4096 : n);
    }
    if (put_hash(0x1234567, (u32 *)0x20000000, 0x2BD00 / 4) == ORIGINAL_HASH) {
        REG(0xE000E010) = 0;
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

__attribute__((section(".vec"), used)) static void (*const VECTORS[16])(void) = {(void (*)(void))0x20038AF0,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash,
                                                                                 crash};

SMALL_CODE_END
