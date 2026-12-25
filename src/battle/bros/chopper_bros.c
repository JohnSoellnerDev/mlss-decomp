/* Chopper Bros. (gMarioBrosAttacks[3]): Mario hammers Luigi into the ground (A), jumps, and Luigi pops up
 * under him (B) and whirls him over the target. In the advanced form Luigi goes on under the enemy and
 * throws it up for Mario's hammer. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/bros/body_steps.h"
#include "battle/bros/chopper_bros.h"
#include "battle/bros/hero_inline.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/pair_start.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define EFFECT_DIRT 0x5DF /* where somebody comes out of the ground */

/* ==========================================================================
 * The normal form
 * ========================================================================== */

/* The first state of the attack */
s32 chopper_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, chopper_bros_line_up);
    return 1;
}

void chopper_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_CHOPPER;
    gWorld->mode.advance =
        (gParty->bros[PARTY_MARIO].hintHammer & 1) + (gParty->bros[PARTY_MARIO].advancedHammer & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    if (ACTOR_ACTIVE(luigi))
    {
        AIM_NEAR_HOME(luigi, 20, -16);
        path_set_speed(luigi, FIXED(2));
    }

    HERO_WALK_AND_END(luigi);

    if (ACTOR_ACTIVE(mario))
    {
        AIM_NEAR_HOME(mario, -20, 16);
        path_set_speed(mario, FIXED(2));
    }

    HERO_WALK(mario);
    self->state = chopper_bros_mario_arrive;
}

void chopper_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == 0)
    {
        HERO_START_PATH(mario, 16);
        self->state = chopper_bros_get_ready;
    }
}

void chopper_bros_raise_hammer(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_LOOP(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER);
        HERO_START_PATH(mario, 20);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = chopper_bros_hammer_luigi;
    }
}

void chopper_bros_hammer_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = 0;
    pressEnd = PATH_END;
    path_advance_flagged(mario);

    TIMED_PRESS(mario, pressStart, 20, pressStart, pressEnd, mario, A_BUTTON, 0, 0, WORD_OK, 22, 0, mario,
                luigi, target);
    ON_GOOD_PRESS(mario, pressStart, pressEnd, chopper_bros_bury_luigi)

    if (!mario->flags.arrived)
        return;

    play_sound(SE_HAMMER_WEAK_HIT, -1);
    HERO_PLAY_ONCE(mario, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER);
    HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_KNOCKED_FLAT, SPRITE_LUIGI_CHOPPER);
    effect_spawn_at(EFFECT_NONE, POS_PX(mario), luigi);

    self->state = chopper_bros_missed_start;
}

/* Mario only knocks Luigi over, who tumbles into the target. */
void chopper_bros_missed_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY_ONCE(mario, MARIO_CHOPPER_DROP_HANDLE, SPRITE_MARIO_CHOPPER);
        HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_GET_UP, SPRITE_LUIGI_CHOPPER);
        self->state = chopper_bros_missed_dash;
    }
}

void chopper_bros_missed_dash(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        effect_spawn_at(EFFECT_NONE, POS_PX(luigi), luigi);
        HERO_PLAY_LOOP(luigi, LUIGI_CHOPPER_HOP, SPRITE_LUIGI_CHOPPER);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 8, AIM_Y(target), 8, -1);
            path_set_speed(luigi, FIXED(2));
        }

        self->state = chopper_bros_missed_hit;
    }
}

void chopper_bros_missed_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_HIT, -1);
        HIT_TARGET(luigi, target,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(EFFECT_WEAK_HIT, target, 0, 20);
        HERO_PLAY_LOOP(luigi, LUIGI_CHOPPER_DASH, SPRITE_LUIGI_CHOPPER);

        self->state = chopper_bros_missed_recoil;
    }
}

void chopper_bros_missed_recoil(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 12, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, TO_PIXELS(luigi->baseZ) + 4, FIXED(5));
        }

        HERO_PLAY_ONCE(luigi, ONLY_ACTION, SPRITE_LUIGI_STUMBLE);
        self->state = chopper_bros_missed_land;
    }
}

void chopper_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_RETURN_HOME(luigi, FIXED(4));
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

void chopper_bros_bury_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY_ONCE(mario, HAMMER_STRIKE, SPRITE_MARIO_HAMMER);
    HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_POUNDED_IN, SPRITE_LUIGI_CHOPPER);
    effect_spawn_at(EFFECT_HIT_BRO, TO_PIXELS(mario->posX) + 24, TO_PIXELS(mario->posY),
                    TO_PIXELS(mario->posZ) + 24, luigi);
    self->state = chopper_bros_wait_buried;
}

void chopper_bros_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        HERO_PLAY_LOOP(luigi, LUIGI_CHOPPER_IN_GROUND, SPRITE_LUIGI_CHOPPER);

        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(target) - 24, AIM_Y(target), 0, -1);
            SET_JUMP_ARC(mario, 40, FIXED(3.6));
        }

        HERO_PLAY_ONCE(mario, HAMMER_WAIT, SPRITE_MARIO_HAMMER);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = chopper_bros_fly;
    }
}

void chopper_bros_fly(struct Actor *self)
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
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;

    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 20;
    pressStart = pressEnd - perFrame * 14;
    pressEnd += perFrame * 8;

    if (mario->progress < pressEnd)
        mario->flags.arrived = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 40, mario, luigi, target);

        PRESS_WINDOW_FORK(mario, pressStart, pressEnd, 24, 0, -24, 0, -36, 0, WORD_GOOD, 46, -8, mario, luigi,
                          target);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_FORK_MISSED(mario, pressEnd, 46, -8, mario, luigi, target);
        }
    }

    ON_FORKED_PRESS(mario, pathEnd, pressEnd, chopper_bros_lift_off, chopper_adv_start)

    if (step_reached(mario, PATH_END) && ACTOR_ACTIVE(mario))
    {
        PLAY_SPRITE_ONCE(mario, MARIO_CHOPPER_RISE_LOW, SPRITE_MARIO_CHOPPER);
    }

    if (!mario->flags.arrived)
        return;

    play_sound(SE_SOFT_LANDING, -1);
    HERO_PLAY_ONCE(mario, HAMMER_RAISE, SPRITE_MARIO_HAMMER);
    HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_LOOK_OUT, SPRITE_LUIGI_CHOPPER);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario), AIM_Y(mario), 16, -1);
        path_set_speed(mario, FIXED(1));
    }

    mario->motionStart = DIV(PATH_END, 4);
    self->state = chopper_bros_weak_swing;
}

void chopper_bros_weak_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY_ONCE(mario, MARIO_HAMMER_BOUNCE, SPRITE_MARIO_HAMMER);
        HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_LAUGH, SPRITE_LUIGI_CHOPPER);
        effect_spawn_at(EFFECT_WEAK_HIT, TO_PIXELS(luigi->posX) + 28, TO_PIXELS(luigi->posY),
                        TO_PIXELS(luigi->posZ) + 24, luigi);
        HERO_START_PATH(mario, 5);

        self->state = chopper_bros_weak_hit;
    }
}

void chopper_bros_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(EFFECT_HIT_BRO, target, -20, 16);
        self->state = chopper_bros_weak_recoil;
    }
}

void chopper_bros_weak_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario) - 32, AIM_Y(mario), 0, -1);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 4, FIXED(5));
        }

        HERO_ACT_ONCE(mario, HERO_JUMP);
        self->state = chopper_bros_weak_return;
    }
}

void chopper_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        if (ACTOR_ACTIVE(luigi))
            luigi->state = chopper_bros_luigi_dig_out;
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

void chopper_bros_luigi_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        HERO_ACT_ONCE(luigi, HERO_JUMP);
        luigi->sprite->oam.flipX = 1;

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 24, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, TO_PIXELS(luigi->baseZ) + 32, FIXED(6));
        }

        self->state = chopper_bros_luigi_return;
    }
}

void chopper_bros_luigi_return(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        HERO_RETURN_HOME(luigi, FIXED(4));
    }
}

void chopper_bros_lift_off(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 (*div)(s32, s32);

    if (ACTOR_ACTIVE(luigi))
        luigi->state = chopper_bros_luigi_pop_out;

    play_sound(SE_LIFT_OFF, -1);
    HERO_PLAY_LOOP(mario, MARIO_CHOPPER_SWING_DOWN, SPRITE_MARIO_CHOPPER);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, TO_PIXELS(mario->baseX), TO_PIXELS(mario->baseY), AIM_Z(target) + 6, -1);
        JUMP_ON_TOP(mario, target, 48, FIXED(3));
    }

    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = chopper_bros_rise;
}

/* A at the top keeps Mario in the air for the whirl. */
void chopper_bros_rise(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 slowStart;
    s32 pressStart;
    s32 goOnFrom;
    u16 pressEnd;
    u16 landing;
    s16 perFrame;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    slowStart = PATH_END;
    pressStart = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart -= perFrame * 18;
    pressStart += perFrame * -12;
    goOnFrom = pressStart;
    pressEnd = PATH_END;
    landing = PATH_END;

    if (mario->progress < pressEnd)
        mario->flags.arrived = 0;

    if ((TIMING_RESULT(mario) & 0xF) == TIMING_PENDING)
    {
        if (step_reached(mario, slowStart))
        {
            if (gWorld->brosFlags.slowPress)
                body_speed_50(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (step_in_window(mario, pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 4, BUTTON_MASH);
            if ((gSys.keys[1].pressed & A_BUTTON) != 0)
            {
                battle_word_show(WORD_GREAT, mario, -8, -36);
                SET_TIMING_RESULT(mario, TIMING_HIT);
            }
        }

        if ((TIMING_RESULT(mario) & 0xF) == TIMING_PENDING)
        {
            PRESS_MISSED(mario, landing, mario, A_BUTTON, -8, -36, mario, luigi, target);
        }
    }

    result = TIMING_RESULT(mario) & 0xF;
    if (GOOD_PRESS_IN(result, mario, goOnFrom, landing))
    {
        if (ACTOR_ACTIVE(mario))
            mario->state = chopper_bros_whirl_start;
        return;
    }

    if (step_reached(mario, slowStart) && ACTOR_ACTIVE(mario))
    {
        PLAY_SPRITE_LOOP(mario, MARIO_CHOPPER_RISE, SPRITE_MARIO_CHOPPER);
    }

    if (!mario->flags.arrived)
        return;

    play_sound(SE_LANDING, -1);
    HERO_PLAY_LOOP(mario, MARIO_CHOPPER_FLY, SPRITE_MARIO_CHOPPER);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
        path_set_accel(mario, 0, FIXED(0.4));
    }

    self->state = chopper_bros_short_fall;
}

/* One hit, when Mario passes the top of the target */
void chopper_bros_short_fall(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 hitZ;

    path_accel_step(mario);
    hitZ = target->baseZ + PIXELS(target->ofsZ) - PIXELS(4);
    if ((mario->posZ - hitZ) * (mario->baseZ - hitZ) < 0)
    {
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(EFFECT_WEAK_HIT, target, 0, 20);
    }

    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, TO_PIXELS(mario->posX), TO_PIXELS(mario->posY) + 2,
                        TO_PIXELS(mario->posZ), mario);
        HERO_PLAY_LOOP(mario, MARIO_CHOPPER_FALL_FLAT, SPRITE_MARIO_CHOPPER);
        self->state = chopper_bros_short_land;
    }
}

void chopper_bros_short_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_RETURN_HOME(luigi, FIXED(4));

        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

void chopper_bros_luigi_pop_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_LIFT_OFF, -1);
    effect_spawn_at(EFFECT_DIRT, POS_PX(luigi), luigi);
    HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_SPIN_OUT, SPRITE_LUIGI_CHOPPER);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;

    self->state = chopper_bros_luigi_hop_off;
}

void chopper_bros_luigi_hop_off(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 32, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, 24, FIXED(4));
        }

        if (ACTOR_ACTIVE(luigi))
        {
            luigi->state = chopper_bros_luigi_land;
            hero_jump(luigi);
        }
    }
}

/* ==========================================================================
 * The advanced form
 * ========================================================================== */

void chopper_adv_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->mode.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario), AIM_Y(mario), 23, -1);
        SET_JUMP_ARC(mario, 24, FIXED(3));
    }

    self->state = chopper_adv_send_luigi;
}

void chopper_adv_send_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    path_step(mario);
    if (mario->flags.arrived)
    {
        HERO_PLAY_LOOP(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) + 24, AIM_Y(target), 0, -1);
            path_set_speed(luigi, FIXED(1.4));
        }

        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = chopper_adv_burrow;
    }
}

/* Luigi on his way: B when he is under the target. Too late, and he passes below it while Mario strikes it
 * once. */
void chopper_adv_burrow(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 goOnFrom;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(luigi);
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 30;
    goOnFrom = pressStart = pressEnd - ((((perFrame * 2 + perFrame) << 2) + perFrame) << 1);
    pressEnd -= perFrame * 14;

    if (luigi->progress < pressEnd)
        luigi->flags.arrived = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, slowStart, 25, mario, luigi, target);

        PRESS_WINDOW_QUIET(luigi, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, mario, luigi, target);

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_MISSED_QUIET(luigi, pressEnd, luigi, B_BUTTON, mario, luigi, target);
        }
    }

    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, chopper_adv_pop_up)

    if (luigi->flags.arrived)
    {
        play_sound(SE_ENEMY_DIG, -1);
        HERO_PLAY_LOOP(luigi, LUIGI_CHOPPER_HOP_OUT, SPRITE_LUIGI_CHOPPER);
        luigi->drawGroup = 0;
        luigi->drawDepth = 0;

        if (ACTOR_ACTIVE(luigi))
            luigi->state = chopper_adv_luigi_look_out;

        play_sound(SE_SWING, -1);
        HERO_PLAY_LOOP(mario, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER);
        HERO_START_PATH(mario, 5);
        self->state = chopper_adv_weak_hit;
    }
}

void chopper_adv_weak_hit(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0, target, 0, 0);
        self->state = chopper_adv_weak_recoil;
    }
}

void chopper_adv_weak_recoil(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.animDone) /* animation done */
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario) - 32, AIM_Y(mario), 0, -1);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 2, FIXED(3));
        }

        HERO_ACT_ONCE(mario, HERO_FALL);
        self->state = chopper_adv_weak_land;
    }
}

void chopper_adv_weak_land(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_ACT_ONCE(mario, HERO_LAND);
        self->state = chopper_adv_weak_return;
    }
}

void chopper_adv_weak_return(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.animDone)
    {
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

/* Out of the picture on the right, to come home from the left */
void chopper_adv_luigi_leave(struct Actor *self)
{
    struct Actor *luigi;
    s32 offsetY;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            offsetY = TO_PIXELS(luigi->baseY);
            path_set_end(luigi, battle_map_camera_x(battle_map()) + 272,
                         battle_map_camera_y(battle_map()) + offsetY, 0, -1);
            path_set_speed(luigi, FIXED(4));
        }

        HERO_WALK(luigi);
        self->state = chopper_adv_luigi_come_home;
    }
}

void chopper_adv_luigi_come_home(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    if (luigi->flags.arrived)
    {
        luigi->posX -= PIXELS(304);
        luigi->baseX = luigi->posX;
        HERO_RETURN_HOME(luigi, FIXED(4));
    }
}

/* ==========================================================================
 * The normal form
 * ========================================================================== */

void chopper_bros_whirl_start(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    target->part->battleFlags.staysUp = 1;
    HIT_TARGET(mario, target,
               HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_AS_HAMMER | HIT_PIERCES |
                   HIT_REACHES | HIT_POPUP_ON_BODY);

    SPAWN_HIT_EFFECT_AT(EFFECT_WHIRL_HIT, target, 0, 16);
    mario->work.dash.until = mario->progress + 10 * PATH_END;
    mario->work.dash.presses = 0;
    HERO_PLAY_LOOP(mario, MARIO_CHOPPER_WHIRL, SPRITE_MARIO_CHOPPER);
    hero_show_button(mario, A_BUTTON, 24, 4, BUTTON_TAP);

    self->state = chopper_bros_whirl_down;
}

void chopper_bros_whirl_down(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, TO_PIXELS(mario->baseX), TO_PIXELS(mario->baseY), TO_PIXELS(target->baseZ), -1);
        path_set_speed(mario, FIXED(4));
    }

    HERO_START_PATH(mario, 50);
    hero_show_button(mario, A_BUTTON, 24, 4, BUTTON_TAP);
    self->state = chopper_bros_whirl;
}

/* Every press of A is another hit; while the player's help slows things down it takes three. The whirl lasts
 * 50 frames at full speed: the limit for a pause (dash.until) is ten times as long and never reached. */
void chopper_bros_whirl(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    path_step(mario);
    hero_show_button(mario, A_BUTTON, 24, 4, BUTTON_TAP);
    if (gSys.keys[1].pressed & A_BUTTON)
        mario->work.dash.presses++;
    if ((mario->motionSpeed == FIXED(1) && mario->work.dash.presses > 0) || mario->work.dash.presses > 2)
    {
        battle_word_show(WORD_GREAT, mario, -8, -36);
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        if (target->part->hp > 0 || target->part->battleFlags.staysUp)
        {
            s32 x;
            s32 y;

            x = AIM_X(target);
            y = AIM_Y(target);
            effect_spawn_at(EFFECT_WHIRL_HIT, x, y, 16, target);
        }

        mario->work.dash.until = mario->progress + 10 * PATH_END;
        mario->work.dash.presses = 0;
    }

    if (mario->work.dash.until < mario->progress)
        mario->flags.arrived = 1;
    if (!mario->flags.arrived)
        return;

    play_sound(SE_WIND_UP, -1);
    body_speed_reset(mario, luigi, target);
    bros_undim_background();
    hero_hide_button(mario);
    target->part->battleFlags.staysUp = 0;

    if (target->part->hp == 0)
        enemy_defeat(target);

    HERO_RETURN_HOME(luigi, FIXED(4));

    if (mario->posZ == 0)
    {
        HERO_RETURN_HOME(mario, FIXED(4));
    }
    else
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
            path_set_accel(mario, 0, FIXED(0.4));
        }

        HERO_ACT_ONCE(mario, HERO_FALL);
        self->state = chopper_bros_whirl_land;
    }
}

void chopper_bros_whirl_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_ACT_ONCE(mario, HERO_LAND);
        self->state = chopper_bros_whirl_return;
    }
}

void chopper_bros_whirl_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

/* ==========================================================================
 * The advanced form
 * ========================================================================== */

void chopper_adv_pop_up(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    target->part->battleFlags.staysUp = 1;
    target->work.partner.joined = 1;
    if (target->baseZ == 0 && ACTOR_ACTIVE(target))
        target->state = chopper_adv_target_launch;

    effect_spawn_at(EFFECT_DIRT, POS_PX(luigi), luigi);
    HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_POP_UP, SPRITE_LUIGI_CHOPPER);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    HERO_START_PATH(luigi, 8);

    self->state = chopper_adv_push;
}

/* The target flies up as soon as Luigi's head reaches it. */
void chopper_adv_push(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (target->work.partner.joined != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        ACTOR_ACTIVE(target))
    {
        target->state = chopper_adv_target_launch;
    }

    if (luigi->flags.arrived)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target), AIM_Y(target), 0, -1);
            SET_JUMP_ARC(luigi, 32, FIXED(6));
        }

        HERO_ACT_ONCE(luigi, HERO_JUMP);
        self->state = chopper_adv_luigi_jump;
    }
}

void chopper_adv_luigi_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (arc_top_reached_byte(luigi))
    {
        if (target->work.partner.joined != 0)
        {
            target->work.partner.joined = 0;
            battle_word_show(WORD_MISS, luigi, 46, 8);
            target->part->battleFlags.staysUp = 0;
        }

        HERO_ACT_ONCE(luigi, HERO_FALL);
    }

    if (target->work.partner.joined != 0 && target->baseZ < luigi->posZ + luigi->ofsZ && ACTOR_ACTIVE(target))
        target->state = chopper_adv_target_launch;

    if (luigi->flags.arrived)
    {
        HERO_STAND(luigi);
        HERO_PLAY_LOOP(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER);
        HERO_START_PATH(mario, 10);
        SET_TIMING_RESULT(mario, TIMING_PENDING);

        self->state = chopper_adv_hammer_luigi;
    }
}

void chopper_adv_hammer_luigi(struct Actor *self)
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
    path_advance_flagged(mario);

    TIMED_PRESS(mario, pressStart, 25, pressStart, pressEnd, mario, A_BUTTON, -24, 0, WORD_GOOD, -42, 16,
                mario, luigi, target);
    ON_GOOD_PRESS(mario, pressStart, pressEnd, chopper_adv_bury_luigi)

    if (!mario->flags.arrived)
        return;

    if (ACTOR_ACTIVE(luigi))
        luigi->state = chopper_adv_luigi_stop;

    self = mario;
    HERO_PLAY_ONCE(self, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER);
    self->state = chopper_adv_stop;
}

void chopper_adv_stop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
            path_set_accel(mario, 0, FIXED(0.4));
        }

        HERO_ACT_ONCE(mario, HERO_FALL);
        self->state = chopper_adv_stop_land;
    }
}

void chopper_adv_stop_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_ACT_ONCE(mario, HERO_LAND);
        self->state = chopper_adv_stop_return;
    }
}

void chopper_adv_stop_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

/* State of the enemy: hit from below it flies up and back to its place, with the whole enemy if it is a part
 * of one. Enemies that dodge hammers do not mind. */
void chopper_adv_target_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *owner;
    struct ActorPart *part;
    void (*next)(struct Actor *);

    if (self->part->template->reaction & AVOIDS_HAMMER)
    {
        next = NULL;
    }
    else
    {
        battle_word_show(WORD_GREAT, luigi, 46, 8);
        owner = self;
        play_sound(SE_LAUNCH, -1);

        self->part->battleFlags.tossed = 1;
        HIT_TARGET(mario, self,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_PIERCES |
                       HIT_POPUP_ON_GROUND);
        SPAWN_HIT_EFFECT_AT(EFFECT_GREAT_HIT_3, self, 0, 22);
        self->work.partner.joined = 0;

        if (self->part->link != NULL)
        {
            /* a part of a bigger enemy: the main part flies */
            self->state = NULL;
            part = self->part;
            while (!(part->template->status & IS_MAIN_PART))
                part = part->link;

            self = &part->body;
            self->motionSpeed = owner->motionSpeed;
        }

        self->target = owner;

        if (ACTOR_ACTIVE(self))
        {
            path_set_end(self, HOME_PX(self->part), -1);
            SET_JUMP_ARC(self, TO_PIXELS(self->part->homeZ) + 96, FIXED(6));
        }

        next = chopper_adv_target_fly;
    }

    self->state = next;
}

void chopper_adv_luigi_walk_off(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 targetY;

    if (luigi->sprite->flags.animDone)
    {
        luigi->baseX += PIXELS(32);
        luigi->posX = luigi->baseX;

        if (ACTOR_ACTIVE(luigi))
        {
            targetY = TO_PIXELS(luigi->baseY);
            path_set_end(luigi, battle_map_camera_x(battle_map()) + 272,
                         battle_map_camera_y(battle_map()) + targetY, 0, -1);
            path_set_speed(luigi, FIXED(4));
        }

        HERO_WALK(luigi);
        if (ACTOR_ACTIVE(luigi))
            luigi->state = chopper_adv_luigi_come_home;
    }
}

void chopper_adv_bury_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    self->target->work.partner.joined = 1;
    effect_spawn_at(EFFECT_HIT_BRO, TO_PIXELS(mario->posX) + 28, TO_PIXELS(mario->posY),
                    TO_PIXELS(mario->posZ) + 16, mario);
    HERO_PLAY_ONCE(mario, HAMMER_POSE_SWING, SPRITE_MARIO_DODGE_HAMMER);
    HERO_START_PATH(mario, 5);

    self->state = chopper_adv_sink;
}

void chopper_adv_sink(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 remain;
    s32 newZ;

    path_advance_flagged(mario);
    remain = PATH_END - mario->progress;
    if (remain >= 0 && mario->posZ != 0)
        newZ = DIV(mario->posZ * remain, remain + mario->motionStart);
    else
        newZ = 0;

    mario->posZ = newZ;

    if (mario->flags.arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);
        HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_POUNDED_IN, SPRITE_LUIGI_CHOPPER);
        self->state = chopper_adv_pick_delay;
    }
}

extern const s8 gChopperDelayFirst[][2];
extern const s8 gChopperDelayRange[];

/* How long this round waits: fixed for the first four, random after */
void chopper_adv_pick_delay(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    if (mario->sprite->flags.animDone)
    {
        PICK_NEXT_WINDOW(mario, marioPart->body.dy, 4, gChopperDelayFirst, gChopperDelayRange);
        if (ACTOR_ACTIVE(mario))
        {
            mario->motionStart = mario->dy != 0 ? DIV(PATH_END, mario->dy) : PATH_END;
            mario->progress = 0;
            mario->flags.arrived = 0;
        }

        self->state = chopper_adv_wait_fall;
    }
}

/* Until the target has come down far enough; a press here is too early. */
void chopper_adv_wait_fall(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0 && ACTOR_ACTIVE(self))
        self->state = chopper_adv_slip;
    if (target->state != NULL)
    {
        if (target->baseZ < target->posZ)
            return;
        if (mario->dh < TO_PIXELS(target->posZ))
            return;
    }

    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = chopper_adv_wait_press;
}

void chopper_adv_wait_press(struct Actor *self)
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
    path_advance_flagged(mario);

    if (mario->progress < pressEnd)
        mario->flags.arrived = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, pressStart, 25, mario, luigi, target);

        PRESS_WINDOW_QUIET(mario, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, mario, luigi, target);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_MISSED_QUIET(mario, pressEnd, luigi, B_BUTTON, mario, luigi, target);
        }
    }

    ON_GOOD_PRESS(mario, pressStart, pressEnd, chopper_adv_pop_up_again)

    if (!mario->flags.arrived)
        return;

    HERO_START_PATH(mario, 1);
    self->state = chopper_adv_slip;
}

/* For PICK_NEXT_WINDOW */
extern const s8 gChopperWindowFirst[][2];
extern const s8 gChopperWindowRange[];
extern const u8 gChopperMaxRounds[];

void chopper_adv_slip(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        target->work.partner.joined = 0;
        play_sound(SE_HOP, -1);

        HERO_ACT_ONCE(mario, HERO_JUMP);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario), AIM_Y(mario), 8, -1);
            SET_JUMP_ARC(mario, 24, FIXED(4));
        }

        HERO_START_PATH(mario, 15);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario), AIM_Y(mario), 0, -1);
            path_set_speed(luigi, FIXED(4));
        }

        HERO_START_PATH(luigi, 12);
        self->state = chopper_adv_slip_catch;
    }
}

void chopper_adv_slip_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    path_step(luigi);
    if (luigi->flags.arrived)
    {
        HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_LOOK_OUT, SPRITE_LUIGI_CHOPPER);
        luigi->sprite->oam.flipX = 1;
        self->state = chopper_adv_slip_carry;
    }
}

void chopper_adv_slip_carry(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    path_step(mario);
    if (mario->flags.arrived)
    {
        HERO_PLAY_LOOP(mario, MARIO_CHOPPER_CARRIED, SPRITE_MARIO_CHOPPER);
        HERO_PLAY_LOOP(luigi, LUIGI_CHOPPER_CARRY, SPRITE_LUIGI_CHOPPER);
        luigi->sprite->oam.flipX = 0;

        if (ACTOR_ACTIVE(mario))
        {
            data = mario->part;
            path_set_end(mario, TO_PIXELS(data->homeX) + 16, TO_PIXELS(data->homeY) + 24,
                         TO_PIXELS(data->homeZ) + 8, -1);
            path_set_speed(mario, FIXED(1.5));
        }

        self->state = chopper_adv_slip_jump_off;
    }
}

void chopper_adv_slip_jump_off(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;

    if (mario->flags.arrived)
    {
        play_sound(SE_BRO_JUMP, -1);
        HERO_JUMP_HOME_BY(mario, TO_PIXELS(mario->part->homeZ) + 32, FIXED(5), hero_jump);
        self = luigi;
        play_sound(SE_ENEMY_DIG, -1);
        HERO_PLAY_ONCE(self, LUIGI_CHOPPER_JUMP_OUT, SPRITE_LUIGI_CHOPPER);
        luigi->drawGroup = 0;
        luigi->drawDepth = 0;

        self->state = chopper_adv_slip_dig_out;
    }
}

void chopper_adv_slip_dig_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_JUMP_HOME_BY(luigi, TO_PIXELS(luigi->part->homeZ) + 32, FIXED(5), hero_jump);
    }
}

void chopper_adv_pop_up_again(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    target->work.partner.joined = 1;
    if (target->baseZ == 0 && ACTOR_ACTIVE(target))
        target->state = chopper_adv_target_launch;

    effect_spawn_at(EFFECT_DIRT, POS_PX(luigi), luigi);
    HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_POP_UP, SPRITE_LUIGI_CHOPPER);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    HERO_START_PATH(luigi, 8);

    self->state = chopper_adv_push_again;
}

/* Picks the next window for Mario's hammer and ends the attack after the most rounds this Bros. level allows
 * (0: no end). */
void chopper_adv_push_again(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 limit;

    path_advance_flagged(luigi);
    if (target->work.partner.joined != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        ACTOR_ACTIVE(target))
    {
        target->state = chopper_adv_target_launch;
    }

    if (!luigi->flags.arrived)
        return;

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_X(target), AIM_Y(target), 0, -1);
        SET_JUMP_ARC(luigi, 32, FIXED(6));
    }

    HERO_ACT_ONCE(luigi, HERO_JUMP);
    HERO_PLAY_ONCE(mario, HAMMER_POSE_WAIT, SPRITE_MARIO_DODGE_HAMMER);
    PICK_NEXT_WINDOW(mario, mario->dy, 3, gChopperWindowFirst, gChopperWindowRange);
    mario->u.timing++;

    limit = gChopperMaxRounds[gWorld->turnFlags.brosLevel];
    if (limit != 0 && limit <= TIMING_COUNT(mario))
    {
        if (ACTOR_ACTIVE(self))
            self->state = chopper_adv_finish;
    }
    else
    {
        self->state = chopper_adv_luigi_jump_again;
    }
}

void chopper_adv_luigi_jump_again(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (arc_top_reached_byte(luigi))
    {
        if (target->work.partner.joined != 0)
        {
            target->work.partner.joined = 0;
            battle_word_show(WORD_MISS, luigi, 46, 8);
            target->part->battleFlags.staysUp = 0;
        }

        HERO_ACT_ONCE(luigi, HERO_FALL);
    }

    if (target->work.partner.joined != 0 && target->baseZ < luigi->posZ + luigi->ofsZ && ACTOR_ACTIVE(target))
        target->state = chopper_adv_target_launch;

    if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
    {
        if (ACTOR_ACTIVE(self))
            self->state = chopper_adv_finish;
        play_sound(SE_CHOPPER_FINISH, -1);
    }

    if (luigi->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_STAND(luigi);
        HERO_START_PATH(mario, 12);
        SET_TIMING_RESULT(mario, TIMING_PENDING);

        self->state = chopper_adv_hammer_again;
    }
}

void chopper_adv_hammer_again(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 goOnFrom;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    pressEnd = PATH_END;

    path_advance_flagged(mario);
    perFrame = mario->motionStart;
    slowStart = pressStart - perFrame * 12;
    pressStart += perFrame * mario->dy;
    goOnFrom = pressStart;
    pressEnd += perFrame * mario->dh;

    TIMED_PRESS(mario, slowStart, 25, pressStart, pressEnd, mario, A_BUTTON, -24, 0, WORD_GOOD, -42, 0, mario,
                luigi, target);
    ON_GOOD_PRESS(mario, goOnFrom, pressEnd, chopper_adv_bury_luigi)

    if (step_reached(mario, pressStart) && ACTOR_ACTIVE(mario))
    {
        PLAY_SPRITE_LOOP(mario, HAMMER_POSE_UP, SPRITE_MARIO_DODGE_HAMMER);
    }

    if (!mario->flags.arrived)
        return;

    target->work.partner.joined = 0;
    HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_FALL_FLAT, SPRITE_LUIGI_CHOPPER);
    if (ACTOR_ACTIVE(luigi))
        luigi->state = chopper_adv_luigi_stop;

    self = mario;
    HERO_PLAY_ONCE(self, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER);
    self->state = chopper_adv_mario_return;
}

void chopper_adv_mario_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

void chopper_adv_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        target->work.partner.joined = 0;
        HERO_RETURN_HOME(luigi, FIXED(4));
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

void chopper_adv_luigi_stop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_FALL_FLAT, SPRITE_LUIGI_CHOPPER);
    self->state = chopper_adv_luigi_walk_off;
}

void chopper_adv_target_fly(struct Actor *self)
{
    struct Actor *target = self->target;

    path_step(self);
    if (self->flags.arrived)
    {
        self->state = NULL;
        target->state = chopper_adv_target_land;
    }
}

void chopper_adv_luigi_look_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_PLAY_LOOP(luigi, LUIGI_CHOPPER_LOOK_ROUND, SPRITE_LUIGI_CHOPPER);
        self->state = chopper_adv_luigi_leave;
    }
}

/* ==========================================================================
 * Short steps of both forms
 * ========================================================================== */

void chopper_bros_luigi_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_FALL_FLAT, -1);
    effect_spawn_at(EFFECT_LANDING, POS_PX(luigi), luigi);
    luigi->state = NULL;
}

void chopper_bros_short_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_LOOP(mario, MARIO_CHOPPER_GET_UP, SPRITE_MARIO_CHOPPER);
        self->state = chopper_bros_short_return;
    }
}

void chopper_bros_luigi_dig_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_ENEMY_DIG, -1);
    HERO_PLAY_ONCE(luigi, LUIGI_CHOPPER_CLIMB_OUT, SPRITE_LUIGI_CHOPPER);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;

    self->state = chopper_bros_luigi_hop;
}

void chopper_bros_wait_buried(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_ONCE(mario, HAMMER_LEAN, SPRITE_MARIO_HAMMER);
        self->state = chopper_bros_jump;
    }
}

void chopper_bros_missed_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, POS_PX(luigi), luigi);
        self->state = chopper_bros_missed_return;
    }
}

void chopper_bros_get_ready(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY_ONCE(mario, HAMMER_RAISE, SPRITE_MARIO_HAMMER);
        self->state = chopper_bros_raise_hammer;
    }
}

void chopper_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (mario->flags.arrived)
    {
        HERO_STAND(mario);
        self->state = chopper_bros_wait_luigi;
    }
}

/* State of the enemy: waits until Luigi is done with it. */
void chopper_adv_target_land(struct Actor *self)
{
    if (self->work.partner.joined == 0)
    {
        self->part->battleFlags.staysUp = 0;
        if (self->part->hp == 0)
            enemy_defeat(self);
        else
            self->state = NULL;
    }
}
