#ifndef GUARD_ACTOR_ACTOR_SHOT_H
#define GUARD_ACTOR_ACTOR_SHOT_H

#include "global.h"
#include "struct/actor.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "effect/particle_points.h"
#include "actor/actor_candidates.h"
#include "actor/actor_inline.h"

/* What the shots of the enemies have in common */

/* An object the actor sends out hits whom it touches with the attack of the actor. It ends with the turn. */
#define SEND_SHOT(child, parent)           \
    {                                      \
        (child)->onEnd = actor_end_attack; \
        share_attack(child, parent);       \
        contact_list_add_enemy(child);     \
    }

/* A shot that a hammer knocked back (KNOCK_BACK_SHOT) falls until it is off the screen. */
static inline void knocked_shot_fall(struct Actor *obj)
{
    s32 screen[3];

    obj->posX = obj->baseX + obj->u.dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;
    get_screen_pos(obj, screen);
    if (screen[0] < -16 || screen[1] > 272)
        actor_release(obj);
}

#define KNOCK_BACK_SHOT(obj, fall)        \
    {                                     \
        (obj)->u.dx = -(obj)->u.dx / 2;   \
        (obj)->dy = 0;                    \
        (obj)->dh = 0;                    \
        (obj)->state = fall;              \
        sprite_set_action(obj, -1, 0, 0); \
    }

/* A hammer breaks the shot. Returns what hammer_contact_check does. */
static inline s32 smash_shot(struct Actor *obj, struct Actor *partner, s32 kind, u32 effect)
{
    u32 missed = hammer_contact_check(obj, partner, kind);

    if (missed != 0)
        return missed;
    effect_spawn_at(effect, BASE_PX(obj), obj);
    actor_release(obj);
    return 0;
}

/* A shot drops off the screen; dh is how far it has fallen in this frame, dx its speed to the left. */
static inline void shot_drop(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    obj->posX = obj->baseX - obj->u.dx;
    obj->posZ = obj->baseZ - obj->dh;
    obj->dh += 0x20;
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenZ = obj->posZ / 0x100;
    world_to_screen(&screenX, &screenY, &screenZ, 0);
    if (screenY > 0x110)
        actor_release(obj);
    else if (screenX < -0x10)
        actor_release(obj);
}

/* The head of a Dry Bones comes back: its body goes on, or falls apart when it has no HP left. */
#define DRY_BONES_CATCH_HEAD(obj, action, endState) \
    {                                               \
        struct Actor *owner = &(obj)->part->body;   \
                                                    \
        owner->onEnd = actor_end_attack;            \
        owner->attack = (obj)->attack;              \
        (obj)->attack = NULL;                       \
        if (owner->part->hp != 0)                   \
        {                                           \
            owner->state = endState;                \
            sprite_set_action(owner, action, 0, 0); \
        }                                           \
        else                                        \
        {                                           \
            enemy_defeat(owner);                    \
        }                                           \
        actor_release(obj);                         \
    }

#endif // GUARD_ACTOR_ACTOR_SHOT_H
