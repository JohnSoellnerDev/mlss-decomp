#ifndef GUARD_STRUCT_SYS_KEYS28_H
#define GUARD_STRUCT_SYS_KEYS28_H

#include "global.h"

/* held and newly pressed keys */
struct SysKeys28
{
    u8 filler0[0x28 - 0x0];
    u16 keys;
    u16 pressed;
};

#endif // GUARD_STRUCT_SYS_KEYS28_H
