#ifndef GUARD_SYSTEM_INTERWORK_GLUE_H
#define GUARD_SYSTEM_INTERWORK_GLUE_H

#include "global.h"

/* Thumb entries of ARM routines (the linker's interworking glue, system/interwork_glue.s). */

void __mario_bros_start_from_thumb(void);   /* starts Mario Bros., the program at the end of the ROM */
void __unpack_task_resume_from_thumb(void); /* calls unpack_task_resume */
s32 rand_below(s32 range, u32 seed);        /* umull_high: the high word of range * seed, below range */

#endif /* GUARD_SYSTEM_INTERWORK_GLUE_H */
