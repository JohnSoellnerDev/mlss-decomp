#ifndef GUARD_STRUCT_SUB_SPRITE_H
#define GUARD_STRUCT_SUB_SPRITE_H

#include "global.h"

/* What a pair unit's sprite (SubObjA.sprite) holds at 4 and 6. */
struct SubSprite
{
    u8 filler0[0x4 - 0x0];
    u16 scale4; /* 0x100: 1.0 */
    u16 scale6;
};

#endif // GUARD_STRUCT_SUB_SPRITE_H
