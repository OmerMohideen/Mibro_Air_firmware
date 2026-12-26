/* The screen: the same register steps as the original firmware, but the chip sends one strip from memory
   by itself while the next one is being copied. */
#include "drivers/lcd.h"

#include "common.h"
#include "drivers/backlight.h"
#include "drivers/timing.h"
#include "gfx/drawing.h"
#include "ui/render.h"

SMALL_CODE_BEGIN

/* my own screen driver: the same register steps as the original firmware, but the chip sends one strip
   from memory by itself while the next one is being copied */
u32 pixel_mode, command_mode;

static int sending;

static u32 band[24];

u16 *const STRIP[2] = {(u16 *)0x20035600, (u16 *)0x200368C0};

void lcd_wait(void) {
    if (sending) {
        while (!(REG(SF1 + 4) & 1)) {
        }
        REG(SF1 + 4) = 1;
        sending = 0;
    }
}

static void lcd_send(u32 first, const void *data, u32 n) {
    REG(SF1 + 0x10) = first;
    REG(SF1 + 0x20) = (u32)data;
    REG(SF1 + 0x0C) = n << 16 | 0x0902;
    sending = 1;
}

void lcd_window(u32 cmd, int a, int b) {
    static u8 p[4];
    lcd_wait();
    REG(SF1 + 0x28) = command_mode;
    p[0] = 0;
    p[1] = a;
    p[2] = 0;
    p[3] = b;
    __asm volatile("dsb");
    lcd_send(cmd << 24, p, 4);
    lcd_wait();
    REG(SF1 + 0x28) = pixel_mode;
}

SMALL_CODE_END

/* send what changed: strips of ten rows, only the changed columns */
int lcd_picture(void) {
    int sent = 0;
    static int which, cl = 0, cr = 239;
    for (int i = 0; i < 24; i++) {
        int l = DL[i] & ~1, r = DR[i] | 1;
        DL[i] = 240;
        DR[i] = -1;
        if (l > r) {
            continue;
        }
        int w = (r - l + 1) / 2;
        u32 *d = (u32 *)STRIP[which], h = l * 256 + r + 1;
        for (int y = 0; y < 10; y++) {
            u32 *q = (u32 *)(fb + (i * 10 + y) * 240 + l);
            int k = w;
            for (; k >= 4; k -= 4, q += 4, d += 4) {
                u32 a = q[0], b = q[1], c = q[2], e = q[3];
                h = h * 33 + a;
                h = h * 33 + b;
                h = h * 33 + c;
                h = h * 33 + e;
                d[0] = a;
                d[1] = b;
                d[2] = c;
                d[3] = e;
            }
            for (; k > 0; k--) {
                u32 a = *q++;
                h = h * 33 + a;
                *d++ = a;
            }
        }
        if (h == band[i]) {
            continue;
        }
        band[i] = h;
        if (l != cl || r != cr) {
            cl = l;
            cr = r;
            lcd_window(0x2A, l, r);
        }
        lcd_window(0x2B, i * 10, i * 10 + 9);
        lcd_send(0x2C << 23, STRIP[which], w * 40);
        which ^= 1;
        sent++;
    }
    return sent;
}

SMALL_CODE_BEGIN

void lcd_command(u32 c) {
    lcd_wait();
    REG(SF1 + 0x28) = command_mode;
    lcd_send(c << 24, STRIP[0], 0);
    lcd_wait();
    REG(SF1 + 0x28) = pixel_mode;
}

/* must come before new pixels are sent */
void lcd_wake(void) {
    if (lcd_off == 1) {
        lcd_off = 2;
        lcd_command(0x11);
        rest_ms(12);
    }
}

SMALL_CODE_END
