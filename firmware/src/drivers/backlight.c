/* The screen light, and putting the screen chip to sleep. */
#include "drivers/backlight.h"

#include "common.h"
#include "drivers/lcd.h"
#include "drivers/motor.h"
#include "drivers/timing.h"

SMALL_CODE_BEGIN

int lcd_off;

/* the screen chip sleeps too: off, 120 ms, sleep; and wake, 80 ms, on */
void light(int p) {
    if (!p) {
        if (lcd_off) {
            return;
        }
        REG(TIMER_LIGHT + 0x34) = 0;
        lcd_command(0x28);
        rest_ms(120);
        lcd_command(0x10);
        /* it must not be woken sooner: the original waits as long */
        rest_ms(110);
        lcd_off = 1;
        return;
    }
    if (lcd_off) {
        lcd_wake();
        rest_ms(70);
        lcd_command(0x29);
        rest_ms(20);
        lcd_off = 0;
    }
    REG(TIMER_LIGHT + 0x34) = p;
}

SMALL_CODE_END
