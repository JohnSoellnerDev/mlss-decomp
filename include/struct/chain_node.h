#ifndef GUARD_STRUCT_CHAIN_NODE_H
#define GUARD_STRUCT_CHAIN_NODE_H

#include "global.h"

/* One link of a chain (0x28 bytes): chain_links_step moves the active ones and keeps neighbours
 *    within `len` of each other. Positions and velocities are 24.8 fixed point. */
struct ChainNode
{
    struct ChainNode *next;
    s32 x;
    s32 y;
    s32 h;
    s32 unk10;
    s32 unk14;
    s32 z;
    u8 filler1C[0x28 - 0x1C];
};

#endif // GUARD_STRUCT_CHAIN_NODE_H
