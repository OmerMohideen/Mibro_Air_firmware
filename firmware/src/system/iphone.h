/* Notifications from an iPhone. */
#pragma once

#include "common.h"

/* Both run in the lowest interrupt */
/* how far we are, and the last error number that the phone gave; both on the Messages page */
enum { NOTHING, SEARCHING, REFUSED, DATA_ON, SOURCE_ON, READY };

#define OLD_KEY 255
extern int iphone_step, iphone_why, iphone_news; /* news: how many times the iPhone told us something */

int iphone_due(void); /* time to search once more? */

void iphone_begin(void);                    /* a phone has connected */
void iphone_ready(void);                    /* the connection is encrypted now, or the phone is paired */
void iphone_says(int what, const u8 *data); /* what the ROM reports about the phone's own services */
