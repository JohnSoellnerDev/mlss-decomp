#ifndef GUARD_STRUCT_MENU_ENTRY_H
#define GUARD_STRUCT_MENU_ENTRY_H

#include "global.h"

struct MenuEntry
{
    u8 flags;
    u8 filler1[0xC - 0x1];
    void *unkC;
    void *unk10;
    void *unk14;
    u8 filler18[0x28 - 0x18];
    struct MenuScene *scene;
};

#endif // GUARD_STRUCT_MENU_ENTRY_H
