#ifndef GUARD_STRUCT_MENU_OWNER_H
#define GUARD_STRUCT_MENU_OWNER_H

#include "global.h"

struct MenuOwner
{
    u8 filler0[0x4 - 0x0];
    void (*state)(struct MenuOwner *);
    void (*state2)(struct MenuOwner *);
    u8 fillerC[0x30 - 0xC];
    struct MenuSpriteObj *target;
};

#endif // GUARD_STRUCT_MENU_OWNER_H
