#ifndef GUARD_SYSTEM_INTERWORK_GLUE_H
#define GUARD_SYSTEM_INTERWORK_GLUE_H

#include "global.h"

/* Thumb entries of ARM routines (the linker's interworking glue, system/interwork_glue.s). */

void sub_081DE840(void); /* enters the multiboot image's ARM entry point */
void sub_081DE848(void); /* calls irq_registry_hook */
s32 rand_below(s32 range, u32 seed); /* umull_high: the high word of range * seed, below range */

#endif /* GUARD_SYSTEM_INTERWORK_GLUE_H */
