/* Commands to the 8 MB picture chip. The callers decide which addresses may be written. */
#include "drivers/flash.h"

#include "common.h"
#include "drivers/memory_map.h"
#include "drivers/timing.h"
#include "storage/settings_store.h"

SMALL_CODE_BEGIN

/* where the newest save is (0..31), and its number */
u32 page_[64];

int keep_page = -1, keep_ok;

/* one command to the picture chip; returns the last bits it answered */
u32 sf0(u32 cmd, void *p, u32 how) {
    /* the picture chip's own reading speed */
    if (REG(0x2003EB5C)) {
        REG(SF0 + 0x28) = REG(0x2003EB5C);
        REG(SF0 + 0x2C) = REG(0x2003EB60);
    }
    REG(0x40000084) |= 0x80;
    REG(SF0 + 4) = 1;
    REG(SF0 + 0x10) = cmd;
    REG(SF0 + 0x14) = 0;
    REG(SF0 + 0x20) = (u32)p;
    __asm volatile("dsb");
    REG(SF0 + 0x0C) = how;
    u32 a = REG(0xE000E018);
    while (!(REG(SF0 + 4) & 1)) {
        if (((a - REG(0xE000E018)) & 0xFFFFFF) > 128 * 30000) {
            keep_ok = 0;
            KEEP_LOG[0] = 0x81;
            break;
        }
    }
    REG(SF0 + 4) = 1;
    __asm volatile("dsb");
    a = REG(SF0 + 0x18);
    REG(0x40000084) &= ~0x80u;
    return a;
}

FAR void sf0_ready(void) {
    for (int i = 0; i < 1000 && keep_ok; i++) {
        if (!(sf0(0x05000000, 0, 0x1001) & 1)) {
            return;
        }
        wait_us(500);
    }
    if (keep_ok) {
        keep_ok = 0;
        KEEP_LOG[0] = 0x82;
    }
}

SMALL_CODE_END
