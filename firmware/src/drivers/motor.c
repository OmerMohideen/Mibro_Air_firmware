/* The vibration motor. */
#include "drivers/motor.h"

#include "common.h"
#include "drivers/memory_map.h"

SMALL_CODE_BEGIN

#define TIMER_MOTOR 0x400C0000u

#define REG16(a) (*(volatile u16 *)(a))

/* the motor's timer gets the same settings as the running backlight timer */
void motor_setup(void) {
    u32 m = TIMER_MOTOR, b = TIMER_LIGHT;
    rom_pin(36, 0x28);
    REG(0x40001014) |= 0x10;
    REG(0x40001014) &= ~1u;
    do {
        REG(0x4000100C) = 8;
    } while (REG(0x4000100C));
    REG(0x4000100C) = 1;
    while (!(REG(0x4000100C) >> 4 & 1)) {
    }
    REG16(m + 0x0C) = 0;
    REG16(m) = 0x80;
    REG16(m + 0x18) = 0x6868;
    REG16(m + 0x1C) = 0x6868;
    REG16(m + 0x28) = REG16(b + 0x28);
    REG(m + 0x2C) = REG(b + 0x2C);
    REG(m + 0x34) = 0;
    REG16(m + 0x20) = REG16(b + 0x20);
    REG16(m + 0x10) = 0;
    REG16(m + 0x14) |= 1;
    REG(m + 0x24) = 0;
    REG16(m + 4) = 0;
    REG16(m + 0x10) = 0;
    REG16(m + 0x44) = REG16(b + 0x44);
    REG16(m) |= 1;
}

void motor(int p) {
    REG(TIMER_MOTOR + 0x34) = p;
}

SMALL_CODE_END
