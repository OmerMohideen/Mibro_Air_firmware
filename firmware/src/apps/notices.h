/* Messages from the phone: the last seven are kept until the watch restarts. */
#pragma once

#include "common.h"

#define NOTICE 6 /* the value of alert while a message pops up; above it: other short ones */

extern volatile int notice_count; /* messages so far */
extern int notice_shown;          /* 0 = the newest */

#define NOTICE_OTHER 128 /* as the kind: an app without a name here, plus 7 bits to tell them apart */
#define NOTICE_FROM  1   /* in the text, after the name of the sender */

/* old: 4 = it was on the phone before, so it only goes on the page; 1 = a changed one, maybe with the same
 * text. Called from an interrupt */
void notice_add(int kind, const u8 *utf8, int n, int old);
void notice_work(void); /* pops up what is new */
int notice_kept(void);
int notice_state(void); /* changes when the empty Messages page must be drawn again */
void draw_notice(int back);
