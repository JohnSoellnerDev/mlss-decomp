#ifndef GUARD_BATTLE_ACTOR_INLINE_H
#define GUARD_BATTLE_ACTOR_INLINE_H

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/party.h"
#include "struct/task.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "effect/battle_effects.h"

/* Which hero (PARTY_*) the object attacks. A macro because the stores have to stay in both branches. */
#define SET_ATTACKED_HERO(var, obj)                   \
    {                                                 \
        if ((obj)->target->part->id == PART_ID_MARIO) \
            var = PARTY_MARIO;                        \
        else                                          \
            var = PARTY_LUIGI;                        \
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

/* An object the actor sends out does the damage of the actor's attack to the same target */
static inline void share_attack(struct Actor *child, const struct Actor *parent)
{
    child->attack = parent->attack;
    child->target = parent->target;
}

/* The actor's sprite is drawn at each of its nodes, too */
#define DRAW_AT_NODES(actor)                      \
    {                                             \
        (actor)->node = draw_node_take();         \
        (actor)->node->sprite = (actor)->sprite;  \
        (actor)->node->chain = ACTOR_NODE(actor); \
    }

/* Gives a spawned object its shadow (index in World.shadows) and two flags of its parent */
static inline void obj_child_flags(struct Actor *obj, struct Actor *child, u32 shadow)
{
    child->showFlags.bits.shadow = shadow;
    pass_hit_flags(child, obj);
}

/* Moves by the speed u.dx, dy, dh (8.8 pixels per frame) */
static inline void apply_velocity(struct Actor *obj)
{
    obj->posX = obj->baseX + obj->u.dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
}

/* The same without the position at the start of the frame */
static inline void add_velocity(struct Actor *obj)
{
    obj->posX += obj->u.dx;
    obj->posY += obj->dy;
    obj->posZ += obj->dh;
}

/* Where the actor is on the screen, in pixels: x, y and the height */
static inline void get_screen_pos(const struct Actor *obj, s32 *screen)
{
    screen[0] = obj->posX / 0x100;
    screen[1] = obj->posY / 0x100;
    screen[2] = obj->posZ / 0x100;
    world_to_screen(&screen[0], &screen[1], &screen[2], 0);
}

/* An effect at its feet every few frames, the dust or the smoke of its way */
#define TRAIL_EFFECT(obj, effect, frames)               \
    {                                                   \
        if (--(obj)->timer <= 0)                        \
        {                                               \
            effect_spawn_at(effect, BASE_PX(obj), obj); \
            (obj)->timer = frames;                      \
        }                                               \
    }

/* Plays an action over and over, or once and stays on its last picture */
#define PLAY_LOOP(obj, action)                      \
    {                                               \
        sprite_set_action(obj, action, 0, 0);       \
        (obj)->sprite->flags.bits.mode = ANIM_LOOP; \
    }
#define PLAY_ONCE(obj, action)                           \
    {                                                    \
        sprite_set_action(obj, action, 0, 0);            \
        (obj)->sprite->flags.bits.mode = ANIM_HOLD_LAST; \
    }

/* The same with the pictures of another sprite. */
#define PLAY_SET_LOOP(obj, action, set)             \
    {                                               \
        sprite_set_action(obj, action, set, 0);     \
        (obj)->sprite->flags.bits.mode = ANIM_LOOP; \
    }
#define PLAY_SET_ONCE(obj, action, set)                  \
    {                                                    \
        sprite_set_action(obj, action, set, 0);          \
        (obj)->sprite->flags.bits.mode = ANIM_HOLD_LAST; \
    }

/* The attack is over: the actor stands as before. */
#define ATTACK_OVER(obj)                   \
    {                                      \
        sprite_set_action(obj, -1, -1, 0); \
        (obj)->state = NULL;               \
    }

/* Plays an action for `frames` frames, then goes on to the state `next` */
#define PLAY_THEN(obj, action, frames, next) \
    {                                        \
        (obj)->timer = frames;               \
        actor_play_timed(obj, action, 0);    \
        (obj)->savedState = next;            \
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

#endif /* GUARD_BATTLE_ACTOR_INLINE_H */
