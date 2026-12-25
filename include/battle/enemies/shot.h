#ifndef GUARD_BATTLE_ENEMIES_SHOT_H
#define GUARD_BATTLE_ENEMIES_SHOT_H

#include "global.h"
#include "struct/actor.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "effect/battle_effects.h"
#include "math/spline_path.h"
#include "struct/map_units.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "battle/actor_inline.h"
#include "struct/spline_path.h"

/* What the shots of the enemies have in common */

/* The sprites of the shots that more than one of them has */
enum ShotSprite
{
    SPRITE_SOUL_RIGHT_HAND = 0x4031,
    SPRITE_SOUL_LEFT_HAND = 0x4032,
    SPRITE_SOUL_ARM_PART = 0x4033, /* the purple lumps arms and orbs are made of */

    SPRITE_PINK_SPIKES = 0x403D, /* the crest of a shock wave */
    SPRITE_KOOPALING_FIRE = 0x4040,
    SPRITE_ENERGY_BALL = 0x4059, /* its second action is the explosion */

    SPRITE_DRY_BONES_HEAD_AT_MARIO = 0x4062,
    SPRITE_DRY_BONES_HEAD_AT_LUIGI = 0x4063,
    SPRITE_HAMMER = 0x4138,
    SPRITE_NUMBER = 0x8031 /* action n shows the number n */
};

enum DryBonesHeadAction
{
    DRY_BONES_HEAD_SPINS = 0 /* 1: hit by a hero */
};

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
    obj->dh -= FIXED(0.37);
    get_screen_pos(obj, screen);
    if (screen[0] < -16 || screen[1] > 272)
        actor_release(obj);
}

#define KNOCK_BACK_SHOT(obj, fall)      \
    {                                   \
        (obj)->u.dx = -(obj)->u.dx / 2; \
        (obj)->dy = 0;                  \
        (obj)->dh = 0;                  \
        (obj)->state = fall;            \
        PLAY(obj, REST_ACTION);         \
    }

/* A hammer breaks the shot. Returns what hammer_contact_check does. */
static inline s32 smash_shot(struct Actor *obj, struct Actor *partner, s32 face, u32 effect)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    effect_spawn_at(effect, BASE_PX(obj), obj);
    actor_release(obj);
    return CONTACT_PARRIED;
}

/* A shot drops off the screen; dh is how far it has fallen in this frame, dx its speed to the left. */
static inline void shot_drop(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    obj->posX = obj->baseX - obj->u.dx;
    obj->posZ = obj->baseZ - obj->dh;
    obj->dh += 32;
    screenX = TO_PIXELS(obj->posX);
    screenY = TO_PIXELS(obj->posY);
    screenZ = TO_PIXELS(obj->posZ);

    world_to_screen(&screenX, &screenY, &screenZ, 0);
    if (screenY > 272)
        actor_release(obj);
    else if (screenX < -16)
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
                                                    \
        if (owner->part->hp != 0)                   \
        {                                           \
            owner->state = endState;                \
            PLAY(owner, action);                    \
        }                                           \
        else                                        \
        {                                           \
            enemy_defeat(owner);                    \
        }                                           \
                                                    \
        actor_release(obj);                         \
    }

/* A place in front of the heroes: halfway between their homes, or before the one who still stands. */
#define AIM_BEFORE_HEROES(obj, distance)                                                \
    {                                                                                   \
        struct Actor *hero = (obj)->target;                                             \
        struct ActorPart *heroPart = hero->part;                                        \
        struct ActorPart *second;                                                       \
        struct ActorPart *first;                                                        \
                                                                                        \
        if (heroPart->id == PART_ID_MARIO)                                              \
        {                                                                               \
            first = heroPart;                                                           \
            second = heroPart + 1;                                                      \
        }                                                                               \
        else if (heroPart->id == PART_ID_LUIGI)                                         \
        {                                                                               \
            first = heroPart - 1;                                                       \
            second = heroPart;                                                          \
        }                                                                               \
                                                                                        \
        if (first->id != 0)                                                             \
        {                                                                               \
            if (second->id != 0)                                                        \
            {                                                                           \
                (obj)->targetX = (first->homeX + second->homeX) / 2 + PIXELS(distance); \
                (obj)->targetY = (first->homeY + second->homeY) / 2 + PIXELS(2);        \
            }                                                                           \
            else                                                                        \
            {                                                                           \
                (obj)->targetX = first->body.baseX + PIXELS(distance);                  \
                (obj)->targetY = first->body.baseY + PIXELS(2);                         \
            }                                                                           \
        }                                                                               \
        else                                                                            \
        {                                                                               \
            (obj)->targetX = second->body.baseX + PIXELS(distance);                     \
            (obj)->targetY = second->body.baseY + PIXELS(2);                            \
        }                                                                               \
                                                                                        \
        (obj)->targetZ = hero->part->homeZ;                                             \
    }

/* The head slows down on its way to the target, turns and is caught by its body. */
#define DRY_BONES_HEAD_FLY(obj, action, endState)                                              \
    {                                                                                          \
        struct ActorPart *part = (obj)->part;                                                  \
        struct Actor *target = (obj)->target;                                                  \
        s16 stepX;                                                                             \
        s16 stepY;                                                                             \
        s16 stepH;                                                                             \
        s32 heightOffset = PIXELS(5);                                                          \
                                                                                               \
        (obj)->u.dx += (obj)->dy;                                                              \
        set_velocity_3d(&stepX, &stepY, &stepH, target->part->homeX - part->body.baseX,        \
                        target->part->homeY - part->body.baseY,                                \
                        target->part->homeZ - (part->body.baseZ + heightOffset), (obj)->u.dx); \
        (obj)->posX = (obj)->baseX + stepX;                                                    \
        (obj)->posY = (obj)->baseY + stepY;                                                    \
        (obj)->posZ = (obj)->baseZ + stepH;                                                    \
                                                                                               \
        if ((obj)->u.dx <= -(obj)->work.toss.speed)                                            \
        {                                                                                      \
            struct Actor *owner = &part->body;                                                 \
                                                                                               \
            owner->state = endState;                                                           \
            owner->onEnd = actor_end_attack;                                                   \
            owner->attack = (obj)->attack;                                                     \
            PLAY(owner, action);                                                               \
            (obj)->attack = NULL;                                                              \
            actor_release(obj);                                                                \
        }                                                                                      \
    }

/* The head is thrown so that it stops at its target and comes back. */
#define THROW_AND_RETURN(child, speed)                                 \
    {                                                                  \
        struct ActorPart *targetPart = (child)->target->part;          \
        s32 dx = (targetPart->homeX - (child)->baseX) / 4;             \
        s32 dy = (targetPart->homeY - (child)->baseY) / 4;             \
        s32 dz = (targetPart->homeZ - (child)->baseZ + PIXELS(8)) / 4; \
        s32 distance = SQRT(dx * dx + dy * dy + dz * dz);              \
                                                                       \
        (child)->u.dx = speed;                                         \
        (child)->dy = stop_accel((child)->u.dx, distance * 4);         \
    }

/* A curve from the actor through four points around its target; offsets has them for each path the attack can
 * take. */
#define START_CURVE(obj, points, offsets, heapTag, speed)                                          \
    {                                                                                              \
        s32 i;                                                                                     \
                                                                                                   \
        gActorSplinePath = spline_path_clear(heap_new(sizeof(struct SplinePath), 0, heapTag, 0));  \
        points[0][0] = TO_PIXELS((obj)->baseX);                                                    \
        points[0][1] = TO_PIXELS((obj)->baseY);                                                    \
        for (i = 1; i <= 4; i++)                                                                   \
        {                                                                                          \
            points[i][0] =                                                                         \
                TO_PIXELS((obj)->target->part->homeX) + offsets[(obj)->work.curve.path][i - 1][0]; \
            points[i][1] =                                                                         \
                TO_PIXELS((obj)->target->part->homeY) + offsets[(obj)->work.curve.path][i - 1][1]; \
        }                                                                                          \
                                                                                                   \
        spline_path_start(gActorSplinePath, points, 5, speed);                                     \
    }

#endif /* GUARD_BATTLE_ENEMIES_SHOT_H */
