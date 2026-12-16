#ifndef GUARD_STRUCT_OAM_NODE_H
#define GUARD_STRUCT_OAM_NODE_H

#include "global.h"

/* One entry of the OAM list built each frame: attributes, sort key, next entry. */
struct OamNode
{
    u16 attr0;
    u16 attr1;
    u16 attr2;
    u16 attr3;
    u32 key;
    u32 unkC;
    struct OamNode *next;
};

#endif // GUARD_STRUCT_OAM_NODE_H
