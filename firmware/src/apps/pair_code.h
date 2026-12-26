/* The square code that the phone app scans to find this watch. */
#pragma once

#include "common.h"

#define CODE_SIZE 29

/* one word per row, bit 0 = left, 1 = black */
extern u32 pair_code[CODE_SIZE];

/* fills pair_code. The address has its last byte first, as the chip keeps it */
void make_pair_code(const volatile u8 *address);
