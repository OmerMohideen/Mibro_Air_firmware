/* Start-up and the main loop on the watch. */
#include "apps/calibration.h"
#include "apps/settings.h"
#include "common.h"
#include "drivers/backlight.h"
#include "drivers/battery.h"
#include "drivers/bluetooth.h"
#include "drivers/i2c.h"
#include "drivers/lcd.h"
#include "drivers/memory_map.h"
#include "drivers/motor.h"
#include "drivers/power.h"
#include "drivers/timing.h"
#include "drivers/touch.h"
#include "storage/settings_store.h"
#include "storage/system_store.h"
#include "storage/time_record.h"
#include "system/clock.h"
#include "system/heart_rate.h"
#include "system/motion.h"
#include "system/phone_link.h"
#include "system/state.h"
#include "system/watch.h"
#include "ui/navigation.h"
#include "ui/pages.h"

SMALL_CODE_BEGIN

__attribute__((noinline, noreturn)) static void run(void) {
    /* the last use of the original firmware */
    extern u8 bss_start[], bss_end[];
    int alone = START_SECONDS == ~0u, update = REG(0x20037CA8) == 0x57415243 && MINE[1] == 0x4D594F53;
    u32 mode = MINE[0];
    if (!update) {
        fw_set_callback(SF1, 0);
        fw_open(SF1);
        fw_enable(SF1, 0);
    }
    u32 start_s = START_SECONDS % 86400, date = START_DATE;
    for (u8 *p = bss_start; p < bss_end; p++) {
        *p = 0;
    }
    REG(0x20037CA8) = 0;
    REG(0xE000ED08) = 0x20038B00;
    REG(0xE000ED24) = 0;
    REG(0xE000E180) = REG(0xE000E184) = ~0u; /* an update may start while Bluetooth is on */
    pixel_mode = update ? mode : REG(SF1 + 0x28);
    MINE[0] = pixel_mode;
    MINE[1] = 0x4D594F53;
    command_mode = (pixel_mode & ~0x9F0000u) | 0x040000;
    REG(SF1 + 4) = 1;
    tod = start_s;
    day = date & 255;
    weekday = (date >> 8 & 255) % 7;
    if (date >> 16 & 15) {
        month = date >> 16 & 15;
        year = date >> 20 & 127;
    }
    lost = alone;
    if (alone) {
        watchdog_start(); /* a freeze while the parts start counts as a failed start */
    }
    if (lost) {
        tod = 43200;
        day = 1;
        set_weekday();
    }
    TOUCH_LOG[0] = TOUCH_LOG[1] = 0;
    for (int i = 0; i < 4; i++) {
        SPEED_LOG[i] = PART_LOG[i] = 0;
    }
    time_start();
    store_self();
    /* free both buses if the firmware was stopped mid-read */
    for (WIRE = 0; WIRE < 2; WIRE++) {
        sda_out(0);
        scl_out();
        for (int i = 0; i < 9; i++) {
            scl(0);
            scl(1);
        }
        bus_stop();
    }
    WIRE = 0;
    motor_setup();
    motion_start();
    PART_LOG[0] = motion_ok;
    {
        u8 id = 0;
        bus_get(PULSE, 0, &id, 1);
        PART_LOG[3] = id;
    }
    if (update) {
        lcd_off = 1;
        lcd_wake();
    }
    lcd_window(0x2A, 0, 239);
    REST_LOG[0] = REST_LOG[1] = 0;
    keep_load();
    if (lost && time_back()) {
        lost = 0;
    }
    if (lost) {
        page = S_CLOCK;
        show(S_CLOCK);
        used = now;
    }
    int tx = 0, ty = 0, finger_ = 0, held = 0, warm = 0, still_for = 0;
    u32 seen_at = 0;
    watchdog_start();
    for (;;) {
        watchdog_feed();
        bt_work();
        phone_work();
        time_update();
        u32 d = cycles / 128000;
        cycles %= 128000;
        if (!d && !asleep) {
            continue;
        }
        if (move == STILL) {
            hour = tod / 3600;
            minute = tod / 60 % 60;
            second = tod % 60;
            ms = tod_ms * .001f;
            make_text();
        }
        /* the touch chip has news every 10 ms; asking more often only disturbs it */
        u32 t0 = REG(0xE000E018);
        {
            int ax, ay;
            static u32 read_at;
            static int gone;
            if (now - read_at >= 8 || asleep) {
                read_at = now;
                /* short gaps in the readings do not lift the finger */
                if (read_touch(&ax, &ay)) {
                    gone = 0;
                    if (finger_ || ++warm > 1) {
                        finger_ = 1;
                        seen_at = now;
                        tx = ax;
                        ty = ay;
                    }
                } else {
                    warm = 0;
                    if (++gone >= 7 && now - seen_at >= 70) {
                        finger_ = 0;
                    }
                }
            }
        }
        /* side button: pin 5, low when pressed */
        if (!(REG(PORT0) >> 5 & 1)) {
            if (held < 9) {
                held++;
            }
        } else {
            held = 0;
        }
        u32 t1 = REG(0xE000E018);
        int draw_ = turn(d, finger_, tx, ty, held > (asleep ? 0 : 1));
        time_update();
        u32 t2 = REG(0xE000E018);
        if (draw_) {
            lcd_wake();
            still_for = lcd_picture() ? 0 : still_for + 1;
            after_picture();
            lcd_wait();
        }
        /* about 60 pictures a second is enough; 25 checks a second while dimmed or off, more after a touch:
         * it may be the first of two taps */
        u32 t3 = us(t0);
        /* nothing moves, or only the hands of the clock: half as many pictures look the same and save power
         */
        int slow = move == STILL && !light_moves() &&
                   (still_for > 12 || (page == CLOCK && now - opened[CLOCK] > 1000));
        int want = asleep && !warm && now - seen_at > 600 && !light_moves() ? 40
                   : asleep                                                 ? 8
                   : lowp                                                   ? 33
                   : finger_ || warm                                        ? 8
                   : slow                                                   ? 33
                                                                            : 16;
        if (t3 < 100000 && (int)t3 / 1000 < want) {
            rest_ms(want - t3 / 1000);
        }
        rest_try();
        keep_tick();
        if (TRIES && now > 20000) {
            TRIES = 0;
        }
        if (leave_to && now - leave_at > 500) {
            motor(0);
            bt_stop();
            heart_off();
            keep_save();
            time_note();
            light(0);
            bus_put(0x19, 0x20, 0);
            leave(leave_to);
        }
        {
            static u32 at;
            if (now - at >= 1000) {
                REST_LOG[1] = rested / 128 * (u32)1 / (now - at);
                at = now;
                rested = 0;
                time_note();
            }
        }
        time_update();
        SPEED_LOG[3] = ((t0 - t1) & 0xFFFFFF) / 128;
        SPEED_LOG[1] = ((t1 - t2) & 0xFFFFFF) / 128;
        SPEED_LOG[2] = us(t2);
        SPEED_LOG[0]++;
        PART_LOG[1] = battery_mine;
        for (int i = 0; i < 5; i++) {
            CAL_LOG[i] = cal_raw[i][0] << 16 | cal_raw[i][1];
        }
        CAL_LOG[5] = cal_i | cal_bad << 8;
        CAL_LOG[6] = (int)(tA * 1000);
        CAL_LOG[7] = (int)(tB * 1000);
        CAL_LOG[8] = (int)(tC * 1000);
        CAL_LOG[9] = (int)(tD * 1000);
        CAL_LOG[10] = (int)tX;
        CAL_LOG[11] = (int)tY;
        PART_LOG[2] = REG(0x40000040);
    }
}

__attribute__((section(".start"), noreturn, used)) void start(void) {
    __asm volatile("cpsid i");
    REG(0x400E0024) |= 1u << 27; /* watchdog paused */
    /* floating point unit on */
    REG(0xE000ED88) |= 0xF << 20;
    __asm volatile("dsb\n isb");
    run();
}

SMALL_CODE_END
