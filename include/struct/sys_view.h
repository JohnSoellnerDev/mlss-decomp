#ifndef GUARD_STRUCT_SYS_VIEW_H
#define GUARD_STRUCT_SYS_VIEW_H

#include "global.h"

struct SysView
{
    u8 filler0[0x880 - 0x0];
    u32 oam880;
    u8 filler884[0x888 - 0x884];
    u8 flags888;
    u8 filler889[0x8C0 - 0x889];
    u8 lang8C0;
    u8 filler8C1[0x8C4 - 0x8C1];
};

#endif // GUARD_STRUCT_SYS_VIEW_H
