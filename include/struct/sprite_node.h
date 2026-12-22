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
    s16 life; /* frames left; 0: gone */
    s16 turn; /* for the movement routine's own use: outward speed or random factor */
    u8 filler1A;
    union SpriteNodeFlagsByte flags;
};

/* An entry of the world's draw list (World.nodeUsed; sprite_node_take takes it from World.nodeFree):
 * draw_sprite_nodes places the sprite once at every point of a chain of struct SpriteNode. Entries
 * whose sprite is gone go back on the free list. */
struct DrawNode
{
    struct DrawNode *next;
    struct Sprite *sprite;
    struct SpriteNode *chain; /* the first point is mostly the owner itself (ACTOR_NODE) */
    u8 layer : 5; /* nonzero: drawn on an OAM layer of its own (set from gWorld->affine.bits.affineNext,
                   * then the layer it got each frame); 0: drawn on the shared rows */
    u8 noShadow : 1;
    u8 rest : 2;
    u8 fillerD[0x10 - 0xD];
};

#endif // GUARD_STRUCT_SPRITE_NODE_H
