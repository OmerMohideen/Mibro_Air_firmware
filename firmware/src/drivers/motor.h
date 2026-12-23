/* The vibration motor. */
#pragma once

#include "common.h"

#define TIMER_LIGHT 0x400C0100u

/* the motor's timer gets the same settings as the running backlight timer */
void motor_setup(void);

void motor(int p);
