/* The touch chip (CST716). */
#include "drivers/touch.h"

#include "common.h"
#include "drivers/i2c.h"
#include "drivers/memory_map.h"

SMALL_CODE_BEGIN

/* one register, or -1 if the chip is asleep */
static int touch_reg(int reg) {
    int v = -1;
    bus_start();
    if (bus_write(0x2A) && bus_write(reg)) {
        bus_start();
        if (bus_write(0x2B)) {
            v = 0;
            sda_out(0);
            for (int i = 0; i < 8; i++) {
                scl(1);
                v = v << 1 | sda_in();
                scl(0);
            }
            sda(1);
            sda_out(1);
            scl(1);
            scl(0);
        }
    }
    bus_stop();
    return v;
}

int read_touch(int *x, int *y) {
    int n = touch_reg(2);
    if (n < 0) {
        return 0;
    }
    TOUCH_LOG[0]++;
    n &= 15;
    if (n < 1 || n > 2) {
        return 0;
    }
    int a = touch_reg(4), b = touch_reg(6);
    if (a < 0 || b < 0 || a > 240 || b > 240) {
        return 0;
    }
    TOUCH_LOG[1] = (u32)n << 16 | a << 8 | b;
    *x = a;
    *y = b;
    return 1;
}

SMALL_CODE_END
