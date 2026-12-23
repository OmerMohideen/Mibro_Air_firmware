/* The time, kept in memory that a restart does not clear. */
#pragma once

#include "common.h"

/* once a second */
void time_note(void);

/* after a restart: the time of the last note plus what the slow clock counted since */
int time_back(void);
