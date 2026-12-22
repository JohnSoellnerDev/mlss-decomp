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

/* Between the progresses `start` and `end` `shown` is displayed at (promptX, promptY) and pressing `key` is a hit */
#define PRESS_WINDOW_SHOWN(mover, start, end, presser, shown, key, promptX, promptY, pose, poseX, poseY, a, \
                           b, partner)                                                                      \
    if (step_in_window(mover, start, end))                                                                  \
    {                                                                                                       \
        set_body_part(presser, shown, promptX, promptY, 0);                                                 \
        if (gSys.keys[1].pressed & (key))                                                                   \
        {                                                                                                   \
            body_set_pose(pose, presser, poseX, poseY);                                                     \
            obj_free_parts(presser);                                                                        \
            press_mark_done(key);                                                                           \
            if (!press_others_open(key))                                                                    \
            {                                                                                               \
                body_speed_reset(a, b, partner);                                                            \
                display_flush();                                                                            \
            }                                                                                               \
            SET_TIMING_RESULT(mover, TIMING_HIT);                                                           \
        }                                                                                                   \
    }
#define PRESS_WINDOW(mover, start, end, presser, key, promptX, promptY, pose, poseX, poseY, a, b, partner) \
    PRESS_WINDOW_SHOWN(mover, start, end, presser, key, key, promptX, promptY, pose, poseX, poseY, a, b,   \
                       partner)

/* The same without a word over the hero */
#define PRESS_WINDOW_QUIET(mover, start, end, presser, key, promptX, promptY, a, b, partner) \
    if (step_in_window(mover, start, end))                                                   \
    {                                                                                        \
        set_body_part(presser, key, promptX, promptY, 0);                                    \
        if (gSys.keys[1].pressed & (key))                                                    \
        {                                                                                    \
            obj_free_parts(presser);                                                         \
            press_mark_done(key);                                                            \
            if (!press_others_open(key))                                                     \
            {                                                                                \
                body_speed_reset(a, b, partner);                                             \
                display_flush();                                                             \
            }                                                                                \
            SET_TIMING_RESULT(mover, TIMING_HIT);                                            \
        }                                                                                    \
    }

/* The window before a run of presses: the first one only counts as a hit, and the button stays on the screen */
#define PRESS_FIRST(mover, start, end, presser, key, promptX, promptY) \
    if (step_in_window(mover, start, end))                             \
    {                                                                  \
        set_body_part(presser, key, promptX, promptY, 1);              \
        if (gSys.keys[1].pressed & (key))                              \
            SET_TIMING_RESULT(mover, TIMING_HIT);                      \
    }

/* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else only a glimpse */
#define SHOW_ADVANCE_PROMPT(mario, x, y)                \
    if (gWorld->mode.bits.advance == ADVANCE_KNOWN)     \
        set_body_part(mario, A_BUTTON, x, y, 0);        \
    else if (gWorld->mode.bits.advance == ADVANCE_HINT) \
    set_body_part(mario, 0xFF000000, x, y, 0)

/* The window in which Mario's button leads on in the advanced form */
#define PRESS_WINDOW_ADVANCE(mover, start, end, hintX, hintY, poseX, poseY, mario, luigi, target) \
    if (step_in_window(mover, start, end))                                                        \
    {                                                                                             \
        SHOW_ADVANCE_PROMPT(mario, hintX, hintY);                                                 \
        if (gSys.keys[1].pressed & A_BUTTON)                                                      \
        {                                                                                         \
            body_set_pose(7, mario, poseX, poseY);                                                \
            obj_free_parts(mario);                                                                \
            press_mark_a_done();                                                                  \
            if (!press_others_open(A_BUTTON))                                                     \
            {                                                                                     \
                body_speed_reset(mario, luigi, target);                                           \
                display_flush();                                                                  \
            }                                                                                     \
            SET_TIMING_RESULT(mover, TIMING_HIT);                                                 \
        }                                                                                         \
    }

/* The window in which the attack splits: Luigi's button goes on with the normal form, Mario's with the advanced one */
#define PRESS_WINDOW_FORK(mover, start, end, promptX, promptY, hintX, hintY, advPoseX, advPoseY, pose, \
                          poseX, poseY, mario, luigi, target)                                          \
    if (step_in_window(mover, start, end))                                                             \
    {                                                                                                  \
        set_body_part(luigi, B_BUTTON, promptX, promptY, 0);                                           \
        SHOW_ADVANCE_PROMPT(mario, hintX, hintY);                                                      \
        if (gWorld->mode.bits.advance != ADVANCE_NONE && (gSys.keys[1].pressed & A_BUTTON))            \
        {                                                                                              \
            body_set_pose(7, mario, advPoseX, advPoseY);                                               \
            obj_free_parts(luigi);                                                                     \
            obj_free_parts(mario);                                                                     \
            press_mark_a_done();                                                                       \
            if (!press_b_open())                                                                       \
            {                                                                                          \
                body_speed_reset(mario, luigi, target);                                                \
                display_flush();                                                                       \
            }                                                                                          \
            SET_TIMING_RESULT(mover, TIMING_ADVANCED);                                                 \
        }                                                                                              \
        else if (gSys.keys[1].pressed & B_BUTTON)                                                      \
        {                                                                                              \
            body_set_pose(pose, luigi, poseX, poseY);                                                  \
            obj_free_parts(luigi);                                                                     \
            obj_free_parts(mario);                                                                     \
            press_mark_b_done();                                                                       \
            if (!press_a_open())                                                                       \
            {                                                                                          \
                body_speed_reset(mario, luigi, target);                                                \
                display_flush();                                                                       \
            }                                                                                          \
            SET_TIMING_RESULT(mover, TIMING_HIT);                                                      \
        }                                                                                              \
    }

/* A miss in such a window */
#define PRESS_FORK_MISSED(mover, end, poseX, poseY, mario, luigi, target)                  \
    if (step_reached(mover, end))                                                          \
    {                                                                                      \
        press_mark_b_done();                                                               \
        SET_TIMING_RESULT(mover, TIMING_MISSED);                                           \
        body_speed_reset(mario, luigi, target);                                            \
        display_flush();                                                                   \
        obj_free_parts(luigi);                                                             \
        obj_free_parts(mario);                                                             \
    }                                                                                      \
    else if ((mover)->progress <= (end) && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON))) \
    {                                                                                      \
        press_mark_b_done();                                                               \
        if (!press_a_open())                                                               \
        {                                                                                  \
            SET_TIMING_RESULT(mover, TIMING_MISSED);                                       \
            obj_free_parts(mario);                                                         \
            body_speed_reset(mario, luigi, target);                                        \
            display_flush();                                                               \
            obj_free_parts(luigi);                                                         \
            body_set_pose(6, luigi, poseX, poseY);                                         \
        }                                                                                  \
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

/* The same without a word over the hero */
#define PRESS_MISSED_QUIET(mover, end, presser, key, a, b, partner)       \
    if (step_reached(mover, end))                                         \
    {                                                                     \
        press_mark_done(key);                                             \
        SET_TIMING_RESULT(mover, TIMING_MISSED);                          \
        body_speed_reset(a, b, partner);                                  \
        display_flush();                                                  \
        obj_free_parts(presser);                                          \
    }                                                                     \
    else if ((mover)->progress <= (end))                                  \
    {                                                                     \
        if ((gSys.keys[1].pressed & (key)) || (gSys.keys[1].pressed & 3)) \
        {                                                                 \
            press_mark_done(key);                                         \
            if (!press_others_open(key))                                  \
            {                                                             \
                SET_TIMING_RESULT(mover, TIMING_MISSED);                  \
                body_speed_reset(a, b, partner);                          \
                display_flush();                                          \
                obj_free_parts(presser);                                  \
            }                                                             \
        }                                                                 \
    }

/* The blow after such a window: a hit counts as step `goodStep` of the attack and shows `goodEffect`, a miss as
 * `weakStep` with `weakEffect`; `hits` are the other HIT_ flags. Leaves the state when the hero is hurt by it. */
#define PRESS_HIT(hero, target, press, hits, weakStep, goodStep, weakEffect, goodEffect) \
    {                                                                                    \
        s32 hit;                                                                         \
        s32 contact;                                                                     \
                                                                                         \
        if ((press) > TIMING_MISSED)                                                     \
        {                                                                                \
            hit = (hits) | HIT_STEP(goodStep);                                           \
            SET_HIT_STATUS(hero, 0, 0x100);                                              \
        }                                                                                \
        else                                                                             \
        {                                                                                \
            hit = (hits) | HIT_STEP(weakStep);                                           \
            SET_HIT_STATUS(hero, 0, 0x100);                                              \
        }                                                                                \
        contact = resolve_contact_action(hero, target, 0, 0, hit);                       \
        (hero)->count++;                                                                 \
        if (!(hit & HIT_PIERCES) && contact == 1)                                        \
        {                                                                                \
            hero_start_return(hero);                                                     \
            return;                                                                      \
        }                                                                                \
        if ((press) > TIMING_MISSED)                                                     \
            effect_spawn_at(goodEffect, POS_PX(hero), target);                           \
        else                                                                             \
            effect_spawn_at(weakEffect, POS_PX(hero), target);                           \
        SET_TIMING_RESULT(hero, TIMING_PENDING);                                         \
        (hero)->flags.bits.absTarget = 1;                                                \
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
