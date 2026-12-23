/* Measuring time with SysTick, waiting, and resting the processor. */
#pragma once

#include "common.h"

extern u32 last_tick;
extern u32 cycles;

void time_start(void);

void time_update(void);

extern u32 rested;

void wait_us(int us);

void rest_ms(int ms);

void rest_try(void);

u32 us(u32 a);
