#ifndef GUARD_STRUCT_DRAW_NODE_H
#define GUARD_STRUCT_DRAW_NODE_H

#include "global.h"

/* An entry of the world's draw list (World.nodeUsed; sprite_node_take takes it from World.nodeFree):
 * draw_sprite_nodes places the sprite once at every point of a chain of struct SpriteNode. Entries
 * whose sprite is gone go back on the free list. */
struct DrawNode
{
    struct DrawNode *next;
    struct Sprite *sprite;
    struct SpriteNode **chain; /* the owner's chain head (Actor.nodes); the owner's own position follows
                                * it in the layout of a node, so the owner is the chain's first point */
    u8 layer : 5; /* nonzero: drawn on an OAM layer of its own (set from gWorld->affine.bits.affineNext,
                   * then the layer it got each frame); 0: drawn on the shared rows */
    u8 rest : 3;
    u8 fillerD[0x10 - 0xD];
};

#endif // GUARD_STRUCT_DRAW_NODE_H
