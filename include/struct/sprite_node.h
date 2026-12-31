#ifndef GUARD_STRUCT_SPRITE_NODE_H
#define GUARD_STRUCT_SPRITE_NODE_H

#include "global.h"

/* A point of a draw chain (struct DrawNode): one of the world's 0x1C-byte nodes (World.nodePool),
 * taken by sprite_node_alloc and given back by sprite_node_release. */
struct SpriteNode
{
    struct SpriteNode *next;
    s32 x; /* 8.8 fixed point */
    s32 y;

    union
    {
        s32 z;     /* height */
        u8 *shown; /* of a number that flies off: 1 until it is gone (number_popup) */
    };

    s16 vx;
    s16 vy;
    s16 vz;
    s16 life;              /* frames left; 0: gone */
    s16 count;             /* for the movement routine's own use: outward speed or random factor */
    u16 swingTurnDue : 12; /* a hero has not turned yet since the bros whirl (swing_bros.cpp) */
    u16 mode         : 2;  /* OAM mode of the sprite placed here (attr0 bits 10-11) */
    u16 flip         : 1;  /* placed mirrored */
    u16 hidden       : 1;  /* not drawn */
};

/* An entry of the world's draw list (World.nodeUsed; draw_node_take takes it from World.nodeFree):
 * draw_nodes_step places the sprite once at every point of a chain of struct SpriteNode. Entries
 * whose sprite is gone go back on the free list. */
struct DrawNode
{
    struct DrawNode *next;

    struct Sprite *sprite;
    struct SpriteNode *chain; /* the first point is mostly the owner itself */
    u8 layer    : 5;          /* nonzero: drawn on an OAM layer of its own (set from gWorld->affineNext,
                      * then the layer it got each frame); 0: drawn on the shared rows */
    u8 noShadow : 1;
    u8 rest     : 2;
    u8 fillerD[0x10 - 0xD];
};

#endif /* GUARD_STRUCT_SPRITE_NODE_H */
