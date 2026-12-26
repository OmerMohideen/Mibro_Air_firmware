/* Types and compiler helpers used by every part of the system. */
#pragma once

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

/* A hardware register, or any other fixed address. */
#define REG(a) (*(volatile u32 *)(a))

/* Where code goes. The main code area is nearly full, so slow functions move out of it:
     COLD  into the data area
     FAR   into the third memory area, freed by the parked firmware (FAR_DATA: the same for variables)
   Everything between SMALL_CODE_BEGIN and SMALL_CODE_END is built for size instead of speed.
   On the PC (tests/simulator.c, built with gcc) all of these do nothing. */
#ifdef __clang__
#define COLD             __attribute__((section(".cold"), noinline, minsize))
#define FAR              __attribute__((section(".far"), noinline, minsize))
#define FAR_DATA         __attribute__((section(".far.data")))
#define UNCLEARED        __attribute__((section(".kept.more"))) /* starts with anything in it */
#define SMALL_CODE_BEGIN _Pragma("clang attribute push(__attribute__((minsize)), apply_to = function)")
#define SMALL_CODE_END   _Pragma("clang attribute pop")
#else
#define COLD
#define FAR
#define FAR_DATA
#define UNCLEARED
#define SMALL_CODE_BEGIN
#define SMALL_CODE_END
#endif
