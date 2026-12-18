#ifndef GUARD_STRUCT_CHILD_LIST_H
#define GUARD_STRUCT_CHILD_LIST_H

#include "global.h"

struct ChildList
{
    u8 filler0[0x4 - 0x0];
    struct Sprite *sprite;
    struct ChildNode *head;
};

#endif // GUARD_STRUCT_CHILD_LIST_H
