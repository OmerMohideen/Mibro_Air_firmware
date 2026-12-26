/* One turn of the main loop: button, touch, sleep and light. */
#include "system/watch.h"

#include "apps/calibration.h"
#include "apps/dice.h"
#include "apps/notices.h"
#include "apps/settings.h"
#include "common.h"
#include "drivers/backlight.h"
#include "drivers/motor.h"
#include "gfx/drawing.h"
#include "system/clock.h"
#include "system/heart_rate.h"
#include "system/motion.h"
#include "system/services.h"
#include "system/state.h"
#include "ui/input.h"
#include "ui/navigation.h"
#include "ui/pages.h"
#include "ui/render.h"

SMALL_CODE_BEGIN

static int level_now = -1, level_to, button_was;

/* the light goes there in small steps */
static void set_light(int p) {
    level_to = p;
    if (level_now < 0) {
        level_now = p;
        light(p);
    }
}

int light_moves(void) {
    return level_now != level_to;
}

static void light_step(void) {
    int d = level_to - level_now;
    if (d) {
        level_now += d / 4 ? d / 4 : d > 0 ? 1 : -1;
        light(level_now);
    }
}

/* asleep: dark, or the chosen watch face with a dim backlight, drawn once a second. Returns 1 when there is a
 * new picture */
static int doze(void) {
    static u32 drawn;
    if (!aod || dark || lowp || dnd || quiet >= 10) {
        last = -1;
        set_light(0);
        return 0;
    }
    if (last == -2 && drawn == (u32)tod) {
        return 0;
    }
    drawn = tod;
    last = -2;
    hour = tod / 3600;
    minute = tod / 60 % 60;
    second = tod % 60;
    ms = 0;
    make_text();
    S = fb;
    Z = 1;
    ZY = 0;
    area(0, 239);
    layer(CLOCK);
    return 1;
}

/* two short taps close together, in time and place. One touch is not enough: a sleeve does that too */
static int double_tap(int touching, int x, int y) {
    static u32 down_at, up_at;
    static int was, fx, fy;
    int tap = 0;
    if (touching && !was) {
        tap = up_at && now - up_at < 500 && (x - fx) * (x - fx) + (y - fy) * (y - fy) < 70 * 70;
        down_at = now;
        up_at = 0;
        fx = x;
        fy = y;
    } else if (!touching && was) {
        up_at = now - down_at < 400 ? now : 0;
    }
    was = touching;
    return tap;
}

/* returns 1 if there may be a new picture to send */
int turn(u32 dt, int touching, int x, int y, int button) {
    /* woken by the wrist or an alarm: a finger or sleeve already on the glass does nothing */
    static int ignore;
    static u32 slept;
    int was_ = asleep;
    light_step();
    services(dt);
    if (was_ && !asleep) {
        ignore = touching;
    }
    int was_cal = page == CALIB;
    if (page == CALIB) {
        int end = cal_step(touching, x, y);
        used = now;
        touching = 0;
        if (move == STILL && (end || (button && !button_was))) {
            if (cal_i < 5) {
                cal_reset();
            }
            go_home();
        }
    } else if (touching) {
        map_touch(&x, &y);
    }
    /* side button: short press on release; held 1.5 s: power page; held 5 s: adjust the touch */
    static u32 down_at;
    static int spent;
    int press = 0;
    if (button && !button_was) {
        down_at = now;
        remember_view();
        spent = was_cal;
        if (asleep) {
            press = 1;
            spent = 3; /* woke the watch: letting go does nothing, holding on still opens the power page */
        }
    }
    if (button && (!spent || spent == 3) && now - down_at > 1500) {
        spent = 2;
        if (!alert && move == STILL) {
            armed = -1;
            roll_y[set_id(S_POWER)] = roll_to[set_id(S_POWER)] = 0;
            page = S_POWER;
            show(S_POWER);
            last = -1;
            buzz(120);
        }
    }
    if (button && spent == 2 && now - down_at > 5000) {
        spent = 1;
        if (!alert && move == STILL) {
            page = CALIB;
            show(CALIB);
            last = -1;
            cal_i = cal_n = cal_on = cal_bad = 0;
            cal_sx = cal_sy = 0;
            buzz(120);
        }
    }
    if (!button && button_was && !spent) {
        press = 1;
    }
    button_was = button;
    if (touching || button) {
        used = now;
    }
    /* with always-on the glass is locked: a double tap, the button, the wrist or an alarm wakes it */
    int tapped = double_tap(touching, x, y);
    if (asleep) {
        if ((touching && !aod) || press || tapped) {
            asleep = 0;
            ignore = touching;
            press = 0;
        } else {
            if (sp_on != 1) {
                heart_off();
            }
            return doze();
        }
        if (!alert && now - slept > 20000) {
            page = CLOCK;
            show(CLOCK);
        }
        move = STILL;
        finger = 0;
        last = -1;
        shaken = 0;
    }
    if (touching && !finger) {
        remember_view();
    }
    if (ignore) {
        if (!touching) {
            ignore = 0;
        }
        touching = 0;
    }
    if (move == STILL) {
        static int from, was;
        if (alert) {
            was = alert;
        }
        if (alert && page != ALERT) {
            from = was_ ? CLOCK : page;
            hour = tod / 3600;
            minute = tod / 60 % 60;
            second = tod % 60;
            make_text();
            reveal(ALERT, 1, 119.5f, 119.5f);
        } else if (!alert && page == ALERT) {
            /* after a short message: back to what was on the screen */
            if (was >= NOTICE && from != CLOCK && from < PICK) {
                reveal(from, 1, 119.5f, 119.5f);
            } else {
                go_home();
            }
        } else if (press && !alert) {
            if (home(page)) {
                asleep = dark = 1;
            } else {
                go_home();
            }
        }
    }
    if (press && alert) {
        alert = 0;
        motor(0);
        buzzing = 0;
    }
    if (shaken) {
        shaken = 0;
        if (page == DICE && move == STILL && now - roll_at > 900) {
            roll();
            used = now;
        }
    }
    if (sp_on == 1 && heart == H_OFF) {
        heart_on();
    }
    if (page == HEART && move == STILL) {
        if (heart == H_OFF) {
            heart_on();
        }
        if (now - opened[HEART] < 60000) {
            used = now;
        }
    } else if (page != HEART && sp_on != 1 && heart != H_OFF) {
        heart_off();
    }
    if (page == TORCH || page == LEVEL) {
        if (now - opened[page] < 300000) {
            used = now;
        }
    }
    int limit = lowp ? 10000 : SLEEP_S[sleep_i] * 1000;
    if (limit && !alert && now - used > (u32)limit && !asleep) {
        asleep = 1;
        dark = 0;
    }
    if (asleep) {
        slept = now;
        motor(0);
        buzzing = 0;
        move = STILL;
        last = -1;
        return doze();
    }
    step(dt, touching, x, y);
    render();
    return 1;
}

void after_picture(void) {
    if (asleep) {
        set_light(12);
        return;
    }
    int limit = lowp ? 10000 : SLEEP_S[sleep_i] * 1000;
    set_light(leave_to                                          ? 1
              : limit && !aod && now - used > (u32)limit - 2500 ? 8
              : page == TORCH                                   ? 100
              : lowp                                            ? 14
                                                                : bright * 22 + 12);
}

SMALL_CODE_END
