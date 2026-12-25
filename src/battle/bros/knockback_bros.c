/* Knockback Bros. (gLuigiBrosAttacks[3]): Luigi hammers Mario flat (B), bats him at the target (B), and Mario
 * kicks himself off it (A). A while Mario is flat starts the advanced form, in which Luigi bats him back
 * time and again, in rounds of A and B with ever other windows. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_engine.h"
#include "battle/bros/body_steps.h"
#include "battle/bros/hero_inline.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/knockback_bros.h"
#include "battle/bros/pair_start.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

/* ==========================================================================
 * The normal form
 * ========================================================================== */

/* The first state of Knockback Bros. */
u32 knockback_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, knockback_bros_line_up);
    return 1;
}

void knockback_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_KNOCKBACK;
    gWorld->mode.advance =
        (gParty->bros[PARTY_LUIGI].hintHammer & 1) + (gParty->bros[PARTY_LUIGI].advancedHammer & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_WIND_UP, -1);

    if (ACTOR_ACTIVE(mario))
    {
        AIM_NEAR_HOME(mario, 8, 16);
        path_set_speed(mario, FIXED(2));
    }

    HERO_PLAY_LOOP(mario, KNOCKBACK_SPIN_OVER, SPRITE_MARIO_KNOCKBACK);
    if (ACTOR_ACTIVE(mario))
    {
        mario->state = NULL;
        actor_finish_path(mario);
    }

    if (ACTOR_ACTIVE(luigi))
    {
        AIM_NEAR_HOME(luigi, -10, -16);
        path_set_speed(luigi, FIXED(2));
    }

    HERO_PLAY_LOOP(luigi, KNOCKBACK_SPIN_OVER, SPRITE_LUIGI_KNOCKBACK);
    self->state = knockback_bros_luigi_arrive;
}

void knockback_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        HERO_START_PATH(luigi, 16);
        self->state = knockback_bros_get_ready;
    }
}

void knockback_bros_get_ready(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_WHIRL, SPRITE_LUIGI_KNOCKBACK);
        HERO_STAND(mario);
        self->state = knockback_bros_raise_hammer;
    }
}

void knockback_bros_raise_hammer(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.animDone)
    {
        HERO_PLAY_LOOP(luigi, LUIGI_KNOCKBACK_HOLD, SPRITE_LUIGI_KNOCKBACK);
        HERO_START_PATH(luigi, 20);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = knockback_bros_hammer_mario;
    }
}

void knockback_bros_hammer_mario(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(luigi);

    TIMED_PRESS(luigi, pressStart, 20, pressStart, pressEnd, luigi, B_BUTTON, 0, 20, WORD_OK, 0, -40, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, pressStart, pressEnd, knockback_bros_strike)

    if (!luigi->flags.arrived)
        return;

    HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_BREAK, SPRITE_LUIGI_KNOCKBACK);
    HERO_START_PATH(luigi, 7);
    self->state = knockback_bros_missed_start;
}

/* Luigi knocks Mario over, then sideways into the target. */
void knockback_bros_missed_start(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_COWER, SPRITE_MARIO_KNOCKBACK);
        effect_spawn_at(EFFECT_NONE, POS_PX(mario), mario);
        self->state = knockback_bros_missed_swing;
    }
}

void knockback_bros_missed_swing(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_SWING_HANDLE, SPRITE_LUIGI_KNOCKBACK);
        HERO_START_PATH(luigi, 35);
        self->state = knockback_bros_missed_push;
    }
}

void knockback_bros_missed_push(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        effect_spawn_at(EFFECT_NONE, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(target) - 10, AIM_Y(target), 0, -1);
            path_set_speed(mario, FIXED(4));
        }

        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_STAGGER, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_missed_hit;
    }
}

void knockback_bros_missed_hit(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_HIT, -1);
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_PIERCES | HIT_REACHES |
                       HIT_POPUP_ON_GROUND);
        SPAWN_HIT_EFFECT_AT(EFFECT_WEAK_HIT, target, 4, 16);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_FALL_FLAT, SPRITE_MARIO_KNOCKBACK);

        self->state = knockback_bros_missed_recoil;
    }
}

void knockback_bros_missed_recoil(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.animDone)
    {
        if (mario->baseZ == 0)
        {
            if (ACTOR_ACTIVE(mario))
                mario->state = knockback_bros_missed_return;
        }
        else
        {
            if (ACTOR_ACTIVE(mario))
            {
                path_set_end(mario, AIM_X(mario) - 58, AIM_Y(mario), 0, -1);
                SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 8, FIXED(5));
            }

            SET_TIMING_RESULT(mario, TIMING_PENDING);
            self->state = knockback_bros_missed_fall;
        }
    }
}

void knockback_bros_missed_fall(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (arc_top_reached(mario) && ACTOR_ACTIVE(mario))
    {
        HERO_SET_ACTION(mario, HERO_FALL);
        mario->sprite->flags.mode = ANIM_HOLD_LAST;
    }

    if (mario->flags.arrived)
    {
        HERO_PLAY_ONCE(mario, HERO_LAND, SPRITE_MARIO);
        effect_spawn_at(EFFECT_FALL_FLAT, POS_PX(mario), mario);
        self->state = knockback_bros_missed_land;
    }
}

void knockback_bros_missed_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

void knockback_bros_strike(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_POUND, SPRITE_LUIGI_KNOCKBACK);
    HERO_START_PATH(luigi, 2);
    self->state = knockback_bros_strike_wait;
}

void knockback_bros_strike_wait(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_SOFT_LANDING, -1);
        HERO_START_PATH(mario, 24);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_bros_flatten;
    }
}

/* Mario shrinks flat; meanwhile A starts the advanced form. */
void knockback_bros_flatten(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 pressStart;
    s32 full;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    pressStart = 0;
    full = PATH_END;
    path_advance_flagged(mario);
    mario->sprite->scaleY = FIXED(1.0625) - mario->progress / 64;

    if (gWorld->mode.advance != ADVANCE_NONE)
    {
        if (mario->progress < end)
            mario->flags.arrived = 0;

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            if (gWorld->mode.advance != ADVANCE_NONE && step_reached(mario, 0))
            {
                if (gWorld->brosFlags.slowPress)
                    body_speed_20(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);

                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            PRESS_WINDOW_ADVANCE(mario, pressStart, full, 24, 0, 22, 0, mario, luigi, target);

            if (TIMING_RESULT(mario) == TIMING_PENDING)
            {
                PRESS_MISSED(mario, end, mario, A_BUTTON, 22, 0, mario, luigi, target);
            }
        }

        ON_GOOD_PRESS(mario, pressStart, full, knockback_adv_start)
    }

    if (!mario->flags.arrived)
        return;

    mario->sprite->scaleY = FIXED(1);
    HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_FLATTENED, SPRITE_MARIO_KNOCKBACK);
    HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_LIFT, SPRITE_LUIGI_KNOCKBACK);
    self->state = knockback_bros_draw_back;
}

void knockback_bros_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_BAT_AGAIN, SPRITE_LUIGI_KNOCKBACK);
        HERO_START_PATH(mario, 10);
        SET_TIMING_RESULT(mario, TIMING_PENDING);

        self->state = knockback_bros_bat;
    }
}

void knockback_bros_bat(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_advance_flagged(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 8;
    pressEnd += perFrame * 2;

    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, luigi, B_BUTTON, 20, 0, WORD_GOOD, 0, -40, mario,
                luigi, target);
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_bros_shoot)

    if (!mario->flags.arrived)
        return;

    play_sound(SE_HAMMER_HIT, -1);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 10, AIM_Y(target) + 3, AIM_Z(target) - 21, -1);
        JUMP_ON_TOP(mario, target, -5, FIXED(6));
    }

    HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK);
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = knockback_bros_weak_fly;
}

void knockback_bros_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_HIT, -1);
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_PIERCES | HIT_REACHES |
                       HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(EFFECT_WEAK_HIT, target, 4, 16);

        if (ACTOR_ACTIVE(mario))
        {
            AIM_NEAR_HOME(mario, 9, 16);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 32, FIXED(4));
        }

        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_weak_land;
    }
}

void knockback_bros_weak_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_weak_return;
    }
}

void knockback_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

/* ==========================================================================
 * The advanced form
 * ========================================================================== */

void knockback_adv_start(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->mode.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    mario->sprite->scaleY = FIXED(1);
    HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_BOUNCE, SPRITE_MARIO_KNOCKBACK);
    HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_LIFT, SPRITE_LUIGI_KNOCKBACK);

    self->state = knockback_adv_draw_back;
}

void knockback_adv_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_BAT_AGAIN, SPRITE_LUIGI_KNOCKBACK);
        HERO_START_PATH(mario, 10);
        SET_TIMING_RESULT(mario, TIMING_PENDING);

        self->state = knockback_adv_bat;
    }
}

void knockback_adv_bat(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_advance_flagged(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 8;
    pressEnd += perFrame * 2;

    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, WORD_GOOD, 0, -40, mario,
                luigi, target);
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_shoot)

    if (!mario->flags.arrived)
        return;

    play_sound(SE_HAMMER_HIT, -1);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 10, AIM_Y(target) + 3, AIM_Z(target) - 21, -1);
        path_set_speed(mario, FIXED(6));
    }

    HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK);
    self->state = knockback_adv_weak_hit;
}

void knockback_adv_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_HIT, -1);
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_PIERCES | HIT_REACHES |
                       HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(EFFECT_WEAK_HIT_2, target, 6, 20);

        if (ACTOR_ACTIVE(mario))
        {
            AIM_NEAR_HOME(mario, 9, 16);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 32, FIXED(4));
        }

        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_adv_weak_land;
    }
}

void knockback_adv_weak_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_adv_weak_return;
    }
}

void knockback_adv_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

/* ==========================================================================
 * The normal form
 * ========================================================================== */

/* PICK_NEXT_WINDOW as it is compiled here */
#define PICK_NEXT_KNOCKBACK(mario, startField, known, first, range) \
    do                                                              \
    {                                                               \
        s32 round = TIMING_COUNT(mario);                            \
                                                                    \
        if (round < known)                                          \
        {                                                           \
            mario->dy = first[round][0];                            \
            mario->dh = first[0][TIMING_COUNT(mario) * 2 + 1];      \
        }                                                           \
        else                                                        \
        {                                                           \
            PICK_RANDOM_WINDOW(mario, startField, range)            \
        }                                                           \
    } while (0)

/* Mario's kicks, for PICK_NEXT_KNOCKBACK */
extern const s8 gKnockbackKickFirst[][2];
extern const s8 gKnockbackKickRange[];

void knockback_bros_shoot(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    effect_spawn_at(EFFECT_HIT_BRO, POS_PX(mario) + 8, mario);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 10, AIM_Y(target) + 3, AIM_Z(target) - 21, -1);
        JUMP_ON_TOP(mario, target, 12, FIXED(6));
    }

    HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK);
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = knockback_bros_fly;
}

/* The hammer hits Mario's target with Mario: a weak hit shows its effect in front of him. */
#define KNOCKBACK_HIT(mario, start, end, target)                                                           \
    PRESS_HIT_AT(mario, start, end, target,                                                                \
                 HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY, \
                 2, 3, EFFECT_WEAK_HIT_2, IN_FRONT_OF(mario), EFFECT_GREAT_HIT_2)

#define IN_FRONT_OF(mario) \
    TO_PIXELS((mario)->posX) + 4, TO_PIXELS((mario)->posY), TO_PIXELS((mario)->posZ) + 20

/* The press can already come while Mario still unrolls ... */
void knockback_bros_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 6;
    pressEnd += perFrame * 4;

    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, mario, A_BUTTON, 24, 0, WORD_GREAT, 20, -20,
                mario, luigi, target);
    KNOCKBACK_HIT(mario, pathEnd, pressEnd, target);

    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_bros_fly_on;
    }
}

/* ... or in the rest of the flight. */
void knockback_bros_fly_on(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 6;
    pressEnd += perFrame * 4;

    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, mario, A_BUTTON, 24, 0, WORD_GREAT, 20, -20,
                mario, luigi, target);
    KNOCKBACK_HIT(mario, pathEnd, pressEnd, target);

    if (step_reached(mario, PATH_END))
        play_sound(SE_BUMP, -1);

    if (mario->flags.arrived)
    {
        play_sound(SE_HIT, -1);
        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK);
        if (ACTOR_ACTIVE(mario))
        {
            AIM_NEAR_HOME(mario, 9, 16);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 32, FIXED(4));
        }

        self->state = knockback_bros_land;
    }
}

void knockback_bros_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_return;
    }
}

void knockback_bros_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

/* ==========================================================================
 * The advanced form
 * ========================================================================== */

void knockback_adv_shoot(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;

    PICK_NEXT_KNOCKBACK(mario, marioPart->body.dy, 4, gKnockbackKickFirst, gKnockbackKickRange);
    effect_spawn_at(EFFECT_HIT_BRO, POS_PX(mario) + 8, mario);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 10, AIM_Y(target) + 3, AIM_Z(target) - 21, -1);
        path_set_speed(mario, FIXED(6));
    }

    HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK);
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = knockback_adv_fly;
}

void knockback_adv_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;

    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, mario, A_BUTTON, 0, 20, WORD_GREAT, 20, -20,
                mario, luigi, target);

    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_kick)

    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_adv_fly_on;
    }
}

/* The most rounds of the advanced form at each Bros. level (0: no limit) */
extern const u8 gKnockbackMaxRounds[];

/* Luigi's blows, for PICK_NEXT_KNOCKBACK */
extern const s8 gKnockbackBatFirst[][2];
extern const s8 gKnockbackBatRange[];

void knockback_adv_fly_on(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;
    pathEnd = PATH_END;

    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, mario, A_BUTTON, 0, 20, WORD_GREAT, 20, -20,
                mario, luigi, target);
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_kick)

    if (step_reached(mario, PATH_END))
        play_sound(SE_BUMP, -1);

    if (mario->flags.arrived)
    {
        play_sound(SE_HIT, -1);
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_PIERCES | HIT_REACHES |
                       HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(EFFECT_WEAK_HIT_3, target, 6, 20);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_TUCK, SPRITE_MARIO_KNOCKBACK);

        self->state = knockback_adv_short_recoil;
    }
}

void knockback_adv_short_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK);
        if (ACTOR_ACTIVE(mario))
        {
            AIM_NEAR_HOME(mario, 9, 16);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 32, FIXED(4));
        }

        self->state = knockback_adv_short_land;
    }
}

void knockback_adv_short_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_adv_short_return;
    }
}

void knockback_adv_short_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

/* Mario kicks himself off the target; picks the window for Luigi's next blow. */
void knockback_adv_kick(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;

    target->part->battleFlags.staysUp = 1;
    mario->u.timing++;
    PICK_NEXT_KNOCKBACK(mario, marioPart->body.dy, 5, gKnockbackBatFirst, gKnockbackBatRange);
    HIT_TARGET(mario, target,
               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_PIERCES | HIT_REACHES |
                   HIT_POPUP_ON_BODY);
    SPAWN_HIT_EFFECT_AT(EFFECT_GREAT_HIT_3, target, 0, 0);
    HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_TUCK, SPRITE_MARIO_KNOCKBACK);

    self->state = knockback_adv_rebound;
}

/* Back to Luigi, unless these were the most rounds this Bros. level allows (0: no end) */
void knockback_adv_rebound(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    s32 limit;

    if (mario->sprite->flags.animDone)
    {
        limit = gKnockbackMaxRounds[gWorld->turnFlags.brosLevel];
        if (limit != 0 && limit <= TIMING_COUNT(mario))
        {
            if (ACTOR_ACTIVE(self))
                self->state = knockback_adv_finish;
        }
        else
        {
            if (ACTOR_ACTIVE(mario))
            {
                AIM_NEAR_HOME(mario, 9, 16);
                SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 32, FIXED(4));
            }

            HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK);
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            self->state = knockback_adv_bat_back;
        }
    }
}

void knockback_adv_bat_back(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 oldMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;

    path_step(mario);
    oldMode = TIMING_RESULT(mario) & 0xF;
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 20;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;
    pathEnd = PATH_END;

    if (mario->progress < pressEnd)
        mario->flags.arrived = 0;

    if ((TIMING_RESULT(mario) & 0xF) == 0)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);

        PRESS_WINDOW(mario, pressStart, pressEnd, luigi, B_BUTTON, 24, -24, WORD_GREAT, 0, -40, mario, luigi,
                     target);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_MISSED(mario, pressEnd, luigi, B_BUTTON, 0, -40, mario, luigi, target);
        }
    }

    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_shoot_again)

    if (TIMING_RESULT(mario) == TIMING_MISSED && TIMING_RESULT(mario) != oldMode &&
        mario->progress < pressEnd && ACTOR_ACTIVE(luigi))
    {
        PLAY_SPRITE_ONCE(luigi, LUIGI_KNOCKBACK_LOSE_HAMMER, SPRITE_LUIGI_KNOCKBACK);
    }

    if (mario->flags.arrived)
    {
        play_sound(SE_BALL_LOST, -1);
        target->part->battleFlags.staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);

        effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK);
        HERO_START_PATH(luigi, 47);
        self->state = knockback_adv_drop_return;
    }
}

void knockback_adv_drop_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

void knockback_adv_shoot_again(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    PICK_NEXT_KNOCKBACK(mario, marioPart->body.dy, 4, gKnockbackKickFirst, gKnockbackKickRange);
    effect_spawn_at(EFFECT_HIT_BRO, TO_PIXELS(mario->posX) - 4, TO_PIXELS(mario->posY),
                    TO_PIXELS(mario->posZ), mario);
    HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_BAT, SPRITE_LUIGI_KNOCKBACK);
    HERO_START_PATH(luigi, 4);
    SET_TIMING_RESULT(luigi, TIMING_PENDING);

    self->state = knockback_adv_shoot_wait;
}

void knockback_adv_shoot_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    path_step(mario);

    if (luigi->flags.arrived)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(target) - 10, AIM_Y(target) + 3, AIM_Z(target) - 21, -1);
            path_set_speed(mario, FIXED(6));
        }

        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_adv_fly_again;
    }
}

void knockback_adv_fly_again(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 12;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;

    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, mario, A_BUTTON, 0, 20, WORD_GREAT, 20, -20,
                mario, luigi, target);
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_kick)

    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_adv_fly_on_again;
    }
}

void knockback_adv_fly_on_again(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 12;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;

    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, mario, A_BUTTON, 0, 20, WORD_GREAT, 20, -20,
                mario, luigi, target);
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_kick)

    if (mario->flags.arrived)
    {
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_PIERCES | HIT_REACHES |
                       HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(EFFECT_WEAK_HIT_3, target, 4, 24);
        self->state = knockback_adv_finish;
    }
}

void knockback_adv_finish_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK);
        if (ACTOR_ACTIVE(mario))
        {
            AIM_NEAR_HOME(mario, 9, 16);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 32, FIXED(4));
        }

        self->state = knockback_adv_finish_land;
    }
}

void knockback_adv_finish_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_adv_finish_return;
    }
}

void knockback_adv_finish_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

void knockback_adv_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    target->part->battleFlags.staysUp = 0;
    if (target->part->hp == 0)
        enemy_defeat(target);

    HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_TUCK, SPRITE_MARIO_KNOCKBACK);
    self->state = knockback_adv_finish_recoil;
}

void knockback_adv_draw_back(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_TURN, SPRITE_LUIGI_KNOCKBACK);
        self->state = knockback_adv_swing;
    }
}

/* ==========================================================================
 * Short steps of the normal form
 * ========================================================================== */

void knockback_bros_weak_fly(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_weak_hit;
    }
}

void knockback_bros_draw_back(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_TURN, SPRITE_LUIGI_KNOCKBACK);
        self->state = knockback_bros_swing;
    }
}

void knockback_bros_missed_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_missed_return;
    }
}

void knockback_bros_luigi_arrive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.arrived)
        self->state = knockback_bros_wait_mario;
}
