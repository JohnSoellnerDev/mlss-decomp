#ifndef GUARD_STRUCT_MENU_PARENT_H
#define GUARD_STRUCT_MENU_PARENT_H

#include "global.h"

/* The parent of the menu window: flags at +0x208 */
struct MenuParent
{
    u8 filler0[0x208 - 0x0];
    u8 flags208_0 : 2;
    u8 side : 1; /* page side the menu was opened on */
    u8 flags208_3 : 1;
    u8 sameArea : 1;
    u8 flags208_5 : 1;
    u8 bit6 : 1;
    u8 flags208_7 : 1;
};

#endif // GUARD_STRUCT_MENU_PARENT_H
