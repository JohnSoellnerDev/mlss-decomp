#ifndef GUARD_STRUCT_DRAW_NODE_H
#define GUARD_STRUCT_DRAW_NODE_H

#include "global.h"

struct DrawNode
{
    struct DrawNode *next;
    struct PoolObj *obj;
    struct DrawChild *child;
    u8 bits;
    u8 fillerD[0x10 - 0xD];
};

#endif // GUARD_STRUCT_DRAW_NODE_H
