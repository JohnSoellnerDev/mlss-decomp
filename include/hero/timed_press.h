#ifndef GUARD_HERO_TIMED_PRESS_H
#define GUARD_HERO_TIMED_PRESS_H

#include "gfx/sprite_objects.h"
#include "global.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "struct/actor.h"
#include "globals.h"

/* The parts of a hero's move that wait for a button: `mover` is the hero whose path runs and keeps the
 * TIMING_RESULT, `presser` the one whose button `key` is due; `a`, `b` and `partner` are the bodies that slow
 * down for it. They are macros because the compiler treats the constants of inline functions differently. */

/* A key of these brings in the other button, too, when the move is done with both (World.mode) */
#define PRESS_KEY_A_OR_BOTH 0xFF000001
#define PRESS_KEY_B_OR_BOTH 0xFF000002

/* From progress `start` on everything runs at `percent` of its speed, as far as the player has that help */
#define PRESS_SLOW_DOWN(mover, start, percent, a, b, partner) \
    if (step_reached(mover, start))                           \
    {                                                         \
        if (gWorld->brosFlags.bits.slowPress)                 \
            body_speed_##percent(a, b, partner);              \
        else                                                  \
            body_speed_100(a, b, partner);                    \
        sprite_objects_draw_obj_tiles(0x4C, 0xC);             \
    }

/* Between the progresses `start` and `end` the button is shown at (promptX, promptY) and a press is a hit */
#define PRESS_WINDOW(mover, start, end, presser, key, promptX, promptY, pose, poseX, poseY, a, b, partner) \
    if (step_in_window(mover, start, end))                                                                 \
    {                                                                                                      \
        set_body_part(presser, key, promptX, promptY, 0);                                                  \
        if (gSys.keys[1].pressed & (key))                                                                  \
        {                                                                                                  \
            body_set_pose(pose, presser, poseX, poseY);                                                    \
            obj_free_parts(presser);                                                                       \
            press_mark_done(key);                                                                          \
            if (!press_others_open(key))                                                                   \
            {                                                                                              \
                body_speed_reset(a, b, partner);                                                           \
                display_flush();                                                                           \
            }                                                                                              \
            SET_TIMING_RESULT(mover, TIMING_HIT);                                                          \
        }                                                                                                  \
    }

/* A miss: no press until the progress `end`, or one before the window (or the other hero's button) */
#define PRESS_MISSED(mover, end, presser, key, poseX, poseY, a, b, partner) \
    if (step_reached(mover, end))                                           \
    {                                                                       \
        press_mark_done(key);                                               \
        SET_TIMING_RESULT(mover, TIMING_MISSED);                            \
        body_speed_reset(a, b, partner);                                    \
        display_flush();                                                    \
        obj_free_parts(presser);                                            \
    }                                                                       \
    else if ((mover)->progress <= (end))                                    \
    {                                                                       \
        if ((gSys.keys[1].pressed & (key)) || (gSys.keys[1].pressed & 3))   \
        {                                                                   \
            press_mark_done(key);                                           \
            if (!press_others_open(key))                                    \
            {                                                               \
                SET_TIMING_RESULT(mover, TIMING_MISSED);                    \
                body_speed_reset(a, b, partner);                            \
                display_flush();                                            \
                obj_free_parts(presser);                                    \
                body_set_pose(6, presser, poseX, poseY);                    \
            }                                                               \
        }                                                                   \
    }

/* The one press of a solo attack: `key` between the progresses `start` and `end`. Nothing slows down or shows the
 * button. */
#define PRESS_ALONE(hero, key, start, end)                                           \
    if (TIMING_RESULT(hero) == TIMING_PENDING)                                       \
    {                                                                                \
        if (step_in_window(hero, start, end) && (gSys.keys[1].pressed & (key)))      \
            SET_TIMING_RESULT(hero, TIMING_HIT);                                     \
        if (TIMING_RESULT(hero) == TIMING_PENDING)                                   \
        {                                                                            \
            if (step_reached(hero, end))                                             \
            {                                                                        \
                press_mark_done(key);                                                \
                SET_TIMING_RESULT(hero, TIMING_MISSED);                              \
            }                                                                        \
            else if ((hero)->progress <= (end) &&                                    \
                     ((gSys.keys[1].pressed & (key)) || (gSys.keys[1].pressed & 3))) \
            {                                                                        \
                press_mark_done(key);                                                \
                if (!press_others_open(key))                                         \
                    SET_TIMING_RESULT(hero, TIMING_MISSED);                          \
            }                                                                        \
        }                                                                            \
    }

#endif // GUARD_HERO_TIMED_PRESS_H
