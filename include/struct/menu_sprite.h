#ifndef GUARD_STRUCT_MENU_SPRITE_H
#define GUARD_STRUCT_MENU_SPRITE_H

#include "global.h"

struct MenuSpriteBits12
{
    u8 b0 : 1;
    u8 prio : 2;
    u8 rest : 5;
} __attribute__((packed));

#endif // GUARD_STRUCT_MENU_SPRITE_H
