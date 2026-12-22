#ifndef GUARD_STRUCT_OWNER_H
#define GUARD_STRUCT_OWNER_H

#include "global.h"

/* The object a battle link object belongs to (scene/link_objects.c). */
struct Owner
{
    u8 filler0[0x28];
    struct Scene *entry;
    u8 filler2C[0x75 - 0x2C];
    u8 level;
    u8 filler76[0xA8 - 0x76];
    u32 unkA8;
};

#endif // GUARD_STRUCT_OWNER_H
