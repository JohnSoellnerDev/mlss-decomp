#ifndef GUARD_STRUCT_MENU_SUB_H
#define GUARD_STRUCT_MENU_SUB_H

#include "global.h"

struct MenuSub
{
    u8 filler0[0x18 - 0x0];
    const void *cb18;
    u8 filler1C[0x20 - 0x1C];
    void *sub20;
    u8 filler24[0xD8 - 0x24];
    s32 unkD8;
    s32 unkDC;
    s32 unkE0;
};

#endif // GUARD_STRUCT_MENU_SUB_H
