/* Everything that runs in the background, on every screen. */
#include "system/services.h"

#include "common.h"
#include "drivers/battery.h"
#include "drivers/motor.h"
#include "system/clock.h"
#include "system/heart_rate.h"
#include "system/motion.h"
#include "system/state.h"

SMALL_CODE_BEGIN

static int full_at(int mv) {
    static const u16 V[21] = {4130, 4105, 4080, 4055, 4030, 4005, 3980, 3955, 3930, 3905, 3880,
                              3855, 3830, 3801, 3771, 3741, 3711, 3681, 3620, 3470, 3300};
    if (mv >= V[0]) {
        return 100;
    }
    for (int i = 1; i < 21; i++) {
        if (mv >= V[i]) {
            return 100 - i * 5 + (mv - V[i]) * 5 / (V[i - 1] - V[i]);
        }
    }
    return 0;
}

static void wake(void) {
    asleep = 0;
    used = now;
}

void services(u32 dt) {
    static u32 mot, bat, pulse;
    static int last_min = -1;
    now += dt;
    tod_ms += dt;
    while (tod_ms >= 1000) {
        tod_ms -= 1000;
        if (++tod >= 86400) {
            tod = 0;
            weekday = (weekday + 1) % 7;
            next_day();
            steps = active = water = steps_hour = 0;
            if (sp_on) {
                sp_from = 0;
            }
        }
    }
    /* celebrate each goal once */
    {
        static int told;
        int bit = steps >= goal && !dnd;
        if ((bit & ~told) && !alert) {
            alert = bit & ~told & 1 ? 3 : 4;
            alert_at = now;
            told |= alert == 3 ? 1 : 2;
        }
        told &= bit;
    }
    int mi = tod / 60;
    if (mi != last_min) {
        if (last_min >= 0) {
            if (minute_steps >= 60) {
                active++;
            }
            if (al_on && mi == al_h * 60 + al_m && !alert) {
                alert = 2;
                alert_at = now;
            }
        }
        minute_steps = 0;
        last_min = mi;
        int h = mi / 60, still_ = stir < 18 && motion_ok;
        stir = 0;
        if (mi == 20 * 60) {
            sl_light = sl_deep = 0;
        }
        /* sleep: at least 20 still minutes at night */
        if ((h >= 21 || h < 10) && asleep && !usb && still_) {
            if (++quiet == 20) {
                sl_light += 20;
            } else if (quiet > 45) {
                sl_deep++;
            } else if (quiet > 20) {
                sl_light++;
            }
        } else {
            quiet -= still_ ? 0 : 8;
            if (quiet < 0 || !asleep) {
                quiet = 0;
            }
        }
        if (mi % 60 == 0) {
            if (move_on && !dnd && !alert && sp_on != 1 && h >= 9 && h <= 21 && steps - steps_hour < 100) {
                alert = 5;
                alert_at = now;
            }
            steps_hour = steps;
        }
    }
    if (sp_on == 1) {
        sp_ms += dt;
        sp_kcal += EFFORT[sp_kind] * dt * (6.5f / 3600000);
        static u32 at;
        if (now - at >= 1000) {
            at = now;
            if (bpm_good > 1) {
                sp_beats += bpm;
                sp_n++;
            }
        }
    }
    if (snooze && now >= snooze) {
        snooze = 0;
        alert = 2;
        alert_at = now;
    }
    if (timer_on) {
        if (timer_ms > dt) {
            timer_ms -= dt;
        } else {
            timer_on = 0;
            timer_ms = timer_s * 1000;
            alert = 1;
            alert_at = now;
        }
    }
    if (now - mot >= 40) {
        mot = now - mot > 200 ? now : mot + 40;
        motion_read();
    }
    if (now - pulse >= 30) {
        pulse = now;
        heart_tick();
    }
    if (now - bat > 5000 || percent < 0) {
        bat = now;
        int v = battery_raw();
        usb = plugged();
        if (v > 0) {
            volts = volts ? (volts * 3 + v) / 4 : v;
            int p = full_at(volts);
            if (percent < 0 || p > percent + 1 || p < percent - 1 || p == 100 || p == 0) {
                percent = p;
            }
        } else if (percent < 0) {
            percent = 0;
        }
    }
    if (alert) {
        if (asleep) {
            wake();
        }
        used = now;
        static u32 b;
        if (now - b > 900 && (alert < 3 || now - alert_at < 1500)) {
            b = now;
            buzz(alert < 3 ? 400 : 120);
        }
        if (now - alert_at > (alert < 3 ? 60000u : 7000u)) {
            alert = 0;
        }
    }
    if (buzzing && now >= buzz_end) {
        buzzing = 0;
        motor(0);
    }
    if (raised) {
        raised = 0;
        if (raise_on && !lowp && !dnd && asleep) {
            wake();
        }
    }
}

SMALL_CODE_END
