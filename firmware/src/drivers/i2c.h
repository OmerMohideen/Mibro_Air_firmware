/* Both two-wire buses, worked by hand through the pins. */
#pragma once

#include "common.h"

#define PORT0 0x41200000u
extern int WIRE;

void sda(int v);

void scl(int v);

void sda_out(int o);

int sda_in(void);

void scl_out(void);

void bus_start(void);

void bus_stop(void);

/* returns 1 if the chip answered */
int bus_write(u32 b);

/* sensors: read n registers in a row */
int bus_get(int chip, int reg, u8 *to, int n);

int bus_put(int chip, int reg, int v);
