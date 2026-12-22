#ifndef GUARD_ACTOR_ACTOR_INLINE_H
#define GUARD_ACTOR_ACTOR_INLINE_H

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/party.h"
#include "struct/task.h"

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

/* Damage of a counter hit: half a plain attack's, times mult (8.8) when that is above 1.0; at least 1. */
static inline s32 counter_damage(struct Actor *attacker, struct Actor *target, s32 mult)
{
    s32 attack = attacker->part->pow;
    u16 attackScale = attacker->part->powScale;
    s32 defense = target->part->def;
    u16 defenseScale = target->part->defScale;
    s32 damage;

    damage = attack * 0x66;
    damage = damage * attackScale / 0x100 - defenseScale * 0x33 * defense / 0x100;
    damage /= 2;
    if (mult > 0x100)
    {
        damage *= mult;
        damage /= 0x10000;
    }
    else
        damage /= 0x100;
    if (damage <= 1)
        damage = 1;
    return damage;
}

#endif // GUARD_ACTOR_ACTOR_INLINE_H
