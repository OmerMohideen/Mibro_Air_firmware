/* Every fixed address: registers of the chip, routines of the original firmware, and memory shared with the
 * PC scripts. */
#pragma once

#include "common.h"

#define MOTION          0x19
#define PULSE           0x38
#define START_SECONDS   REG(0x20037C00)
#define START_DATE      REG(0x20037C04)
#define FIRMWARE_MV     REG(0x20037C08) /* battery, as the original firmware last measured it */
#define fw_set_callback ((void (*)(u32, void *))0x26D75)
#define fw_open         ((void (*)(u32))0x26F51)
#define fw_enable       ((void (*)(u32, u32))0x26DDD)

/* pictures drawn, then microseconds: drawing, sending, touch */
#define SPEED_LOG ((volatile u32 *)0x20037C10)

/* [0] answers, [1] last finger/x/y: for checking with J-Link */
#define TOUCH_LOG ((volatile u32 *)0x20037C20)

/* [0] 1 = trying, 2 = works, 3 = does not; [1] resting now, tenths of a percent */
#define REST_LOG ((volatile u32 *)0x20037C90)

/* choose what a pin does; this routine is in the chip itself */
#define rom_pin ((void (*)(int, int))0x08007001)

/* [0] 1 = read, 2 = nothing saved yet, 3 = saving works, 0x80.. = problem; [1] number of the last save */
#define KEEP_LOG ((volatile u32 *)0x20037C98)

/* the PC script puts SAVE here only if the person agreed */
#define KEEP_ALLOWED (REG(0x20037C8C) == 0x53415645)

#define STORE_KEY REG(0x20037CA0)

/* 1 = stored and checked, 0xE0.. = problem; number of this copy */
#define STORE_LOG ((volatile u32 *)0x20037CA4)

#define TRIES REG(0x2003FFF0) /* the loader counts starts here; 20 seconds of running clears it */

/* memory that a restart does not clear: time record 0..5, crash place 6, crash count 7, tries 8, wish for the
 * original 9 */
#define KEPT ((volatile u32 *)0x2003FFD0)

/* screen mode, and a mark that says this system is running: an update needs both */
#define MINE ((volatile u32 *)0x20037CB0)

#define CAL_LOG ((volatile int *)0x20037C40) /* five raw taps, state, correction x1000 */

/* motion sensor found, my battery mV, charger register, pulse sensor chip number */
#define PART_LOG ((volatile u32 *)0x20037C30)
