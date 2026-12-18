#ifndef GUARD_STRUCT_PART_NODE_H
#define GUARD_STRUCT_PART_NODE_H

#include "global.h"

struct PartNode
{
    struct PartNode *next;
    s32 x;
    s32 y;
    s32 z;
    u8 filler10[0x1B - 0x10];
    u8 flags1B;
};

#endif // GUARD_STRUCT_PART_NODE_H
