#ifndef GUARD_STRUCT_ACTOR_NODE_H
#define GUARD_STRUCT_ACTOR_NODE_H

#include "global.h"

/* The sprite node an object draws with (sprite_node_take). */
struct ActorNode
{
    struct ActorNode *next;
    struct Sprite *pose;
    void **link;
};

#endif // GUARD_STRUCT_ACTOR_NODE_H
