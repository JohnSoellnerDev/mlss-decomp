#ifndef GUARD_STRUCT_SPRITE_MIRROR_BYTE_H
#define GUARD_STRUCT_SPRITE_MIRROR_BYTE_H

#include "global.h"

struct SpriteMirrorByte
{
    u8 lo6 : 6;
    u8 mirror : 1;
    u8 hi : 1;
};

#endif // GUARD_STRUCT_SPRITE_MIRROR_BYTE_H
