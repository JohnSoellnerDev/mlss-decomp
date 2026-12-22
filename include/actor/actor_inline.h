#ifndef GUARD_ACTOR_ACTOR_INLINE_H
#define GUARD_ACTOR_ACTOR_INLINE_H

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/party.h"
#include "struct/task_node.h"

/* Which hero (PARTY_*) the object attacks: its owner. A macro because the stores have to stay in both branches. */
#define SET_ATTACKED_HERO(var, obj)                  \
    {                                                \
        if ((obj)->owner->part->id == PART_ID_MARIO) \
            var = PARTY_MARIO;                       \
        else                                         \
            var = PARTY_LUIGI;                       \
    }

/* Goes on to another state and runs it right away */
static inline void enter_state(struct Actor *obj, void (*state)(struct Actor *))
{
    obj->state = state;
    state(obj);
}

static inline void enter_task_state(struct TaskNode *task, void (*fn)(struct TaskNode *))
{
    task->fn = fn;
    fn(task);
}

static inline void pass_hit_flags(struct Actor *child, const struct Actor *parent)
{
    child->touchFlags.bits.hitOnce = parent->touchFlags.bits.hitOnce;
    child->touchFlags.bits.skipHurt = parent->touchFlags.bits.skipHurt;
}

/* Gives a spawned object its shadow (index in World.shadows) and two flags of its parent */
static inline void obj_child_flags(struct Actor *obj, struct Actor *child, u32 shadow)
{
    child->showFlags.bits.shadow = shadow;
    pass_hit_flags(child, obj);
}

#endif // GUARD_ACTOR_ACTOR_INLINE_H
