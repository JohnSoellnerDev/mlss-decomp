#ifndef GUARD_STRUCT_MENU_H
#define GUARD_STRUCT_MENU_H

#include "global.h"

struct Menu
{
    u8 filler0[0x34 - 0x0];
    u16 unk34;
    u8 filler36[0x44 - 0x36];
    u16 unk44;
    u8 filler46[0x4A - 0x46];
    u16 unk4A;
};

#endif // GUARD_STRUCT_MENU_H
