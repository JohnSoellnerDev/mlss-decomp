#ifndef GUARD_BATTLE_BROS_TIMED_PRESS_H
#define GUARD_BATTLE_BROS_TIMED_PRESS_H

#include "battle/actor.h"
#include "battle/battle_engine.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "global.h"
#include "battle/bros/body_speed.h"
#include "battle/bros/body_steps.h"
#include "battle/bros/world_mode.h"
#include "struct/actor.h"
#include "struct/map_units.h"
#include "struct/sys.h"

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
        if (gWorld->brosFlags.slowPress)                      \
            body_speed_##percent(a, b, partner);              \
        else                                                  \
            body_speed_100(a, b, partner);                    \
                                                              \
        bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);   \
    }

/* Between the progresses `start` and `end` `shown` is displayed at (promptX, promptY) and pressing `key` is a
 * hit */
#define PRESS_WINDOW_SHOWN(mover, start, end, presser, shown, key, promptX, promptY, word, wordX, wordY, a, \
                           b, partner)                                                                      \
    if (step_in_window(mover, start, end))                                                                  \
    {                                                                                                       \
        hero_show_button(presser, shown, promptX, promptY, BUTTON_TAP);                                     \
        if (gSys.keys[1].pressed & (key))                                                                   \
        {                                                                                                   \
            battle_word_show(word, presser, wordX, wordY);                                                  \
            hero_hide_button(presser);                                                                      \
            press_mark_done(key);                                                                           \
            if (!press_others_open(key))                                                                    \
            {                                                                                               \
                body_speed_reset(a, b, partner);                                                            \
                bros_undim_background();                                                                    \
            }                                                                                               \
            SET_TIMING_RESULT(mover, TIMING_HIT);                                                           \
        }                                                                                                   \
    }

#define PRESS_WINDOW(mover, start, end, presser, key, promptX, promptY, word, wordX, wordY, a, b, partner) \
    PRESS_WINDOW_SHOWN(mover, start, end, presser, key, key, promptX, promptY, word, wordX, wordY, a, b,   \
                       partner)

/* The same without a word over the hero */
#define PRESS_WINDOW_QUIET(mover, start, end, presser, key, promptX, promptY, a, b, partner) \
    if (step_in_window(mover, start, end))                                                   \
    {                                                                                        \
        hero_show_button(presser, key, promptX, promptY, BUTTON_TAP);                        \
        if (gSys.keys[1].pressed & (key))                                                    \
        {                                                                                    \
            hero_hide_button(presser);                                                       \
            press_mark_done(key);                                                            \
            if (!press_others_open(key))                                                     \
            {                                                                                \
                body_speed_reset(a, b, partner);                                             \
                bros_undim_background();                                                     \
            }                                                                                \
                                                                                             \
            SET_TIMING_RESULT(mover, TIMING_HIT);                                            \
        }                                                                                    \
    }

/* The window before a run of presses: the first one only counts as a hit, and the button stays on the
 * screen */
#define PRESS_FIRST(mover, start, end, presser, key, promptX, promptY) \
    if (step_in_window(mover, start, end))                             \
    {                                                                  \
        hero_show_button(presser, key, promptX, promptY, BUTTON_MASH); \
        if (gSys.keys[1].pressed & (key))                              \
            SET_TIMING_RESULT(mover, TIMING_HIT);                      \
    }

/* `press` (TIMING_RESULT) was a hit, and `mover` is between the progresses `start` and `end` */
#define GOOD_PRESS_IN(press, mover, start, end) \
    ((press) != TIMING_PENDING && step_in_window(mover, start, end) && (press) == TIMING_HIT)

/* Between the progresses `start` and `end`: a hit on time leads to the state `next` at once */
#define ON_GOOD_PRESS(mover, start, end, next)                                                       \
    {                                                                                                \
        s32 result = TIMING_RESULT(mover);                                                           \
                                                                                                     \
        if (result != TIMING_PENDING && step_in_window(mover, start, end) && result > TIMING_MISSED) \
        {                                                                                            \
            SET_TIMING_RESULT(mover, TIMING_PENDING);                                                \
            enter_state(self, next);                                                                 \
            return;                                                                                  \
        }                                                                                            \
    }

/* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else only a
 * glimpse */
#define SHOW_ADVANCE_PROMPT(mario, x, y)                     \
    if (gWorld->mode.advance == ADVANCE_KNOWN)               \
        hero_show_button(mario, A_BUTTON, x, y, BUTTON_TAP); \
    else if (gWorld->mode.advance == ADVANCE_HINT)           \
    hero_show_button(mario, BUTTON_IF_LEARNT, x, y, BUTTON_TAP)

/* The window in which Mario's button leads on in the advanced form */
#define PRESS_WINDOW_ADVANCE(mover, start, end, hintX, hintY, wordX, wordY, mario, luigi, target) \
    if (step_in_window(mover, start, end))                                                        \
    {                                                                                             \
        SHOW_ADVANCE_PROMPT(mario, hintX, hintY);                                                 \
                                                                                                  \
        if (gSys.keys[1].pressed & A_BUTTON)                                                      \
        {                                                                                         \
            battle_word_show(WORD_ADVANCE, mario, wordX, wordY);                                  \
            hero_hide_button(mario);                                                              \
            press_mark_a_done();                                                                  \
                                                                                                  \
            if (!press_others_open(A_BUTTON))                                                     \
            {                                                                                     \
                body_speed_reset(mario, luigi, target);                                           \
                bros_undim_background();                                                          \
            }                                                                                     \
                                                                                                  \
            SET_TIMING_RESULT(mover, TIMING_HIT);                                                 \
        }                                                                                         \
    }

/* The window in which the attack splits: Luigi's button goes on with the normal form, Mario's with the
 * advanced one */
#define PRESS_WINDOW_FORK(mover, start, end, promptX, promptY, hintX, hintY, advWordX, advWordY, word, \
                          wordX, wordY, mario, luigi, target)                                          \
    if (step_in_window(mover, start, end))                                                             \
    {                                                                                                  \
        hero_show_button(luigi, B_BUTTON, promptX, promptY, BUTTON_TAP);                               \
        SHOW_ADVANCE_PROMPT(mario, hintX, hintY);                                                      \
        if (gWorld->mode.advance != ADVANCE_NONE && (gSys.keys[1].pressed & A_BUTTON))                 \
        {                                                                                              \
            battle_word_show(WORD_ADVANCE, mario, advWordX, advWordY);                                 \
            hero_hide_button(luigi);                                                                   \
            hero_hide_button(mario);                                                                   \
            press_mark_a_done();                                                                       \
            if (!press_b_open())                                                                       \
            {                                                                                          \
                body_speed_reset(mario, luigi, target);                                                \
                bros_undim_background();                                                               \
            }                                                                                          \
            SET_TIMING_RESULT(mover, TIMING_ADVANCED);                                                 \
        }                                                                                              \
        else if (gSys.keys[1].pressed & B_BUTTON)                                                      \
        {                                                                                              \
            battle_word_show(word, luigi, wordX, wordY);                                               \
            hero_hide_button(luigi);                                                                   \
            hero_hide_button(mario);                                                                   \
            press_mark_b_done();                                                                       \
            if (!press_a_open())                                                                       \
            {                                                                                          \
                body_speed_reset(mario, luigi, target);                                                \
                bros_undim_background();                                                               \
            }                                                                                          \
            SET_TIMING_RESULT(mover, TIMING_HIT);                                                      \
        }                                                                                              \
    }

/* The way on after such a window: `good` for Luigi's button, `advanced` for Mario's */
#define ON_FORKED_PRESS(mover, start, end, good, advanced)                 \
    {                                                                      \
        s32 result = TIMING_RESULT(mover);                                 \
                                                                           \
        if (result != TIMING_PENDING && step_in_window(mover, start, end)) \
        {                                                                  \
            if (result == TIMING_HIT)                                      \
            {                                                              \
                SET_TIMING_RESULT(mover, TIMING_PENDING);                  \
                enter_state(self, good);                                   \
                return;                                                    \
            }                                                              \
                                                                           \
            if (result == TIMING_ADVANCED)                                 \
            {                                                              \
                SET_TIMING_RESULT(mover, TIMING_PENDING);                  \
                enter_state(self, advanced);                               \
                return;                                                    \
            }                                                              \
        }                                                                  \
    }

/* A miss in such a window */
#define PRESS_FORK_MISSED(mover, end, wordX, wordY, mario, luigi, target)                      \
    if (step_reached(mover, end))                                                              \
    {                                                                                          \
        press_mark_b_done();                                                                   \
        SET_TIMING_RESULT(mover, TIMING_MISSED);                                               \
        body_speed_reset(mario, luigi, target);                                                \
        bros_undim_background();                                                               \
        hero_hide_button(luigi);                                                               \
        hero_hide_button(mario);                                                               \
    }                                                                                          \
    else if (actor_progress(mover) <= (end) && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON))) \
    {                                                                                          \
        press_mark_b_done();                                                                   \
                                                                                               \
        if (!press_a_open())                                                                   \
        {                                                                                      \
            SET_TIMING_RESULT(mover, TIMING_MISSED);                                           \
            hero_hide_button(mario);                                                           \
            body_speed_reset(mario, luigi, target);                                            \
            bros_undim_background();                                                           \
            hero_hide_button(luigi);                                                           \
            battle_word_show(WORD_MISS, luigi, wordX, wordY);                                  \
        }                                                                                      \
    }

/* A miss: no press until the progress `end`, or one before the window (or the other hero's button) */
#define PRESS_MISSED(mover, end, presser, key, wordX, wordY, a, b, partner)                   \
    if (step_reached(mover, end))                                                             \
    {                                                                                         \
        press_mark_done(key);                                                                 \
        SET_TIMING_RESULT(mover, TIMING_MISSED);                                              \
        body_speed_reset(a, b, partner);                                                      \
        bros_undim_background();                                                              \
        hero_hide_button(presser);                                                            \
    }                                                                                         \
    else if (actor_progress(mover) <= (end))                                                  \
    {                                                                                         \
        if ((gSys.keys[1].pressed & (key)) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON))) \
        {                                                                                     \
            press_mark_done(key);                                                             \
            if (!press_others_open(key))                                                      \
            {                                                                                 \
                SET_TIMING_RESULT(mover, TIMING_MISSED);                                      \
                body_speed_reset(a, b, partner);                                              \
                bros_undim_background();                                                      \
                hero_hide_button(presser);                                                    \
                battle_word_show(WORD_MISS, presser, wordX, wordY);                           \
            }                                                                                 \
        }                                                                                     \
    }

/* The same without a word over the hero */
#define PRESS_MISSED_QUIET(mover, end, presser, key, a, b, partner)                           \
    if (step_reached(mover, end))                                                             \
    {                                                                                         \
        press_mark_done(key);                                                                 \
        SET_TIMING_RESULT(mover, TIMING_MISSED);                                              \
        body_speed_reset(a, b, partner);                                                      \
        bros_undim_background();                                                              \
        hero_hide_button(presser);                                                            \
    }                                                                                         \
    else if (actor_progress(mover) <= (end))                                                  \
    {                                                                                         \
        if ((gSys.keys[1].pressed & (key)) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON))) \
        {                                                                                     \
            press_mark_done(key);                                                             \
            if (!press_others_open(key))                                                      \
            {                                                                                 \
                SET_TIMING_RESULT(mover, TIMING_MISSED);                                      \
                body_speed_reset(a, b, partner);                                              \
                bros_undim_background();                                                      \
                hero_hide_button(presser);                                                    \
            }                                                                                 \
        }                                                                                     \
    }

/* A whole press: everything slows down from `slowStart` on, pressing `key` between `pressStart` and
 * `pressEnd` is a hit, and later or earlier it is a miss. The path of `mover` goes on until `pressEnd`, if
 * that lies behind its end. */
#define TIMED_PRESS(mover, slowStart, percent, pressStart, pressEnd, presser, key, promptX, promptY, word,   \
                    wordX, wordY, mario, luigi, target)                                                      \
    if (actor_progress(mover) < pressEnd)                                                                    \
        (mover)->flags.arrived = 0;                                                                          \
    if (TIMING_RESULT(mover) == TIMING_PENDING)                                                              \
    {                                                                                                        \
        PRESS_SLOW_DOWN(mover, slowStart, percent, mario, luigi, target);                                    \
        PRESS_WINDOW(mover, pressStart, pressEnd, presser, key, promptX, promptY, word, wordX, wordY, mario, \
                     luigi, target);                                                                         \
    }                                                                                                        \
    if (TIMING_RESULT(mover) == TIMING_PENDING)                                                              \
    {                                                                                                        \
        PRESS_MISSED(mover, pressEnd, presser, key, wordX, wordY, mario, luigi, target);                     \
    }

/* The blow after such a window (`start` to `end`): a hit counts as step `goodStep` of the attack and shows
 * `goodEffect`, a miss as `weakStep` with `weakEffect`; `hits` are the other HIT_ flags. Leaves the state
 * when the hero is hurt by it. `weakPos` (x, y, z) is where the effect of a miss appears. */
#define PRESS_HIT_AT(hero, start, end, target, hits, weakStep, goodStep, weakEffect, weakPos, goodEffect) \
    {                                                                                                     \
        s32 result = TIMING_RESULT(hero);                                                                 \
                                                                                                          \
        if (result != TIMING_PENDING && step_in_window(hero, start, end))                                 \
        {                                                                                                 \
            s32 hit;                                                                                      \
            s32 contact;                                                                                  \
                                                                                                          \
            if (result > TIMING_MISSED)                                                                   \
            {                                                                                             \
                hit = (hits) | HIT_STEP(goodStep);                                                        \
                SET_HIT_STATUS(hero, 0, FIXED(1));                                                        \
            }                                                                                             \
            else                                                                                          \
            {                                                                                             \
                hit = (hits) | HIT_STEP(weakStep);                                                        \
                SET_HIT_STATUS(hero, 0, FIXED(1));                                                        \
            }                                                                                             \
                                                                                                          \
            contact = bro_attack_hit(hero, target, 0, 0, hit);                                            \
            (hero)->count++;                                                                              \
                                                                                                          \
            if (!(hit & HIT_PIERCES) && contact == 1)                                                     \
            {                                                                                             \
                hero_start_return(hero);                                                                  \
                return;                                                                                   \
            }                                                                                             \
                                                                                                          \
            if (result > TIMING_MISSED)                                                                   \
                effect_spawn_at(goodEffect, POS_PX(hero), target);                                        \
            else                                                                                          \
                effect_spawn_at(weakEffect, weakPos, target);                                             \
                                                                                                          \
            SET_TIMING_RESULT(hero, TIMING_PENDING);                                                      \
            (hero)->flags.arrived = 1;                                                                    \
        }                                                                                                 \
    }

#define PRESS_HIT(hero, start, end, target, hits, weakStep, goodStep, weakEffect, goodEffect) \
    PRESS_HIT_AT(hero, start, end, target, hits, weakStep, goodStep, weakEffect, POS_PX(hero), goodEffect)

/* The one press of a solo attack: `key` between the progresses `start` and `end`. Nothing slows down or shows
 * the button. */
#define PRESS_ALONE(hero, key, start, end)                                                               \
    if (TIMING_RESULT(hero) == TIMING_PENDING)                                                           \
    {                                                                                                    \
        if (step_in_window(hero, start, end) && (gSys.keys[1].pressed & (key)))                          \
            SET_TIMING_RESULT(hero, TIMING_HIT);                                                         \
        if (TIMING_RESULT(hero) == TIMING_PENDING)                                                       \
        {                                                                                                \
            if (step_reached(hero, end))                                                                 \
            {                                                                                            \
                press_mark_done(key);                                                                    \
                SET_TIMING_RESULT(hero, TIMING_MISSED);                                                  \
            }                                                                                            \
            else if ((hero)->progress <= (end) &&                                                        \
                     ((gSys.keys[1].pressed & (key)) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))) \
            {                                                                                            \
                press_mark_done(key);                                                                    \
                if (!press_others_open(key))                                                             \
                    SET_TIMING_RESULT(hero, TIMING_MISSED);                                              \
            }                                                                                            \
        }                                                                                                \
    }

/* The random windows of PICK_NEXT_WINDOW; `startField` is dy of Mario. */
#define PICK_RANDOM_WINDOW(mario, startField, range) \
    {                                                \
        const s8 *bounds = range;                    \
        s32 start;                                   \
        s32 end;                                     \
                                                     \
        RAND_BETWEEN(start, bounds[0], bounds[2]);   \
        startField = start;                          \
        RAND_BETWEEN(end, bounds[1], bounds[3]);     \
        mario->dh = end;                             \
    }

/* The next press of an advanced form that goes on round after round: dy and dh of Mario get the frames from
 * the end of the path to the start and the end of the window. The first `known` rounds have fixed windows
 * (start, end), the later ones random ones out of `range` (lowest start and end, highest start and end).
 * Needs hero_inline.h. */
#define PICK_NEXT_WINDOW(mario, startField, known, first, range) \
    {                                                            \
        s16 round = TIMING_COUNT(mario);                         \
                                                                 \
        if ((u16)round < known)                                  \
        {                                                        \
            mario->dy = first[round][0];                         \
            mario->dh = first[TIMING_COUNT(mario)][1];           \
        }                                                        \
        else                                                     \
        {                                                        \
            PICK_RANDOM_WINDOW(mario, startField, range)         \
        }                                                        \
    }

#endif /* GUARD_BATTLE_BROS_TIMED_PRESS_H */
