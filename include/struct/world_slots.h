#ifndef GUARD_STRUCT_WORLD_SLOTS_H
#define GUARD_STRUCT_WORLD_SLOTS_H

#include "global.h"

/* the object pointers at world +0x58 (scene, ..., link a, link b) as a table */
struct WorldSlots
{
    u8 filler0[0x58 - 0x0];
    struct ListItem *slots[4];
    u8 filler68[0x264 - 0x68];
    void (*savedState[2])(struct Actor *);
};

#endif // GUARD_STRUCT_WORLD_SLOTS_H
