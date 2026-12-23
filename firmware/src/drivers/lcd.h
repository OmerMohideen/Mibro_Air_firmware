/* The screen: the same register steps as the original firmware, but the chip sends one strip from memory
   by itself while the next one is being copied. */
#pragma once

#include "common.h"

#define SF1 0x61000000u
extern u32 pixel_mode;
extern u32 command_mode;

void lcd_wait(void);

void lcd_window(u32 cmd, int a, int b);

/* send what changed: strips of ten rows, only the changed columns */
void lcd_picture(void);

void lcd_command(u32 c);

/* must come before new pixels are sent */
void lcd_wake(void);
