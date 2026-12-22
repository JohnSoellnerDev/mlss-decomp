/* Splash Bros., second part: both heroes drop on the target together, and the advanced form, in which Mario
 * bounces off Luigi a second time. The start of Swing Bros. (gMarioBrosAttacks[1]) follows; the rest of it is
 * in pair_regroup.c. */

#include "global.h"
#include "struct/party.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/actor_part.h"
#include "actor/actor_candidates.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_walk_partner.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "script/slot_values.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "hero/bros_timing.h"
#include "hero/pair_to_partner.h"
#include "hero/hero_inline.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* Luigi hangs 30 px below Mario. */
void splash_bros_pair_rise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ - (0x1E << 8);
    if (mario->flags.motion.done)
    {
        play_sound(0x8E, -1);
        PUT_AT_ACTOR(luigi, mario);
        HERO_PLAY_ONCE(mario, 5, SPRITE_MARIO_SPLASH);
        HERO_PLAY_ONCE(luigi, 3, SPRITE_LUIGI_SPLASH);
        effect_spawn_at(0x2F90, POS_PX(mario) + 0x17, mario);
        self->state = splash_bros_pair_dive_start;
    }
}

void splash_bros_pair_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_PX(target), -1);
            path_set_accel(mario, 0, 0xC0);
        }
        HERO_PLAY_ONCE(mario, 6, SPRITE_MARIO_SPLASH);
        HERO_PLAY_ONCE(luigi, 4, SPRITE_LUIGI_SPLASH);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_bros_pair_dive;
    }
}

void splash_bros_pair_dive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 pressStart;
    s32 slowStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pathEnd = PATH_END;
    pressStart = 0x4000;
    path_accel_step(mario);
    gWorld->brosFlags.bits.bothReturn = 1;
    perFrame = mario->motionStart;
    slowStart = pressStart + perFrame * -7;
    pressStart += perFrame * -5;
    pressEnd = pathEnd + perFrame * 7;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 50, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, mario, A_BUTTON, -0x14, 0x14, 2, -0x2A, 0x14, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, mario, A_BUTTON, -0x2A, 0x14, mario, luigi, target);
    }
    PRESS_HIT(mario, pathEnd, pressEnd, target,
              HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              4, 5, 0x70B, 0x2E47);

    PUT_AT_ACTOR(luigi, mario);
    gWorld->brosFlags.bits.bothReturn = 0;

    if (step_reached(mario, pressStart))
        set_cur_flags_both(0x40000000);

    if (step_reached(mario, PATH_END))
    {
        play_sound(0x55, -1);
        HERO_PLAY_LOOP(mario, 7, SPRITE_MARIO_SPLASH);
        HERO_PLAY_LOOP(luigi, 5, SPRITE_LUIGI_SPLASH);
    }

    if (mario->flags.motion.done)
        self->state = splash_bros_pair_return;
}

void splash_bros_pair_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_JUMP_HOME(luigi);
        play_sound(0x2B, -1);
        HERO_JUMP_HOME(mario);
    }
}

void splash_bros_luigi_leap(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario), AIM_Y(mario), mario->baseZ / 0x100 - 0x1E, -1);
            SET_JUMP_ARC(luigi, mario->baseZ / 0x100 + 0x14, 0x800);
        }
        HERO_ACT_ONCE(luigi, HERO_JUMP);
        self->state = splash_bros_luigi_catch;
    }
}

void splash_bros_luigi_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Sprite *spriteA;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        effect_spawn_at(0x2F7D, POS_PX(mario), mario);
        play_sound(0x54, -1);
        HERO_START_PATH(luigi, 20);
        spriteA = mario->sprite;
        sprite_set_action(luigi, 2, SPRITE_LUIGI_SPLASH, spriteA->frame);
        sprite_set_action(mario, spriteA->anim, SPRITE_ID(spriteA), spriteA->frame);
        self->state = splash_bros_pair_hang;
    }
}

/* Mario flies on until he is over Luigi, faster when Luigi is behind him. */
void splash_adv_turn_back(struct Actor *self)
{
    struct Actor *mario;

    struct Actor *luigi;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->baseX < mario->baseX)
    {
        u16 *progress = &mario->progress;

        *progress -= (mario->motionStart * mario->motionSpeed) / 0x80;
    }
    path_step(mario);
    if ((mario->posX - luigi->baseX) * (mario->baseX - luigi->baseX) <= 0)
    {
        mario->posX = luigi->baseX;
        mario->posY = luigi->baseY;
        HERO_PLAY_ONCE(mario, 8, SPRITE_MARIO_SPLASH);
        HERO_START_PATH(mario, 8);
        self->state = splash_adv_drop_start;
    }
}

void splash_adv_drop_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_PX(luigi) - 8, -1);
            SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 0x20, 0x300);
        }
        HERO_PLAY_ONCE(luigi, 6, SPRITE_LUIGI_SPLASH);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_adv_land_on_luigi;
    }
}

/* Luigi has to throw Mario back up with B. */
void splash_adv_land_on_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 zLimit;
    s32 perFrame;
    s32 slowStart;
    s32 goOnFrom;
    s32 pressStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(mario);

    zLimit = luigi->ofsZ - 0xC;
    if (mario->posZ / 0x100 < zLimit)
    {
        if (luigi->sprite->scaleY == 0x100)
            play_sound(0x7C, -1);
        luigi->sprite->scaleY = DIV(mario->posZ, zLimit);
    }

    perFrame = mario->motionStart;
    slowStart = -(perFrame << 3) + 0x4000;
    goOnFrom = PATH_END - perFrame * 6;
    pressStart = goOnFrom;
    pressEnd = perFrame * 4 + PATH_END;
    if (mario->progress < pressEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, luigi, B_BUTTON, 0x18, 0, 1, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    ON_GOOD_PRESS(mario, goOnFrom, pressEnd, splash_adv_launch)

    if (!mario->flags.motion.done)
        return;

    play_sound(0x30, -1);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 8, AIM_Y(target), AIM_Z(target) - 8, -1);
        JUMP_ON_TOP(mario, target, 0x1000, 0x40, 0x600);
    }
    HERO_PLAY_LOOP(mario, 0xC, SPRITE_MARIO);
    HERO_PLAY_ONCE(luigi, 7, SPRITE_LUIGI_SPLASH);
    self->state = splash_adv_low_hit;
}

void splash_adv_low_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 result;

    path_step(mario);
    SPRING_BACK(luigi, 0x10);
    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        HERO_PLAY_ONCE(mario, 0xC, SPRITE_MARIO_SPLASH);
        HERO_PLAY_LOOP(luigi, HERO_STAND, SPRITE_LUIGI);
        SET_HIT_STATUS(mario, 0, 0x100);
        result = bro_attack_hit(mario, target, 0, 0,
                                HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_AS_JUMP |
                                    HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
        mario->count++;
        if (result == 1)
        {
            hero_start_return(mario);
            return;
        }
        SPAWN_HIT_EFFECT(0x70B, target);
        HERO_START_PATH(mario, 8);
        self->state = splash_adv_low_bounce;
    }
}

void splash_adv_low_bounce(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x30, -1);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario) - 0x3C, AIM_Y(mario), 0, -1);
            SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 0x28, 0x500);
        }
        HERO_PLAY_LOOP(mario, 0xB, SPRITE_MARIO);
        self->state = splash_adv_low_land;
    }
}

void splash_adv_low_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, 8, SPRITE_MARIO_KNOCKBACK);
        mario->sprite->oam.bits.flipX = 1;
        self->state = splash_adv_low_return;
    }
}

void splash_adv_low_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void splash_adv_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    play_sound(0x62, -1);
    effect_spawn_at(0x2F9E, POS_PX(mario), mario);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_PX(target) + 0x3C, -1);
        JUMP_ON_TOP(mario, target, 0x1000, 0x40, 0x600);
    }
    HERO_PLAY_LOOP(mario, 9, SPRITE_MARIO_SPLASH);
    HERO_PLAY_ONCE(luigi, 7, SPRITE_LUIGI_SPLASH);
    self->state = splash_adv_rise;
}

void splash_adv_rise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    SPRING_BACK(luigi, 0x10);
    if (mario->flags.motion.done)
    {
        HERO_PLAY_LOOP(mario, 3, SPRITE_MARIO_SPLASH);
        HERO_START_PATH(mario, 0xC);
        self->state = splash_adv_dive_start;
    }
}

void splash_adv_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_PX(target) - 4, -1);
            path_set_accel(mario, 0, 0xCC); /* start speed 0, acceleration 0xCC */
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_adv_dive;
    }
}

void splash_adv_dive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    u32 hit;
    s32 linked;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;
    path_accel_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 6;
    pressStart = pressEnd - perFrame * 4;
    pressEnd += perFrame * 2;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, mario, A_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, mario, A_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    result = TIMING_RESULT(mario);

    if (result != TIMING_PENDING && step_in_window(mario, pathEnd, pressEnd))
    {
        if (result > TIMING_MISSED)
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(8) | HIT_AS_JUMP | HIT_PIERCES |
                  HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            linked = hit_target(mario, target, hit);
        }
        else
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(7) | HIT_AS_JUMP | HIT_PIERCES |
                  HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            linked = hit_target(mario, target, hit);
        }
        mario->count++;
        if (!(hit & HIT_PIERCES) && linked == 1)
        {
            hero_start_return(mario);
            return;
        }
        if (result > TIMING_MISSED)
            effect_spawn_at(0x2E47, POS_PX(mario), target);
        else
            effect_spawn_at(0x70B, POS_PX(mario), target);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        mario->flags.bits.absTarget = 1;
    }

    if (mario->flags.bits.absTarget == 0)
        return;
    effect_spawn_at(0x2FF9, POS_PX(mario), mario);
    HERO_PLAY_LOOP(mario, 0xB, SPRITE_MARIO_SPLASH);
    HERO_PLAY_LOOP(luigi, HERO_STAND, SPRITE_LUIGI);
    self->state = splash_adv_bounce_off;
}

void splash_adv_bounce_off(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario) - 60, AIM_Y(mario), 0, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 40; /* the arc's peak */
            path_set_jump_speed(mario, 0x500);
        }
        HERO_PLAY_LOOP(mario, 0xA, SPRITE_MARIO_SPLASH);
        self->state = splash_adv_tumble;
    }
}

void splash_adv_tumble(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (step_reached(mario, 0x1555) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_LOOP(mario, 9, SPRITE_MARIO_SPLASH);
    }
    /* two thirds */
    if (step_reached(mario, 0x2AAA) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_LOOP(mario, 3, SPRITE_MARIO_SPLASH);
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, 8, SPRITE_MARIO_KNOCKBACK);
        self->state = splash_adv_return;
    }
}

void splash_adv_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);

        HERO_RETURN_HOME(luigi, 0x400);

        HERO_RETURN_HOME(mario, 0x400);
    }
}

void splash_bros_pair_hang(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
            mario->state = splash_bros_pair_rise;
        luigi->state = NULL;
    }
}

void splash_bros_luigi_join(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(luigi))
        luigi->state = splash_bros_luigi_wind_up;
    self->state = splash_bros_idle;
}

void splash_bros_luigi_stop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->progress > 0x1FFF)
    {
        play_sound(0x53, -1);
        HERO_PLAY_LOOP(luigi, 1, SPRITE_LUIGI_SPLASH);
        luigi->sprite->flags.bits.hold = 1;
        luigi->state = NULL;
    }
}

void splash_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        HERO_STAND(mario);
        self->state = splash_bros_wait_luigi;
    }
}

void splash_bros_luigi_wind_up(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_ACT_ONCE(luigi, HERO_WIND_UP);
    self->state = splash_bros_luigi_leap;
}

/* Luigi's states run the attack until he has reached Mario. */
void splash_bros_idle(struct Actor *self)
{
}

u32 swing_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, swing_bros_line_up);
    return 1;
}

void swing_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_SWING;
    gWorld->mode.bits.advance =
        ((gParty->bros[0].hintJump >> 1) & 1) + (((u32)gParty->bros[0].advancedJump >> 1) & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(0x53, -1);

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, battle_map_camera_x(battle_map()) + 0x50,
                     battle_map_camera_y(battle_map()) + 0x6E, 0, -1);
        path_set_speed(luigi, 0x200);
    }
    HERO_REST_AND_END(luigi);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, battle_map_camera_x(battle_map()) + 0x28,
                     battle_map_camera_y(battle_map()) + 0x6E, 0, -1);
        path_set_speed(mario, 0x200);
    }
    HERO_REST(mario);
    self->state = swing_bros_mario_arrive;
}
