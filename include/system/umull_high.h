#ifndef GUARD_SYSTEM_UMULL_HIGH_H
#define GUARD_SYSTEM_UMULL_HIGH_H

#include "global.h"

/* The last ARM routine of the IWRAM overlay block (system/umull_high.s): the high word of the
   unsigned 64-bit product a * b. Thumb code calls it as rand_below; its address marks the end of
   the block text_printer_init copies. */

u32 umull_high(u32 a, u32 b);

#endif /* GUARD_SYSTEM_UMULL_HIGH_H */
