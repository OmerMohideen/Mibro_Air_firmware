/* When something rings: timer, alarm, goals. */
#pragma once

#include "common.h"

/* the values of alert from here on are short messages: they buzz only if vibration is on */
#define CHARGING    7
#define LOW_BATTERY 8

void draw_alert(void);
