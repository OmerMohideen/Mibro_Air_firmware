/* Commands to the 8 MB picture chip. The callers decide which addresses may be written. */
#pragma once

#include "common.h"
#include "storage/settings_store.h"

#define KEEPS ((int)(sizeof KEEP / sizeof *KEEP))
extern u32 page_[64];
extern int keep_page;
extern int keep_ok;

/* one command to the picture chip; returns the last bits it answered */
u32 sf0(u32 cmd, void *p, u32 how);

void sf0_ready(void);
