#ifndef GUARD_STRUCT_STREAM_OBJ_H
#define GUARD_STRUCT_STREAM_OBJ_H

#include "global.h"

struct StreamObj
{
    u8 filler0[0x4 - 0x0];
    void (*state)();
    void *owner; /* the sprite it made, or the actor its effects belong to */
    u16 *stream;
    s16 unk10;
    u16 unk12;
    u16 unk14;
    s16 unk16;
    u8 filler18[0x5C - 0x18];
    u32 unk5C;
    u32 unk60;
};

#endif // GUARD_STRUCT_STREAM_OBJ_H
