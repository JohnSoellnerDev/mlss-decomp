#ifndef GUARD_BATTLE_BROS_HERO_MOVES_H
#define GUARD_BATTLE_BROS_HERO_MOVES_H

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"

/* The hero's entry in the party: PART_ID_MARIO is -1 and PART_ID_LUIGI -2. */
static inline BroStats *hero_stats(const Actor *hero)
{
    return gParty->bros - (hero->part->id + 1);
}

/* The steps of the bros' moves. The ROM has them at more than 700 places, and always as if they were written
 * there: it loads the long number of a sprite or a speed before the other arguments of a call, which a function
 * that the compiler copies in does not (docs/matching.md). So they were macros, whatever their names were.
 * They do nothing when the hero is out of play. */

/* Starts on the way to a point (pixels) at `speed` (8.8 pixels a frame) */
#define HERO_GO_TO(hero, x, y, z, speed) \
    if (IN_PLAY(hero))                   \
    {                                    \
        path_set_end(hero, x, y, z, -1); \
        path_set_speed(hero, speed);     \
    }

/* Starts on the way to his own place in the battle */
#define HERO_GO_HOME(hero, speed)                                                      \
    HERO_GO_TO(hero, (hero)->part->homeX / ONE_PIXEL, (hero)->part->homeY / ONE_PIXEL, \
               (hero)->part->homeZ / ONE_PIXEL, speed)

/* Starts a jump to a point that rises up to `peak` (pixels) */
#define HERO_JUMP_TO(hero, x, y, z, peak, speed) \
    if (IN_PLAY(hero))                           \
    {                                            \
        path_set_end(hero, x, y, z, -1);         \
        (hero)->set_peak(peak);                  \
        path_set_jump_speed(hero, speed);        \
    }

/* Plays an action of a sprite. `mode`: ANIM_LOOP, or ANIM_HOLD_LAST to play it once */
#define HERO_PLAY(hero, action, picture, mode)       \
    if (IN_PLAY(hero))                               \
    {                                                \
        sprite_set_action(hero, action, picture, 0); \
        (hero)->sprite->endMode = mode;              \
    }

/* Plays an action that both bros have in their own sprite, once */
#define HERO_ACT(hero, action)                                \
    if (IN_PLAY(hero))                                        \
    {                                                         \
        if ((hero)->part->id == PART_ID_MARIO)                \
            sprite_set_action(hero, action, SPRITE_MARIO, 0); \
        else                                                  \
            sprite_set_action(hero, action, SPRITE_LUIGI, 0); \
                                                              \
        (hero)->sprite->endMode = ANIM_HOLD_LAST;             \
    }

/* Walks, turned to where his path ends */
#define HERO_WALK(hero)                                                          \
    if (IN_PLAY(hero))                                                           \
    {                                                                            \
        if ((hero)->part->id == PART_ID_MARIO)                                   \
            sprite_set_action(hero, ONLY_ACTION, SPRITE_MARIO_WALK, 0);          \
        else                                                                     \
            sprite_set_action(hero, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);          \
                                                                                 \
        (hero)->sprite->flipX = (s16)(hero)->targetX >= ((hero)->targetX >> 16); \
        (hero)->sprite->endMode = ANIM_LOOP;                                     \
    }

/* Stands and looks at the enemies */
#define HERO_STAND_STILL(hero)                              \
    if (IN_PLAY(hero))                                      \
    {                                                       \
        sprite_set_action(hero, HERO_STAND, OWN_SPRITE, 0); \
        (hero)->sprite->flipX = 0;                          \
        (hero)->sprite->endMode = ANIM_LOOP;                \
    }

/* The peak of a jump onto the target: `rise` pixels above a target without any height, and the less above
 * it the higher the target is */
inline void Actor::jump_over(Actor *target, s32 rise)
{
    s32 top;

    if (target == &target->part->body)
    {
        top = target->ofsZ;
    }
    else
    {
        actor_load_touch_box(target, 0);
        top = target->boxMaxZ;
    }

    top += target->baseZ / ONE_PIXEL;
    top += DIV(rise * rise, rise + top * top / 64);
    arcHeight = top;
}

/* Lets these three bodies with all their children move, and the world's layers play their animations, at
 * `percent` of the normal speed */
inline void body_speed_set(Actor *a, Actor *b, Actor *partner, s32 percent)
{
    Actor *p;

    for (p = a; p != NULL; p = p->child)
        p->motionSpeed = percent * 0x100 / 100;

    for (p = b; p != NULL; p = p->child)
        p->motionSpeed = percent * 0x100 / 100;

    for (p = partner; p != NULL; p = p->child)
        p->motionSpeed = percent * 0x100 / 100;

    for (p = gWorld->layers; p != NULL; p = p->next)
    {
        if (p->sprite != NULL)
            p->sprite->animSpeed = percent * 16 / 100;
    }
}

/* The same while a timed button press is due: only for players who still have that help (`percent` 100:
 * back to normal) */
inline void body_speed_slow(Actor *a, Actor *b, Actor *partner, s32 percent)
{
    if (gWorld->slowPress)
        body_speed_set(a, b, partner, percent);
    else
        body_speed_set(a, b, partner, 100);
}

/* The part of its path (up to PATH_END) at which a jump is at its top; see parabola_height */
inline s32 parabola_top(s32 span, s32 offset)
{
    return DIV(offset << 14, span);
}

#endif /* GUARD_BATTLE_BROS_HERO_MOVES_H */
