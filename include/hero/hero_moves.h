#ifndef GUARD_HERO_HERO_MOVES_H
#define GUARD_HERO_HERO_MOVES_H

#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"

/* The last steps of a hero's action. They are macros because the compiler orders the arguments of the calls
 * differently in inline functions. */

/* Starts an action of the hero's own sprite */
#define HERO_SET_ACTION(body, action)                         \
    {                                                         \
        if ((body)->part->id == PART_ID_MARIO)                \
            sprite_set_action(body, action, SPRITE_MARIO, 0); \
        else                                                  \
            sprite_set_action(body, action, SPRITE_LUIGI, 0); \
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
#define HERO_WALK_HOME(body, speed)                                                             \
    {                                                                                           \
        struct ActorPart *home = (body)->part;                                                  \
        place_targets(body, home->homeX / 0x100, home->homeY / 0x100, home->homeZ / 0x100, -1); \
        set_motion_start(body, speed);                                                          \
    }

/* Gives the hero its resting pose, turned the way it is going */
#define HERO_REST_POSE(body)                                   \
    {                                                          \
        HERO_SET_REST(body);                                   \
        (body)->sprite->oam.bits.flipX = PATH_GOES_LEFT(body); \
        (body)->sprite->flags.bits.mode = 0;                   \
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
