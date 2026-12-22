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

#endif // GUARD_ACTOR_ACTOR_SHOT_H
