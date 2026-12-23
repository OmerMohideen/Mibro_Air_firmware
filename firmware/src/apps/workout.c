/* Workouts. */
#include "apps/workout.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/state.h"
#include "ui/icons.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

static const char *const SPORT_NAME[12] = {"Outdoor run", "Indoor run", "Walking", "Football",
                                           "Badminton",   "Tennis",     "Cycling", "Hiking",
                                           "Basketball",  "Elliptical", "Yoga",    "Free training"};

COLD void draw_sport(void) {
    char b[12];
    if (!sp_on) {
        header("Workout", GREEN);
        dot(119.5f, 104, 38, C(14, 52, 26));
        figure(sp_kind, 119.5f, 104, 1.75f, GREEN);
        chevron(36, 104, -1, WHITE);
        chevron(203, 104, 1, WHITE);
        text(&F18, 120, 162, MID, SPORT_NAME[sp_kind], WHITE);
        dot(119.5f, 196, 22, GREEN);
        play_icon(119, 196, 0, 0);
        return;
    }
    header(sp_on == 3 ? "Finished" : SPORT_NAME[sp_kind], GREEN);
    mmss(b, sp_ms / 1000);
    big(b, 0, 0, 110);
    facts3(sp_on == 3);
    if (sp_on == 3) {
        dot(119.5f, 197, 22, GREEN);
        line(110, 197, 117, 204, 2.4f, 0, 1);
        line(117, 204, 130, 190, 2.4f, 0, 1);
        return;
    }
    dot(82, 197, 22, DARK);
    play_icon(sp_on == 2 ? 80 : 82, 197, sp_on == 1, WHITE);
    dot(158, 197, 22, RED);
    rrect(151, 190, 15, 15, 3, 0);
}

SMALL_CODE_END
