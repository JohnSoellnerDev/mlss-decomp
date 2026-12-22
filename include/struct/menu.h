#ifndef GUARD_STRUCT_MENU_H
#define GUARD_STRUCT_MENU_H

#include "global.h"
#include "struct/task.h"

struct Menu
{
    struct Task task;
    u8 filler1C[0x34 - 0x1C];
    u16 unk34;
    u8 filler36[0x44 - 0x36];
    u16 unk44;
    u8 filler46[0x4A - 0x46];
    u16 unk4A;
};

#endif // GUARD_STRUCT_MENU_H
