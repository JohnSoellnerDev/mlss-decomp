#ifndef GUARD_ACTOR_ACTOR_INLINE_H
#define GUARD_ACTOR_ACTOR_INLINE_H

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/party.h"
#include "system/ram_routines.h"

/* Which hero (PARTY_*) the object attacks: its owner. A macro because the stores have to stay in both branches. */
#define SET_ATTACKED_HERO(var, obj)                  \
    {                                                \
        if ((obj)->owner->part->id == PART_ID_MARIO) \
            var = PARTY_MARIO;                       \
        else                                         \
            var = PARTY_LUIGI;                       \
    }

static inline void pass_hit_flags(struct Actor *child, const struct Actor *parent)
{
    child->flags77.bits.hitOnce = parent->flags77.bits.hitOnce;
    child->flags77.bits.skipHurt = parent->flags77.bits.skipHurt;
}

/* Gives a spawned object its shadow (index in World.shadows) and two flags of its parent */
static inline void obj_child_flags(struct Actor *obj, struct Actor *child, u32 shadow)
{
    child->flags78.bits.shadow = shadow;
    pass_hit_flags(child, obj);
}

/* Start speed of a jump that rises to `height` and slows down by `gravity` per frame. */
static inline s32 jump_speed(s32 height, s32 gravity)
{
    return (SQRT(gravity * gravity + 8 * height * gravity) - gravity) / 2;
}

#endif // GUARD_ACTOR_ACTOR_INLINE_H
