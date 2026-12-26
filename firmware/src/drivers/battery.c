/* Measuring the battery, and noticing the charger. */
#include "drivers/battery.h"

#include "common.h"
#include "drivers/bluetooth.h"
#include "drivers/memory_map.h"
#include "drivers/timing.h"
#include "system/state.h"

SMALL_CODE_BEGIN

int plugged(void) {
    return REG(0x40000040) >> 2 & 1;
}

#define ADC(x) REG(0x400A2000 + (x))

int battery_mine;

FAR void analog_clock(int on) {
    REG(0x40001074) = !on;
    REG(0x4000107C) = !on;
    do {
        REG(0x4000100C) = 8;
    } while (REG(0x4000100C));
    REG(0x4000100C) = 3;
    u32 a = REG(0xE000E018);
    while (!(REG(0x4000100C) >> 4 & 1) && ((a - REG(0xE000E018)) & 0xFFFFFF) < 128000) {
    }
}

/* channel 10, the same steps as the original firmware */
int battery_raw(void) {
    static int bad;
    rom_pin(7, 0xD0);
    analog_clock(1);
    REG(0x400A00D0) |= 1;
    wait_us(300);
    for (int i = 0; i < 33; i++) {
        ADC(0x100 + i / 3 * 0x100 + i % 3 * 4) = i < 9 || (i > 26 && i < 30) ? 0
                                                 : i > 17 && i < 27          ? 0x0A000A00
                                                                             : 0x08000800;
    }
    REG(0xE000E180) = 1 << 12;
    wait_us(50);
    ADC(0x18) &= ~0x3FFEu;
    ADC(0x10) = 0x10;
    ADC(4) = 0;
    ADC(0) = 0x1FFFF;
    ADC(0x14) = (ADC(0x14) & ~0xD1F7Au) | 2;
    ADC(0x18) = (ADC(0x18) & 0xFFFF) | 0x10000;
    ADC(0xC00) = (ADC(0xC00) & ~0x21u) | 1;
    ADC(0) = 0x1FFFF;
    ADC(0xC00) |= 1;
    ADC(0x18) = (ADC(0x18) & ~0x3FFEu) | 0x800;
    ADC(0x58) = (ADC(0x58) & ~0xF00033FFu) | 0x2000000C;
    ADC(0xC0) = (ADC(0xC0) & ~0xFFu) | 0xF5;
    ADC(0) |= 1u << 10;
    int sum = 0, n = 0;
    for (int i = -10; i < 10; i++) {
        ADC(0x10) = 1;
        u32 a = REG(0xE000E018);
        while (!(ADC(0) >> 10 & 1) && ((a - REG(0xE000E018)) & 0xFFFFFF) < 128 * 3000) {
        }
        if (!(ADC(0) >> 10 & 1)) {
            break;
        }
        ADC(0) = ADC(0);
        if (i >= 0) {
            sum += (short)ADC(0x98);
            n++;
        }
    }
    ADC(4) &= ~(1u << 10);
    ADC(0x18) &= ~0x800u;
    TOUCH_LOG[2] = n ? sum / n : -1;
    TOUCH_LOG[3] = ADC(0);
    REG(0x400A00D0) &= ~1u;
    /* the radio still needs it: without this clock its adverts never leave the watch */
    analog_clock(bt_state != BT_OFF && bt_state != BT_FAILED);
    int v = n ? ((sum / n * 25) >> 6) * 4 + 70 : -1;
    battery_mine = v;
    int f = FIRMWARE_MV & 0xFFFF;
    /* this chip's own correction: match what the original firmware measured just before */
    static int gain;
    if (!gain && v > 2500 && v < 5500) {
        gain = f > 2500 && f < 5500 ? f * 1024 / v : 1024;
        if (gain < 870 || gain > 1180) {
            gain = 1024;
        }
    }
    if (v > 0 && gain) {
        v = v * gain >> 10;
    }

    if (v > 2500 && v < 5500 && bad != 1 && f > 2500 && f < 5500 && (v - f > 600 || f - v > 600)) {
        v = -1;
    } else if (v > 2500 && v < 5500) {
        bad = 1;
    }
    volts_old = v < 2500 || v > 5500;
    return !volts_old ? v : bad == 1 ? -1 : f > 2500 && f < 5500 ? f : -1;
}

SMALL_CODE_END
