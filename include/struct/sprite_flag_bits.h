#ifndef GUARD_STRUCT_SPRITE_FLAG_BITS_H
#define GUARD_STRUCT_SPRITE_FLAG_BITS_H

#include "global.h"

struct SpriteFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 rest : 4;
};

#endif // GUARD_STRUCT_SPRITE_FLAG_BITS_H
