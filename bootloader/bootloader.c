/* Starts my own watch system from the picture chip once the original firmware is up.
   Reads only: this program has no erase or write command for any flash chip. Hold the side button for 6
   seconds while the original is on the screen to stay in it. */
typedef unsigned u32;
typedef unsigned char u8;
#define REG(a) (*(volatile u32 *)(a))
#define SF0    0x51000000u
/* part of the copied program, so it is 0 at every start */
__attribute__((section(".vars"), used)) static volatile u32 V[4] = {0, 0, 0, 0};
__attribute__((section(".data.v2"), used)) static volatile u32 V2[4] = {0, 0, 0, 0};
/* 0 waiting, 1 button: original stays, 2 too many failed starts, 3 no good copy found, 4 started */
#define STATE V[0]
#define SINCE V[1]
#define SEEN  V[2]
#define WHY   V[3]
#define HELD  V2[0]
#define FAILS V2[1]
#define TRIES REG(0x2003FFF0)
#define WISH  REG(0x2003FFF4) /* chosen in the power menu: the original, once */
#define BUF   ((u32 *)0x2003E600)
/* the slow clock, about 33 counts a millisecond. It always runs; the processor's own counter only runs while
 * a debugger is connected */
#define CLOCK REG(0x400E00D4)

__attribute__((noinline)) static int sf0(u32 cmd, void *p, u32 how) {
    REG(0x40000084) |= 0x80;
    REG(SF0 + 4) = 1;
    REG(SF0 + 0x10) = cmd;
    REG(SF0 + 0x14) = 0;
    REG(SF0 + 0x20) = (u32)p;
    __asm volatile("dsb");
    REG(SF0 + 0x0C) = how;
    u32 a = CLOCK;
    while (!(REG(SF0 + 4) & 1)) {
        if (CLOCK - a > 1200) {
            WHY = 1;
            REG(0x40000084) &= ~0x80u;
            return 0;
        }
    }
    REG(SF0 + 4) = 1;
    __asm volatile("dsb");
    u32 v = REG(SF0 + 0x18);
    REG(0x40000084) &= ~0x80u;
    return v | 0x1000000;
}

__attribute__((noinline)) static u32 hash(u32 h, const volatile u32 *p, int n) {
    for (int i = 0; i < n; i++) {
        h = (h ^ p[i]) * 16777619u, h ^= h >> 15;
    }
    return h;
}

__attribute__((noinline)) static int fetch(u32 at, void *to) {
    return sf0(0x0B000000 | at, to, 256 << 16 | 0x2801);
}

__attribute__((noinline)) static int header(u32 at) {
    return fetch(at, BUF) && BUF[0] == 0x534F494D && BUF[2] == 3 && BUF[63] == hash(0x1234567, BUF, 63);
}

static int fits(u32 to, u32 len) {
    return !(to & 3) && !(len & 3) && len &&
           ((to >= 0x20000400 && to + len <= 0x20028C00 && len < 0x28800) ||
            (to >= 0x20028C00 && to + len <= 0x20035600 && len < 0xCA00) ||
            (to >= 0x20038B00 && to + len <= 0x2003DD00 && len < 0x5200));
}

/* everything is read and checked before anything is replaced */
static int good(u32 at) {
    u32 t[3], n[3], h[3], q;
    if (!header(at) || BUF[3] != 0x20028C00) {
        return 0;
    }
    for (int k = 0; k < 3; k++) {
        t[k] = BUF[4 + k * 3];
        n[k] = BUF[5 + k * 3];
        h[k] = BUF[6 + k * 3];
        if (!fits(t[k], n[k])) {
            return 0;
        }
    }
    q = at + 256;
    for (int k = 0; k < 3; k++) {
        u32 s = 0x1234567;
        for (u32 i = 0; i < n[k]; i += 256, q += 256) {
            u32 m = n[k] - i;
            if (m > 256) {
                m = 256;
            }
            if (!fetch(q, BUF)) {
                return 0;
            }
            s = hash(s, BUF, m / 4);
        }
        if (s != h[k]) {
            return 0;
        }
    }
    return 1;
}

static void wait(u32 us) {
    u32 a = CLOCK, n = us / 30 + 2;
    while (CLOCK - a < n) {
    }
}

__attribute__((noreturn)) static void launch(u32 at) {
    u32 mv = REG(0x2002B358), b0 = REG(0x20035004), b1 = REG(0x20035008), b2 = REG(0x2003500C), t[3], n[3],
        h[3], q;
    /* watchdog paused, original stopped, last screen transfer finished */
    REG(0x400E0024) |= 1u << 27;
    REG(0xE000E180) = REG(0xE000E184) = ~0u;
    REG(0xE000E010) = 0;
    REG(0xE000ED04) = 0x0A000000;
    REG(0xE000E280) = REG(0xE000E284) = ~0u;
    wait(60000);
    for (int i = 0; i < 20 && !header(at); i++) {
    }
    for (int k = 0; k < 3; k++) {
        t[k] = BUF[4 + k * 3];
        n[k] = BUF[5 + k * 3];
        h[k] = BUF[6 + k * 3];
    }
    q = at + 256;
    for (int k = 0; k < 3; k++) {
        for (int again = 0;; again++) {
            u32 p = q;
            for (u32 i = 0; i < n[k]; i += 256, p += 256) {
                u32 m = n[k] - i;
                if (m > 256) {
                    m = 256;
                }
                fetch(p, BUF);
                for (u32 j = 0; j < m / 4; j++) {
                    REG(t[k] + i + j * 4) = BUF[j];
                }
            }
            /* checked once more in its final place; if it stays wrong, switch the watch off */
            if (hash(0x1234567, (volatile u32 *)t[k], n[k] / 4) == h[k]) {
                break;
            }
            if (again == 4) {
                REG(0x400E0018) |= 1;
                for (;;) {
                }
            }
        }
        q += (n[k] + 255) & ~255u;
    }
    for (u32 a = 0x20037C00; a < 0x20037CC0; a += 4) {
        REG(a) = 0;
    }
    REG(0x20037C00) = ~0u;
    REG(0x20037C08) = mv;
    REG(0x20037C80) = b0;
    REG(0x20037C84) = b1;
    REG(0x20037C88) = b2;
    REG(0x20037C8C) = 0x53415645;
    STATE = 4;
    __asm volatile("dsb\n isb\n msr msp,%0\n bx %1" ::"r"(0x20038AF0), "r"(0x20028C01));
    __builtin_unreachable();
}

/* stands where the main loop called its work function */
__attribute__((section(".first"), used)) void hook(void) {
    ((void (*)(void))0x257DD)();
    if (STATE) {
        return;
    }
    /* a real power on: what memory still holds from before does not count */
    if (REG(0x400E00EC) & 0x40) {
        REG(0x400E00EC) &= ~0x40u;
        TRIES = 0;
        WISH = 0;
    }
    if (WISH == 0x4F524947) {
        STATE = 1;
        TRIES = 0;
        WISH = 0;
        return;
    }
    /* the button also switches the watch on, so only a long hold, 6 seconds, means: stay in the original */
    if (!(REG(0x41200000) >> 5 & 1)) {
        if (!HELD) {
            HELD = CLOCK | 1;
        } else if (CLOCK - HELD > 6 * 32768u) {
            STATE = 1;
            TRIES = 0;
        }
        return;
    }
    HELD = 0;
    if ((TRIES & 0xFFFF0000) != 0x54520000) {
        TRIES = 0x54520000;
    }
    u32 mv = REG(0x2002B358);
    int ready = (REG(0x2002B08C) & 255) == 1 && REG(0x2002BD0C) >> 24 == 0 && (REG(0x2002BD10) & 255) == 1 &&
                mv > 2500 && mv < 5000;
    if (!ready) {
        SEEN = 0;
        return;
    }
    if (!SEEN) {
        SEEN = 1;
        SINCE = CLOCK;
        return;
    }
    if (CLOCK - SINCE < 65536u) {
        return;
    }
    if ((TRIES & 0xFFFF) >= 3) {
        STATE = 2;
        TRIES = 0;
        return;
    }
    u32 mask;
    __asm volatile("mrs %0,primask\n cpsid i" : "=r"(mask));
    /* the original is fetching a picture at this moment: let it finish and come back */
    if ((REG(0x40001010) & 1) || ((REG(SF0 + 8) & 1) && CLOCK - SINCE < 7 * 32768u)) {
        if (!mask) {
            __asm volatile("cpsie i");
        }
        return;
    }
    if (REG(SF0 + 8) & 1) {
        u32 a = CLOCK;
        while (!(REG(SF0 + 4) & 1) && CLOCK - a < 1600) {
        }
        REG(SF0 + 4) = 1;
        REG(SF0 + 8) = 0;
    }
    /* the reading speed that the original uses for the picture chip */
    u32 c0 = REG(SF0 + 0x28), c1 = REG(SF0 + 0x2C);
    if (REG(0x2003EB5C)) {
        REG(SF0 + 0x28) = REG(0x2003EB5C);
        REG(SF0 + 0x2C) = REG(0x2003EB60);
    }
    sf0(0xAB000000, 0, 0x0802);
    wait(100);
    WHY = 0;
    int pick = -1;
    u32 no[2] = {0, 0};
    if ((sf0(0x9F000000, 0, 0x2001) & 0xFFFFFF) == 0x5E4017) {
        for (int k = 0; k < 2; k++) {
            if (header(0x750000 + k * 0x20000)) {
                no[k] = BUF[1];
            }
        }
        int f = no[1] > no[0];
        for (int k = 0; k < 2 && pick < 0; k++, f = !f) {
            if (no[f] && good(0x750000 + f * 0x20000)) {
                pick = f;
            }
        }
    } else {
        WHY = 2;
    }
    if (pick >= 0) {
        TRIES++;
        launch(0x750000 + pick * 0x20000);
    }
    /* try again in 2 seconds, six times */
    REG(SF0 + 0x28) = c0;
    REG(SF0 + 0x2C) = c1;
    if (++FAILS < 6) {
        SINCE = CLOCK;
    } else {
        STATE = 3;
    }
    if (!mask) {
        __asm volatile("cpsie i");
    }
}
