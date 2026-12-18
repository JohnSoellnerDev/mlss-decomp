#ifndef GUARD_STRUCT_SPRITE_NODE_H
#define GUARD_STRUCT_SPRITE_NODE_H

#include "global.h"

struct SpriteNodeFlagBits
{
    u8 unused0 : 4;
    u8 mode : 2;   /* OAM mode of the sprite placed here (attr0 bits 10-11) */
    u8 flip : 1;   /* placed mirrored */
    u8 hidden : 1; /* not drawn */
} __attribute__((packed));

union SpriteNodeFlagsByte
{
    u8 byte;
    struct SpriteNodeFlagBits bits;
} __attribute__((packed));

/* A point of a draw chain (struct DrawNode): one of the world's 0x1C-byte nodes (World.nodePool),
 * taken by sprite_node_alloc and given back by sprite_node_release. */
struct SpriteNode
{
    struct SpriteNode *next;
    s32 x; /* 8.8 fixed point */
    s32 y;
    s32 z; /* height */
    s16 vx;
    s16 vy;
    s16 vz;
    s16 life;
    u8 filler18[0x1B - 0x18];
    union SpriteNodeFlagsByte flags;
};

#endif // GUARD_STRUCT_SPRITE_NODE_H
