#ifndef GUARD_STRUCT_LAYOUT_NODE_H
#define GUARD_STRUCT_LAYOUT_NODE_H

#include "global.h"

struct LayoutNode
{
    struct LayoutNode *next;
    s32 x;
    s32 y;
    s32 z;
};

#endif // GUARD_STRUCT_LAYOUT_NODE_H
