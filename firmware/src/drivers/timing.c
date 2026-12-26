/* Measuring time with SysTick, waiting, and resting the processor. */
#include "drivers/timing.h"

#include "common.h"
#include "drivers/memory_map.h"
#include "system/clock.h"

SMALL_CODE_BEGIN

u32 last_tick, cycles; /* SysTick: 128 MHz, counts down, wraps after 131 ms */

void time_start(void) {
    REG(0xE000E010) = 0;
    REG(0xE000E014) = 0xFFFFFF;
    REG(0xE000E018) = 0;
    REG(0xE000E010) = 5;
    last_tick = REG(0xE000E018);
}

void time_update(void) {
    u32 n = REG(0xE000E018);
    cycles += (last_tick - n) & 0xFFFFFF;
    last_tick = n;
}

/* rest: the processor stops until the SysTick timer runs out, the same instruction as in the original
   firmware. Tried once after the start; if the chip does not wake up by itself the watch stays awake instead
 */
static int rest_ok;

u32 rested;

/* n processor steps (128 = 1 us) */
static int stop_for(u32 n) {
    /* interrupts still wake the processor, but wait: the SysTick one has no routine of its own */
    u32 mask;
    __asm volatile("mrs %0,primask\n cpsid i" : "=r"(mask));
    time_update();
    REG(0xE000ED10) &= ~4u;
    REG(0xE000E010) = 4;
    REG(0xE000E014) = n - 1;
    REG(0xE000E018) = 0;
    REG(0xE000ED04) = 1u << 25;
    REG(0xE000E010) = 7;
    __asm volatile("dsb\n wfi\n isb");
    int done = REG(0xE000ED04) >> 26 & 1;
    u32 left = REG(0xE000E018), used_ = (done ? n : 0) + n - 1 - left;
    REG(0xE000E010) = 0;
    REG(0xE000ED04) = 1u << 25;
    REG(0xE000E014) = 0xFFFFFF;
    REG(0xE000E018) = 0;
    REG(0xE000E010) = 5;
    last_tick = 0;
    cycles += used_ + 40;
    rested += used_;
    if (!mask) {
        __asm volatile("cpsie i");
    }
    return done && used_ < n + n / 2;
}

void wait_us(int us) {
    u32 a = REG(0xE000E018), n = us * 128;
    while (((a - REG(0xE000E018)) & 0xFFFFFF) < n) {
    }
}

void rest_ms(int ms) {
    while (ms > 0) {
        int k = ms > 100 ? 100 : ms;
        if (rest_ok == 2 && now > 8000) {
            stop_for(k * 128000);
        } else {
            for (int i = 0; i < k; i++) {
                wait_us(1000);
                time_update(); /* SysTick wraps after 131 ms: a longer wait would lose time */
            }
        }
        ms -= k;
    }
}

void rest_try(void) {
    if (rest_ok || now < 1200) {
        return;
    }
    rest_ok = 3;
    REST_LOG[0] = 1;
    __asm volatile("dsb");
    int ok = stop_for(20 * 128000);
    rest_ok = ok ? 2 : 3;
    REST_LOG[0] = rest_ok;
}

u32 us(u32 a) {
    return ((a - REG(0xE000E018)) & 0xFFFFFF) / 128;
}

SMALL_CODE_END
