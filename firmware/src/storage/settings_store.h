/* Keeping settings and counts through a power off: two 4 KB blocks in the unused end of the picture chip.
   The chip the watch starts from is never written. The only addresses allowed are KEEP_AT..KEEP_AT+8191. */
#pragma once

#include "common.h"

#define SF0 0x51000000u
extern int *const KEEP[30];

u32 keep_today(void);

/* the next empty page; when a block is full the other, older one is cleared */
void keep_save(void);

extern int lost;

void keep_load(void);

/* save shortly after the start, when the screen dims, and every 10 minutes in between */
void keep_tick(void);
