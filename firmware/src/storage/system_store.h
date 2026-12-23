/* Keeping a copy of this system in the picture chip, so the watch can start it without the PC.
   Two places of 128 KB in the unused part of the chip. Written only if the PC script put STOR at 0x20037CA0.
 */
#pragma once

#include "common.h"

u32 put_hash(u32 h, const u32 *p, int n);

void store_self(void);
