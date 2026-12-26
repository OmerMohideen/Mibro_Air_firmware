/* Both two-wire buses, worked by hand through the pins. */
#include "drivers/i2c.h"

#include "common.h"
#include "drivers/timing.h"

SMALL_CODE_BEGIN

#define PORT1 0x41240000u

#define OUT 0x04

#define DIR_OUT 0x10

#define DIR_IN 0x14

/* both two-wire buses are worked by hand; WIRE chooses: 0 touch (data 30, clock 32), 1 sensors (data 27,
 * clock 26) */
int WIRE;

void sda(int v) {
    u32 b = WIRE ? 1u << 27 : 1u << 30;
    if (v) {
        REG(PORT0 + OUT) |= b;
    } else {
        REG(PORT0 + OUT) &= ~b;
    }
}

void scl(int v) {
    u32 p = WIRE ? PORT0 : PORT1, b = WIRE ? 1u << 26 : 1;
    int t = WIRE ? 1 : 3;
    wait_us(t);
    if (v) {
        REG(p + OUT) |= b;
    } else {
        REG(p + OUT) &= ~b;
    }
    wait_us(t);
}

void sda_out(int o) {
    REG(PORT0 + (o ? DIR_OUT : DIR_IN)) = WIRE ? 1u << 27 : 1u << 30;
}

int sda_in(void) {
    return REG(PORT0) >> (WIRE ? 27 : 30) & 1;
}

void scl_out(void) {
    if (WIRE) {
        REG(PORT0 + DIR_OUT) = 1u << 26;
    } else {
        REG(PORT1 + DIR_OUT) = 1;
    }
}

void bus_start(void) {
    sda(1);
    sda_out(1);
    scl_out();
    scl(1);
    sda(0);
    scl(0);
}

void bus_stop(void) {
    sda(0);
    sda_out(1);
    scl(1);
    sda(1);
    wait_us(3);
}

/* returns 1 if the chip answered */
int bus_write(u32 b) {
    for (int i = 7; i >= 0; i--) {
        sda(b >> i & 1);
        sda_out(1);
        scl(1);
        scl(0);
    }
    sda_out(0);
    scl(1);
    int ok = !sda_in();
    scl(0);
    return ok;
}

/* sensors: read n registers in a row. Each one is asked for by itself, as the original does */
int bus_get(int chip, int reg, u8 *to, int n) {
    int ok = 1;
    WIRE = 1;
    for (int k = 0; k < n && ok; k++) {
        bus_start();
        ok = bus_write(chip * 2) && bus_write(reg + k);
        if (ok) {
            bus_start();
            ok = bus_write(chip * 2 + 1);
        }
        if (ok) {
            int v = 0;
            sda_out(0);
            for (int i = 0; i < 8; i++) {
                scl(1);
                v = v << 1 | sda_in();
                scl(0);
            }
            to[k] = v;
            sda(1);
            sda_out(1);
            scl(1);
            scl(0);
        }
        bus_stop();
    }
    WIRE = 0;
    return ok;
}

int bus_put(int chip, int reg, int v) {
    int ok;
    WIRE = 1;
    bus_start();
    ok = bus_write(chip * 2) && bus_write(reg) && bus_write(v);
    bus_stop();
    WIRE = 0;
    return ok;
}

SMALL_CODE_END
