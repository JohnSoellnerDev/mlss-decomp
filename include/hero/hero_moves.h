#ifndef GUARD_HERO_HERO_MOVES_H
#define GUARD_HERO_HERO_MOVES_H

#include "actor/actor_candidates.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"

/* The last steps of a hero's action. They are macros because the compiler orders the arguments of the calls
 * differently in inline functions. */

/* Starts an action of a picture: once, holding the last frame, or over and over */
#define ACTOR_PLAY_ONCE(actor, action, picture)            \
    {                                                      \
        sprite_set_action(actor, action, picture, 0);      \
        (actor)->sprite->flags.bits.mode = ANIM_HOLD_LAST; \
    }
#define ACTOR_PLAY_LOOP(actor, action, picture)       \
    {                                                 \
        sprite_set_action(actor, action, picture, 0); \
        (actor)->sprite->flags.bits.mode = ANIM_LOOP; \
    }

/* Bends the path the actor has just got (place_targets) into a jump onto the target's top. The higher that
 * is, the less the jump rises above it: by rise / (top * top / 64 + flat) pixels. */
#define JUMP_ON_TOP(actor, target, rise, flat, speed) \
    {                                                 \
        s32 top;                                      \
                                                      \
        if ((target) == &(target)->part->body)        \
            top = (target)->ofsZ;                     \
        else                                          \
        {                                             \
            find_frame_entry(target, 0);              \
            top = (target)->boxMaxZ;                  \
        }                                             \
        top += (target)->baseZ / 0x100;               \
        top += DIV(rise, top * top / 64 + (flat));    \
        (actor)->arcHeight = top;                     \
        set_motion_offsets(actor, speed);             \
    }

/* What a hero does as long as it is in play */
#define HERO_PLAY_ONCE(hero, action, picture)       \
    {                                               \
        if (ACTOR_ACTIVE(hero))                     \
            ACTOR_PLAY_ONCE(hero, action, picture); \
    }
#define HERO_PLAY_LOOP(hero, action, picture)       \
    {                                               \
        if (ACTOR_ACTIVE(hero))                     \
            ACTOR_PLAY_LOOP(hero, action, picture); \
    }
#define HERO_START_PATH(hero, frames) \
    {                                 \
        if (ACTOR_ACTIVE(hero))       \
            START_PATH(hero, frames); \
    }

/* Starts an action of the hero's own sprite */
#define HERO_SET_ACTION(body, action)                         \
    {                                                         \
        if ((body)->part->id == PART_ID_MARIO)                \
            sprite_set_action(body, action, SPRITE_MARIO, 0); \
        else                                                  \
            sprite_set_action(body, action, SPRITE_LUIGI, 0); \
    }

/* One of them, once, as long as the hero is in play */
#define HERO_ACT_ONCE(hero, action)                           \
    {                                                         \
        if (ACTOR_ACTIVE(hero))                               \
        {                                                     \
            HERO_SET_ACTION(hero, action);                    \
            (hero)->sprite->flags.bits.mode = ANIM_HOLD_LAST; \
        }                                                     \
    }

/* The hero stands at rest */
#define HERO_SET_REST(body)                                            \
    {                                                                  \
        if ((body)->part->id == PART_ID_MARIO)                         \
            sprite_set_action(body, HERO_STAND, SPRITE_MARIO_REST, 0); \
        else                                                           \
            sprite_set_action(body, HERO_STAND, SPRITE_LUIGI_REST, 0); \
    }

/* Sends the hero back to its place in the line-up */
#define HERO_WALK_HOME(body, speed)             \
    {                                           \
        struct ActorPart *home = (body)->part;  \
        place_targets(body, HOME_PX(home), -1); \
        set_motion_start(body, speed);          \
    }

/* Gives the hero its resting pose, turned the way it is going */
#define HERO_REST_POSE(body)                                   \
    {                                                          \
        HERO_SET_REST(body);                                   \
        (body)->sprite->oam.bits.flipX = PATH_GOES_LEFT(body); \
        (body)->sprite->flags.bits.mode = ANIM_LOOP;           \
    }

#define HERO_REST(hero)           \
    {                             \
        if (ACTOR_ACTIVE(hero))   \
            HERO_REST_POSE(hero); \
    }

/* Ends the hero's action once its last move is over */
#define HERO_END_ACTION(body)       \
    {                               \
        (body)->state = NULL;       \
        enter_finish_rebuild(body); \
    }

/* The hero (if it is in play) takes its resting pose and ends its action */
#define HERO_REST_AND_END(body)    \
    {                              \
        if (ACTOR_ACTIVE(body))    \
            HERO_REST_POSE(body);  \
        if (ACTOR_ACTIVE(body))    \
            HERO_END_ACTION(body); \
    }

/* The hero (if it is in play) goes back to its place and ends its action */
#define HERO_RETURN_HOME(body, speed)    \
    {                                    \
        if (ACTOR_ACTIVE(body))          \
            HERO_WALK_HOME(body, speed); \
        HERO_REST_AND_END(body);         \
    }

#endif // GUARD_HERO_HERO_MOVES_H
