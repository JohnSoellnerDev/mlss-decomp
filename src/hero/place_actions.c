/* Bounce Bros. in the advanced form: Mario joins Luigi in the air. B when they land sends each of them against
 * an enemy of his own, with a press for each; without it they jump on the target together. */

#include "global.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/place_actions.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "hero/pair_arrive.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "actor/actor_inline.h"

void bounce_adv_mario_jump(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s32 ofsZ;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    actor_load_touch_box(mario, 0);
    play_sound(0x2B, -1);
    if (ACTOR_ACTIVE(mario))
    {
        ofsZ = -mario->boxMaxZ;
        path_set_end(mario, AIM_X(luigi), AIM_Y(luigi), luigi->baseZ / 0x100 + ofsZ, -1);
        path_set_speed(mario, 0x300);
    }
    HERO_ACT_ONCE(mario, HERO_JUMP);
    self->state = bounce_adv_mario_join;
}

void bounce_adv_mario_join(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 x;
    s32 y;
    s32 z;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        HERO_PLAY_ONCE(mario, 2, 0x2031);
        HERO_PLAY_ONCE(luigi, 2, 0x2060);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) + 0x10, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, luigi->baseZ / 0x100 + 4, 0x600);
        }
        x = luigi->posX;
        mario->posX = x;
        y = luigi->posY;
        mario->posY = y;
        z = luigi->posZ;
        mario->posZ = z;
        effect_spawn_at(0x2F7D, x / 0x100, y / 0x100, z / 0x100, mario);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = bounce_adv_land;
    }
}

void bounce_adv_land(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead10;
    s32 lead6;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    full = PATH_END;
    path_step(luigi);
    mario->posX = luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;
    rate = luigi->motionStart;
    lead10 = end - rate * 10;
    lead6 = end - rate * 6;
    end += rate << 3;

    if (luigi->progress < end)
    {
        luigi->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead10, 20, mario, luigi, target);

        if (step_in_window(luigi, lead6, end))
        {
            hero_show_button(luigi, 2, 0x18, 0, 0);
            if ((gSys.keys[1].pressed & B_BUTTON) != 0)
            {
                battle_word_show(1, luigi, 0x2E, 0);
                hero_hide_button(luigi);
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    body_speed_reset(mario, luigi, target);
                    bros_undim_background();
                }
                SET_TIMING_RESULT(luigi, TIMING_HIT);
            }
        }

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (step_reached(luigi, end))
            {
                press_mark_b_done();
                SET_TIMING_RESULT(luigi, TIMING_MISSED);
                body_speed_reset(mario, luigi, target);
                bros_undim_background();
                hero_hide_button(luigi);
            }
            else if (luigi->progress <= end && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
            {
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(6, luigi, 0x2E, 0);
                }
            }
        }
    }
    tmode = TIMING_RESULT(luigi);
    if (tmode != TIMING_PENDING && step_in_window(luigi, full, end) && tmode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, bounce_adv_split);
        return;
    }

    if (step_reached(luigi, PATH_END))
    {
        play_sound(0x2E, -1);
        HERO_PLAY_ONCE(mario, 3, 0x2031);
        HERO_PLAY_ONCE(luigi, 3, 0x2060);
    }
    if (luigi->flags.motion.done)
    {
        self->state = bounce_adv_joint_jump;
    }
}

void bounce_adv_joint_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x130, -1);
        HERO_PLAY_ONCE(mario, 4, 0x2031);
        HERO_PLAY_ONCE(luigi, 4, 0x2060);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(target), -1);
            JUMP_ON_TOP(luigi, target, 0x6E4, 0x2A, 0x800);
        }
        self->state = bounce_adv_joint_fly;
    }
}

void bounce_adv_joint_fly(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    mario->posX = luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;
    if (luigi->flags.motion.done)
    {
        play_sound(0x55, -1);
        HERO_PLAY_ONCE(mario, 5, 0x2031);
        HERO_PLAY_ONCE(luigi, 5, 0x2060);
        self->state = bounce_adv_joint_hit;
    }
}

void bounce_adv_joint_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 result;

    if (luigi->sprite->flags.bits.animDone)
    {
        gWorld->brosFlags.bits.bothReturn = 1;
        SET_HIT_STATUS(mario, 0, 0x100);
        result = resolve_contact_action(mario, target, 0, 0,
                                        HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_AS_JUMP |
                                            HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
        mario->count++;
        if (result == 1)
        {
            hero_start_return(mario);
            return;
        }
        SPAWN_HIT_EFFECT(0x2E47, target);
        gWorld->brosFlags.bits.bothReturn = 0;
        play_sound(0x2B, -1);

        HERO_JUMP_HOME_BY(mario, mario->baseZ / 0x100 + 0x10, 0x700, hero_crouch_and_jump);
        HERO_JUMP_HOME_BY(luigi, luigi->baseZ / 0x100 + 0x10, 0x700, hero_crouch_and_jump);
    }
}

void bounce_adv_split(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (ACTOR_ACTIVE(mario))
    {
        mario->state = bounce_adv_mario_aim;
    }
    play_sound(0x2B, -1);
    gWorld->mode.bits.pressOpen = 3;
    HERO_PLAY_LOOP(luigi, 0xC, SPRITE_LUIGI);
    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_PX(target), -1);
        JUMP_ON_TOP(luigi, target, 0x400, 0x20, 0x800);
    }
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = bounce_adv_luigi_fly;
}

/* Should the target be gone meanwhile, Luigi just comes down. */
void bounce_adv_luigi_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 full;
    s32 rate;
    s32 lead12;
    s32 lead8;
    s32 end;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    path_step(luigi);

    if (target->mode.bits.side == SIDE_OUT)
    {
        body_speed_reset(mario, luigi, target);
        bros_undim_background();
        if (ACTOR_ACTIVE(luigi))
            luigi->state = bounce_adv_luigi_drop;
        return;
    }

    full = PATH_END;
    rate = luigi->motionStart;
    lead12 = full + rate * -12;
    lead8 = full + rate * -8;
    end -= rate * -2;

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead12, 20, mario, luigi, target);
        PRESS_WINDOW(luigi, lead8, end, luigi, B_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, end, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(luigi);

    if (tmode != TIMING_PENDING && step_in_window(luigi, full, end))
    {
        PRESS_HIT(luigi, target, tmode,
                  HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                      HIT_POPUP_ON_BODY,
                  7, 8, 0x6E3, 0x2E29);
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x55, -1);
        HERO_PLAY_ONCE(luigi, 7, SPRITE_LUIGI);
        self->state = bounce_adv_luigi_return;
    }
}

void bounce_adv_luigi_return(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_PLAY_ONCE(luigi, 0xB, SPRITE_LUIGI);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, HOME_PX(luigi->part), -1);
            SET_JUMP_ARC(luigi, luigi->baseZ / 0x100 + 0x20, 0x700);
        }
        self->state = bounce_adv_luigi_land;
    }
}

void bounce_adv_luigi_drop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Sprite *sprite;
    s16 *jumpX;
    s32 mirror;

    path_jump_step(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x53, -1);
        HERO_GO_HOME(luigi, 0x400);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            sprite = luigi->sprite;
            mirror = 0;
            jumpX = &PATH_ENDS(luigi->targetX)->from;
            if (!(jumpX[0] < jumpX[1]))
                mirror = 1;
            sprite->oam.bits.flipX = mirror;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(luigi);
    }
}

/* Any enemy but Luigi's target, or that one if it is alone */
void bounce_adv_mario_aim(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct ActorPart *enemy;
    u32 candidates = 0;
    s32 index;

    for (index = 0; index < 6; index++)
    {
        enemy = gWorld->slots[index];
        if (enemy->body.mode.bits.side == SIDE_ENEMY && !enemy->attackFlags.bits.untargetable &&
            enemy != self->target->part)
        {
            candidates++;
            if (rand_below(candidates, mt19937_next()) == 0)
                target = &enemy->body;
        }
    }
    self->target = target;
    play_sound(0x2B, -1);
    HERO_PLAY_LOOP(mario, 0xC, SPRITE_MARIO);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_PX(target), -1);
        JUMP_ON_TOP(mario, target, 0x6E4, 0x2A, 0x500);
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = bounce_adv_mario_fly;
}

void bounce_adv_mario_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead12;
    s32 lead8;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    path_step(mario);
    if (target->mode.bits.side == SIDE_OUT)
    {
        body_speed_reset(mario, luigi, target);
        bros_undim_background();
        if (ACTOR_ACTIVE(mario))
            mario->state = bounce_adv_mario_drop;
        return;
    }

    full = PATH_END;
    rate = mario->motionStart;
    lead12 = full + rate * -12;
    lead8 = full + rate * -8;
    end -= rate * -2;

    if (mario->progress < end)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, lead12, 20, mario, luigi, target);
        PRESS_WINDOW(mario, lead8, end, mario, A_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, end, mario, A_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(mario);

    if (tmode != TIMING_PENDING && step_in_window(mario, full, end))
    {
        PRESS_HIT(mario, target, tmode,
                  HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                      HIT_POPUP_ON_BODY,
                  9, 10, 0x6E3, 0x2E29);
    }

    if (mario->flags.bits.absTarget == 0)
        return;
    play_sound(0x55, -1);
    HERO_PLAY_ONCE(mario, 7, SPRITE_MARIO);
    self->state = bounce_adv_mario_return;
}

/* sprite_set_action ids for a hero standing still, without and with a pose. */

void bounce_adv_mario_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_ONCE(mario, 0xB, SPRITE_MARIO);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, HOME_PX(mario->part), -1);
            SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 0x20, 0x700);
        }
        self->state = bounce_adv_mario_land;
    }
}

void bounce_adv_mario_drop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_jump_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        HERO_REST_AND_END(mario);
    }
}

void bounce_adv_mario_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        HERO_PLAY_ONCE(mario, 0xD, SPRITE_MARIO);
        self->state = bounce_adv_mario_end;
    }
}

void bounce_adv_luigi_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        HERO_PLAY_ONCE(luigi, HERO_LAND, SPRITE_LUIGI);
        self->state = bounce_adv_luigi_end;
    }
}

void bounce_bros_mario_wind_up(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    HERO_ACT_ONCE(mario, HERO_WIND_UP);
    self->state = bounce_bros_mario_jump;
}

void bounce_bros_get_ready(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_PLAY_ONCE(luigi, 0, 0x205E);
        self->state = bounce_bros_wind_up;
    }
}

void bounce_bros_luigi_arrive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_STAND(luigi);
        self->state = bounce_bros_wait_mario;
    }
}

void bounce_adv_mario_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        sprite_set_action(mario, 0, 0xFFFFFFFF, 0);
        mario->sprite->oam.bits.flipX = 0;
        mario->sprite->flags.bits.mode = ANIM_LOOP;
        mario->state = NULL;
    }
}

void bounce_adv_luigi_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        sprite_set_action(luigi, 0, 0xFFFFFFFF, 0);
        luigi->sprite->oam.bits.flipX = 0;
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
        luigi->state = NULL;
    }
}
