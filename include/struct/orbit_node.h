#ifndef GUARD_STRUCT_ORBIT_NODE_H
#define GUARD_STRUCT_ORBIT_NODE_H

#include "global.h"

struct OrbitNode
{
    struct OrbitNode *next;
    s32 unk4; /* X (8.8 fixed point) */
    s32 y; /* Y */
    s32 unkC; /* height */
    u8 filler10[0x1B - 0x10];
    u8 unk1B; /* bit 7 (OrbitFlagBits) toggled on every 5th node by place_members_on_orbit */
};

#endif // GUARD_STRUCT_ORBIT_NODE_H
