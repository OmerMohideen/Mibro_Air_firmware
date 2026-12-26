/* Talking with the phone's Mibro app, in the original's own language. */
#pragma once

#include "common.h"

extern int phone_count; /* messages from the app */

void phone_packet(const u8 *p, int n); /* a packet has arrived (called from an interrupt) */
void phone_work(void);                 /* from the main loop */

/* "Find my phone": the app lets the phone ring until we say stop */
extern int phone_rings;
void phone_ring(int on);
int phone_due(void); /* there is something to say about it; phone_say() says it, from bt_events */
void phone_say(void);

/* the app's eight alarms, packed. Each has 19 bits: minute of the day, and when it repeats (see below) */
extern int phone_alarm[5];

/* once a minute: do not disturb begins or ends, and returns 1 if one of the app's alarms rings */
int phone_minute(int minute_);

/* a stretch of the day; it may pass midnight */
typedef struct {
    short on, from, to;
} Stretch;

int within(const Stretch *s, int minute_);
extern Stretch move_time;

/* battery and version without being asked, as in the original: the app waits for it before it adds the watch
 */
void phone_hello(void);
