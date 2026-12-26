/* Switching off, restarting, and what to do after a crash. */
#pragma once

#include "common.h"

#define CLOCK32 REG(0x400E00D4) /* counts on through restarts */

__attribute__((noreturn)) void leave(int how);
void watchdog_start(void);
void watchdog_feed(void);
