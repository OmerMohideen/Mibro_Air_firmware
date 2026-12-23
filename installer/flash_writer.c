/* Puts the self-starting copy into the start chip, or switches back to the original. Runs from RAM, needs
   nothing else in the watch. Order (same as the chip's own update): fill the unused copy B, check it, write
   table 2, check it, and only then mark table 1 as not in use. Copy A (the original firmware) is never erased
   or written: there is no way in change() to reach it. */
typedef unsigned u32;
typedef unsigned char u8;
typedef unsigned short u16;
#include "flash_layout.h"
#define REG(a) (*(volatile u32 *)(a))
#define SF0    0x51000000u
/* 0x494E5354 install, 0x41474149 install again after an interrupted try, 0x554E444F undo, 0x4C4F4F4B look
 * only */
#define CMD  REG(0x2001F000)
#define STEP REG(0x2001F004)
#define DONE REG(0x2001F008) /* 0 busy, 1 good, 2 nothing to do, 0xE0.. stopped */
/* chip id, status bits, copy A, copy B, table 1, table 2, which copy starts, detail */
#define INFO ((volatile u32 *)0x2001F010)
static u32 buf[64] __attribute__((section(".bss"))), work[64];
static int bad;

static u32 left(void) {
    return REG(0xE000E018);
}

static void wait(u32 ticks) {
    while (ticks) {
        u32 n = ticks > 0x700000 ? 0x700000 : ticks, a = left();
        while (((a - left()) & 0xFFFFFF) < n) {
        }
        ticks -= n;
    }
}

static u32 sf(u32 cmd, void *p, u32 how) {
    if (bad) {
        return ~0u;
    }
    REG(0x40000084) &= ~0x80u;
    REG(SF0 + 4) = 1;
    REG(SF0 + 0x10) = cmd;
    REG(SF0 + 0x14) = 0;
    REG(SF0 + 0x20) = (u32)p;
    __asm volatile("dsb");
    REG(SF0 + 0x0C) = how;
    u32 a = left();
    while (!(REG(SF0 + 4) & 1)) {
        if (((a - left()) & 0xFFFFFF) > 0xC00000) {
            bad = 0xE2;
            return ~0u;
        }
    }
    REG(SF0 + 4) = 1;
    __asm volatile("dsb");
    return REG(SF0 + 0x18);
}

static void ready(void) {
    for (int i = 0; i < 4000 && !bad; i++) {
        if (!(sf(0x05000000, 0, 0x1001) & 1)) {
            return;
        }
        wait(64000);
    }
    if (!bad) {
        bad = 0xE3;
    }
}

static void get(u32 at, u32 *p) {
    for (int i = 0; i < 64; i++) {
        p[i] = 0x5A5A5A5A;
    }
    sf(0x0B000000 | at, p, 256 << 16 | 0x2801);
}

static u32 hash(u32 s, const u32 *p, int n) {
    for (int i = 0; i < n; i++) {
        s = (s ^ p[i]) * 16777619u, s ^= s >> 15;
    }
    return s;
}

static u32 sum(u32 at, u32 end) {
    u32 s = 0x1234567;
    for (; at < end && !bad; at += 256) {
        get(at, buf);
        s = hash(s, buf, 64);
    }
    return s;
}

#define B_AT   0x35000u
#define TRY_AT 0x66000u /* an empty block that no copy uses */

static int allowed(u32 at) {
    u32 k = at & ~4095u;
    return k == 0x1000 || k == 0x2000 || (k >= B_AT && k <= 0x61000) || k == TRY_AT;
}

static void change(u32 op, u32 at, const u32 *p) {
    if (bad) {
        return;
    }
    if (!allowed(at) || (op != 0x20 && op != 0x02) || (at & 255)) {
        bad = 0xEF;
        return;
    }
    sf(0x06000000, 0, 0x0802);
    if (!(sf(0x05000000, 0, 0x1001) & 2)) {
        if (!bad) {
            bad = 0xE4;
        }
        return;
    }
    sf(op << 24 | at, (void *)p, op == 0x02 ? 256 << 16 | 0x2002 : 0x2002);
    ready();
}

static int same(u32 at, const u32 *p) {
    get(at, buf);
    for (int i = 0; i < 64; i++) {
        if (buf[i] != p[i]) {
            return 0;
        }
    }
    return !bad;
}

static int blank(u32 at, u32 end) {
    for (; at < end; at += 256) {
        get(at, buf);
        for (int i = 0; i < 64; i++) {
            if (buf[i] != ~0u) {
                return 0;
            }
        }
    }
    return !bad;
}

static void erase(u32 at) {
    if (blank(at, at + 4096)) {
        return;
    }
    change(0x20, at, 0);
    if (!bad && !blank(at, at + 4096)) {
        bad = 0xE5;
    }
}

static void put(u32 at, const u32 *p) {
    change(0x02, at, p);
    if (!bad && !same(at, p)) {
        bad = 0xE6;
    }
}

/* page i of the new copy: the original, four changed words, and the starter behind it */
static void image(u32 i, u32 *p) {
    if (i < 0x2BE00) {
        get(0x3000 + i, p);
    } else {
        for (int k = 0; k < 64; k++) {
            p[k] = ~0u;
        }
    }
    for (int k = 0; k < 64; k++) {
        u32 a = i + k * 4;
        if (a >= 0x2BD58) {
            u32 n = (a - 0x2BD58) / 4;
            p[k] = n < LOADER_WORDS ? LOADER[n] : ~0u;
        }
        for (int q = 0; q < 4; q++) {
            if (PATCH[q].at == a) {
                p[k] = PATCH[q].v;
            }
        }
    }
}

static u32 crc(u32 at, u32 size) {
    u32 c = 0;
    for (u32 i = 0; i < size && !bad; i++) {
        if (!(i & 255)) {
            get(at + i, buf);
        }
        c ^= (u32)((u8 *)buf)[i & 255] << 8;
        for (int k = 0; k < 8; k++) {
            c = c & 0x8000 ? (c << 1 ^ 0x1021) & 0xFFFF : c << 1 & 0xFFFF;
        }
    }
    return c;
}

/* a whole 4 KB table: this page, everything else empty. mark 0: the page with its mark switched off */
static int table(u32 at, const u32 *p, int mark) {
    if (!blank(at, at + 256) || !blank(at + 512, at + 4096)) {
        return 0;
    }
    get(at + 256, buf);
    for (int i = 0; i < 64; i++) {
        if (buf[i] != (i == 63 && !mark ? p[i] & 0xFFFF : p[i])) {
            return 0;
        }
    }
    return !bad;
}

static int new_ok(void) {
    return crc(B_AT, IMG_SIZE) == IMG_CRC;
}

static int old_ok(void) {
    return sum(0x3000, 0x2ED00) == A_HASH && crc(0x3000, 179544) == 0x4DDD;
}

static void look(void) {
    /* 1 the old unused firmware, 2 my copy, 0 something in between */
    INFO[2] = old_ok();
    INFO[3] = new_ok() ? 2 : sum(B_AT, TRY_AT) == B_OLD ? 1 : 0;
    INFO[4] = table(0x1000, T1, 1) ? 1 : table(0x1000, T1, 0) ? 2 : blank(0x1000, 0x2000) ? 3 : 0;
    INFO[5] = table(0x2000, T2OLD, 1) ? 1 : table(0x2000, T2NEW, 1) ? 2 : blank(0x2000, 0x3000) ? 3 : 0;
    get(0x1100, buf);
    u32 m = buf[63] >> 16;
    get(0x2100, buf);
    INFO[6] = m == 0xAA55 ? 1 : buf[63] >> 16 == 0xAA55 ? 2 : 0;
}

static int begin(void) {
    REG(0x400E0024) |= 1u << 27;
    REG(0xE000E180) = REG(0xE000E184) = ~0u;
    REG(0xE000E010) = 0;
    REG(0xE000E014) = 0xFFFFFF;
    REG(0xE000E018) = 0;
    REG(0xE000E010) = 5;
    bad = 0;
    for (int i = 0; i < 12; i++) {
        INFO[i] = 0;
    }
    /* controller switched off: the screen was off */
    if (REG(0x40001010) & 1) {
        return 0xE1;
    }
    wait(6000000);
    /* the original switches this chip's power off when it is not needed: switch it on, the same way the
     * original does */
    REG(0x40000084) &= ~0x80u;
    if (REG(0x400E0018) & 0x10) {
        REG(0x400E0058) |= 0x3F00;
        REG(0x400E0018) &= ~0x10u;
        wait(6000000);
    }
    /* the speed the original uses for this chip */
    REG(SF0 + 8) = 0;
    if (REG(0x2003EB54) && REG(0x2003EB54) < 0x10000) {
        REG(SF0 + 0x28) = REG(0x2003EB54);
        REG(SF0 + 0x2C) = REG(0x2003EB58);
    }
    sf(0xAB000000, 0, 0x0802);
    wait(20000);
    u32 id = INFO[0] = sf(0x9F000000, 0, 0x2001) & 0xFFFFFF;
    if (bad) {
        return bad;
    }
    if ((id & 255) != 0x14 || id >> 16 == 0 || id >> 16 == 255 || id == 0x5E4017) {
        return 0xE7;
    }
    /* write protection is on */
    ready();
    INFO[1] = (sf(0x05000000, 0, 0x1001) & 255) | (sf(0x35000000, 0, 0x1001) & 255) << 8;
    if (bad) {
        return bad;
    }
    if (INFO[1] & 0x407C) {
        return 0xE8;
    }
    /* the original firmware must be there, bit for bit */
    look();
    if (bad) {
        return bad;
    }
    if (!INFO[2]) {
        return 0xE9;
    }
    return 0;
}

static int undo(void);

static int install(int again) {
    /* an older version of my copy is in use: first back to the original, then replace it */
    if (INFO[4] == 2 && INFO[5] == 2 && INFO[3] == 2) {
        return 2;
    }
    if (INFO[4] == 2 || (again && INFO[4] != 1 && INFO[6] != 1)) {
        int u = undo();
        if (u != 1) {
            return u;
        }
        INFO[4] = 1;
        again = 1;
    }
    /* not as in the backup and not my copy: only if the person says an earlier try was interrupted */
    if (INFO[4] != 1) {
        return INFO[6] != 1 ? 0xEB : 0xEA;
    }
    if (!again && ((INFO[5] != 1 && INFO[5] != 2) || INFO[3] == 0 || (INFO[5] == 2 && INFO[3] != 2))) {
        return 0xEB;
    }
    /* practice on the empty block: erase, write, add a mark, erase */
    STEP = 2;
    for (int k = 0; k < 2; k++) {
        change(0x20, TRY_AT, 0);
        if (!bad && !blank(TRY_AT, TRY_AT + 4096)) {
            bad = 0xE5;
        }
        if (k) {
            break;
        }
        for (int i = 0; i < 64; i++) {
            work[i] = 0xA5C30F1Eu * (i + 1);
        }
        work[63] |= 0xFFFF0000;
        put(TRY_AT + 256, work);
        work[63] &= 0xFFFF;
        put(TRY_AT + 256, work);
        if (!bad && !blank(TRY_AT + 512, TRY_AT + 4096)) {
            bad = 0xE5;
        }
    }
    if (bad) {
        return bad;
    }
    STEP = 3;
    for (u32 k = B_AT; k <= 0x61000 && !bad; k += 4096) {
        erase(k);
        INFO[7] = k;
    }
    if (bad) {
        return bad;
    }
    STEP = 4;
    for (u32 i = 0; i < IMG_SIZE && !bad; i += 256) {
        image(i, work);
        put(B_AT + i, work);
        INFO[7] = i;
    }
    if (bad) {
        return bad;
    }
    STEP = 5;
    if (!new_ok()) {
        return 0xEC;
    }
    if (!table(0x2000, T2NEW, 1)) {
        erase(0x2000);
        put(0x2100, T2NEW);
    }
    if (!table(0x2000, T2NEW, 1)) {
        return bad ? bad : 0xED;
    }
    /* everything once more, right before the switch */
    if (!old_ok() || !table(0x1000, T1, 1) || !new_ok()) {
        return bad ? bad : 0xE9;
    }
    STEP = 6;
    for (int i = 0; i < 64; i++) {
        work[i] = T1[i];
    }
    work[63] &= 0xFFFF;
    put(0x1100, work);
    if (!bad && !table(0x1000, T1, 0)) {
        bad = 0xEE;
    }
    return bad ? bad : 1;
}

static int undo(void) {
    if (INFO[4] == 1) {
        return 2;
    }
    STEP = 7;
    change(0x20, 0x1000, 0);
    if (!bad && !blank(0x1000, 0x2000)) {
        bad = 0xE5;
    }
    put(0x1100, T1);
    if (!bad && !table(0x1000, T1, 1)) {
        bad = 0xEE;
    }
    return bad ? bad : 1;
}

__attribute__((used, noinline, noreturn)) void run(void) {
    STEP = 1;
    DONE = 0;
    int r = begin();
    if (!r) {
        r = CMD == 0x494E5354 ? install(0) : CMD == 0x41474149 ? install(1) : CMD == 0x554E444F ? undo() : 1;
    }
    u32 keep[2] = {INFO[0], INFO[1]};
    bad = 0;
    if (r != 0xE1 && r != 0xE2 && r != 0xE7) {
        look();
        INFO[0] = keep[0];
        INFO[1] = keep[1];
    }
    CMD = 0;
    __asm volatile("dsb");
    DONE = r;
    for (;;) {
    }
}

__attribute__((section(".start"), naked, used)) void start(void) {
    __asm volatile("cpsid i\n ldr r0,=0x20030000\n msr msp,r0\n b run");
}
