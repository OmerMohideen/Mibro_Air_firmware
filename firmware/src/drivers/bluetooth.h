/* Bluetooth: starts the low energy system that is built into the chip. */
#pragma once

#include "common.h"

enum { BT_OFF, BT_STARTING, BT_VISIBLE, BT_FAILED, BT_CONNECTED };

/* the watch's own address, last byte first */
const volatile u8 *bt_address(void);

extern int bt_state;
extern int bt_why; /* what went wrong, for the screen */

/* how often a phone connected, why it left last (error number of the Bluetooth standard), questions to pair
 */
extern int bt_visits, bt_end, bt_pairs;

/* the key shared with the phone that paired last: 16 bytes key, 8 and 2 bytes that say which key. Saved with
   the settings, so the phone does not have to pair again after a restart */
extern int bt_bond[8]; /* the last one is BOND_MARK if the phone paired since the watch was switched on */
#define BOND_MARK 0x444E4F42

/* the last events, for tests with a real phone: what << 24 | details */
extern volatile u32 bt_log[32];
void bt_note(u32 event);

void bt_start(void);
void bt_stop(void);
void bt_work(void);                           /* from the main loop */
void bt_send(const u8 *data, int n);          /* to the phone, at most 20 bytes */
void bt_ask(int what, const u8 *data, int n); /* about the phone's own services; iphone_says() hears more */
void bt_pair(void);                           /* asks the phone to pair, or to use the key it has */

/* interrupts */
void bt_radio(void);
void bt_events(void);
