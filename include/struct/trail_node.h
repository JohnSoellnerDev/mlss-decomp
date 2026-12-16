#ifndef GUARD_STRUCT_TRAIL_NODE_H
#define GUARD_STRUCT_TRAIL_NODE_H

#include "global.h"

/* A sprite part in a trail's list. A body is a node too: HeroBody.parts is its next and x/y its
 *    position, so the list walk starts at &body->parts. */
struct TrailNode
{
    struct TrailNode *next;
    s32 x;
    s32 y;
    s32 h;
    u8 filler10[0x16 - 0x10];
    s16 life;
    u8 filler18[0x1B - 0x18];
    u8 flags1B;
};

#endif // GUARD_STRUCT_TRAIL_NODE_H
