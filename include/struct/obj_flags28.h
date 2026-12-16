#ifndef GUARD_STRUCT_OBJ_FLAGS28_H
#define GUARD_STRUCT_OBJ_FLAGS28_H

#include "global.h"

/* Byte 0x28 of the on-screen timer task gCurObj (see timer_set_time, anim_set_gfx). */
struct ObjFlags28
{
    u8 filler0[0x28 - 0x0];
    u8 bit0 : 1;
    u8 bit1 : 1; /* cleared by timer_set_time */
    u8 pal : 4; /* palette passed to anim_set_gfx */
    u8 rest : 2;
};

#endif // GUARD_STRUCT_OBJ_FLAGS28_H
