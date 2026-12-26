/* Which page is shown, and moving between pages. */
#include "ui/navigation.h"

#include "apps/alarm.h"
#include "apps/alert.h"
#include "apps/battery.h"
#include "apps/calculator.h"
#include "apps/calibration.h"
#include "apps/dice.h"
#include "apps/heart.h"
#include "apps/level.h"
#include "apps/menu.h"
#include "apps/notices.h"
#include "apps/phone.h"
#include "apps/quick_panel.h"
#include "apps/settings.h"
#include "apps/sleep.h"
#include "apps/steps.h"
#include "apps/stopwatch.h"
#include "apps/timer.h"
#include "apps/torch.h"
#include "apps/water.h"
#include "apps/workout.h"
#include "common.h"
#include "system/clock.h"
#include "ui/faces.h"
#include "system/state.h"
#include "ui/pages.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

Move move;

/* a switch, not a table: this code must run from two addresses */
void draw(int p) {
    switch (p) {
    case CLOCK:
        draw_face(face);
        if (usb) {
            charge_sign();
        }
        break;
    case NOTES:
        draw_notice(notice_shown);
        break;
    case HEART:
        draw_heart();
        break;
    case WATER:
        draw_water();
        break;
    case BATTERY:
        draw_battery();
        break;
    case TIMER:
        draw_timer();
        break;
    case ALARM:
        draw_alarm();
        break;
    case STEPS:
        draw_steps();
        break;
    case LEVEL:
        draw_level();
        break;
    case CALC:
        draw_calc();
        break;
    case STOPWATCH:
        draw_stopwatch();
        break;
    case TORCH:
        draw_torch();
        break;
    case DICE:
        draw_dice();
        break;
    case MENU:
        draw_menu();
        break;
    case SPORT:
        draw_sport();
        break;
    case SLEEP:
        draw_sleep();
        break;
    case PHONE:
        draw_phone();
        break;
    case SYSTEM:
        draw_system();
        break;
    case PANEL:
        draw_panel();
        break;
    case ALERT:
        draw_alert();
        break;
    case CALIB:
        draw_calib();
        break;
    default:
        if (p >= PICK) {
            draw_pick(p - PICK);
        } else {
            draw_settings(p);
        }
    }
}

/* ---------- moving between screens ---------- */
int page = CLOCK, other;

u32 opened[PAGES];

/* SLIDE: sideways.  REVEAL: grows out of an icon */
float pos, goal_, cx = 119.5f, cy = 119.5f;

int grow, finger;

void show(int p) {
    opened[p] = now;
    if (p == HEART) {
        heart_roll = heart_to = 0;
    }
}

void reveal(int to, int growing, float x, float y) {
    other = page;
    page = to;
    move = REVEAL;
    grow = growing;
    cx = x;
    cy = y;
    pos = 0;
    goal_ = 1;
    if (to != MENU) {
        show(to);
    }
}

int home(int p) {
    return p == CLOCK;
}

void icon_xy(int p, float *x, float *y) {
    *x = *y = 119.5f;
    for (int i = 0; i < APPS; i++) {
        if (APP[i].page == p) {
            place(i, x, y);
        }
    }
}

int in(int x, int y, int cx_, int cy_, int r) {
    return (x - cx_) * (x - cx_) + (y - cy_) * (y - cy_) <= r * r;
}

void go_home(void) {
    if (!home(page)) {
        other = page;
        page = CLOCK;
        show(CLOCK);
        move = REVEAL;
        grow = 1;
        cx = 119.5f;
        cy = 0;
        pos = 0;
        goal_ = 1;
    }
}

COLD void slide_to(int p, int left) {
    other = p;
    move = SLIDE;
    pos = 0;
    goal_ = left ? -240 : 240;
    held_row = -1;
}

COLD int parent(int p) {
    return set_id(p) > 0 || p == CALIB ? SETTINGS
           : p == PANEL || p == NOTES  ? CLOCK
           : p == SYSTEM               ? PHONE
                                       : MENU;
}

SMALL_CODE_END
