/* Bluetooth on and off, and going back to the original system. */
#include "apps/phone.h"

#include "common.h"
#include "apps/pair_code.h"
#include "drivers/bluetooth.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/phone_link.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

/* the code for the app, black on white. 4 points per square, with the white border that a scanner needs */
COLD static void draw_code(void) {
    make_pair_code(bt_address());
    text(&F18, 120, 34, MID, "Visible", SKY);
    rrect(46, 46, 148, 148, 8, WHITE);
    for (int y = 0; y < CODE_SIZE; y++) {
        for (int x = 0; x < CODE_SIZE; x++) {
            int from = x;
            while (x < CODE_SIZE && pair_code[y] >> x & 1) {
                x++;
            }
            if (x > from) {
                rrect(62 + from * 4, 62 + y * 4, (x - from) * 4, 4, 0, 0);
            }
        }
    }
    text(&F14, 120, 214, MID, "Scan in Mibro Fit", GREY);
}

COLD void draw_phone(void) {
    if (bt_state == BT_VISIBLE) {
        draw_code();
        return;
    }
    static const char *const TITLE[5] = {"Off", "Starting", "Visible", "Did not start", "Connected"};
    static const char *const LINE[5] = {"Tap to try it", "One moment", "as Mibro Air", "Tap to try again",
                                        "to your phone"};
    int on = bt_state == BT_VISIBLE || bt_state == BT_CONNECTED;
    header("Bluetooth", SKY);
    text(&F18, 120, 112, MID, TITLE[bt_state], on ? SKY : WHITE);
    text(&F14, 120, 136, MID, LINE[bt_state], GREY);
    if (bt_state == BT_FAILED) {
        char b[24], *p = put_s(b, "Code ");
        num(p, bt_why, 1);
        text(&F14, 120, 158, MID, b, GREY);
    }
    if (bt_state == BT_CONNECTED) {
        pill(55, 146, 130, 32, phone_rings ? "Stop" : "Find phone", phone_rings ? SKY : DARK,
             phone_rings ? 0 : WHITE);
    }
    pill(65, 184, 110, 30, "Original", DARK, WHITE);
}

COLD void draw_system(void) {
    header("Original", SKY);
    text(&F18, 120, 112, MID, "Start it now", WHITE);
    text(&F14, 120, 136, MID, "Back: power off and on", GREY);
    two_buttons(SKY);
}

SMALL_CODE_END
