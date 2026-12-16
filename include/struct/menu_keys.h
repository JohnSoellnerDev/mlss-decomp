#ifndef GUARD_STRUCT_MENU_KEYS_H
#define GUARD_STRUCT_MENU_KEYS_H

#include "global.h"

/* Key state of the menu (gUnk_03000388): pressed keys at +2, repeating keys at +6 */
struct MenuKeys
{
    u16 held;
    u16 newKeys2; /* keys newly pressed this frame */
    u16 unk4;
    u16 repeatKeys6; /* keys newly pressed or repeating */
};

#endif // GUARD_STRUCT_MENU_KEYS_H
