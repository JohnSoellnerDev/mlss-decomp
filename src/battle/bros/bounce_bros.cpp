/* Bounce Bros. (gLuigiBrosAttacks[0]): Luigi jumps on Mario's head and from there on the target. In the
 * advanced form Mario joins him in the air, and each of them can take an enemy of his own. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/bros/bounce_bros.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

static void bounce_bros_line_up(struct Actor *self);
static void bounce_bros_luigi_arrive(struct Actor *self);
static void bounce_bros_wait_mario(struct Actor *self);
static void bounce_bros_get_ready(struct Actor *self);
static void bounce_bros_wind_up(struct Actor *self);
static void bounce_bros_jump(struct Actor *self);
static void bounce_bros_over_mario(struct Actor *self);
static void bounce_bros_weak_land(struct Actor *self);
static void bounce_bros_low_jump(struct Actor *self);
static void bounce_bros_low_fly(struct Actor *self);
static void bounce_bros_good_drop(struct Actor *self);
static void bounce_bros_good_land(struct Actor *self);
static void bounce_bros_high_jump(struct Actor *self);
static void bounce_bros_high_rise(struct Actor *self);
static void bounce_bros_high_fall(struct Actor *self);
static void bounce_bros_mario_wind_up(struct Actor *self);
static void bounce_bros_mario_jump(struct Actor *self);
static void bounce_bros_mario_join(struct Actor *self);
static void bounce_bros_joint_dive(struct Actor *self);
static void bounce_bros_joint_fall(struct Actor *self);
static void bounce_bros_joint_return(struct Actor *self);
static void bounce_adv_mario_jump(struct Actor *self);
static void bounce_adv_mario_join(struct Actor *self);
static void bounce_adv_land(struct Actor *self);
static void bounce_adv_joint_jump(struct Actor *self);
static void bounce_adv_joint_fly(struct Actor *self);
static void bounce_adv_joint_hit(struct Actor *self);
static void bounce_adv_split(struct Actor *self);
static void bounce_adv_luigi_fly(struct Actor *self);
static void bounce_adv_luigi_return(struct Actor *self);
static void bounce_adv_luigi_land(struct Actor *self);
static void bounce_adv_luigi_end(struct Actor *self);
static void bounce_adv_luigi_drop(struct Actor *self);
static void bounce_adv_mario_aim(struct Actor *self);
static void bounce_adv_mario_fly(struct Actor *self);
static void bounce_adv_mario_return(struct Actor *self);
static void bounce_adv_mario_land(struct Actor *self);
static void bounce_adv_mario_end(struct Actor *self);
static void bounce_adv_mario_drop(struct Actor *self);

/* The first state of the attack */
u32 bounce_bros_start(struct Actor *self)
{
    struct BroStats *stats = gParty->bros - (self->part->id + 1);
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    self->part->damageScale = stats->jumpScale;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    luigi->target = target;
    mario->target = target;
    mario->attack = luigi->attack = self->attack;
    target->savedState = NULL;
    luigi->savedState = NULL;
    mario->savedState = NULL;
    target->motionSpeed = 0x100;
    luigi->motionSpeed = 0x100;
    mario->motionSpeed = 0x100;
    self->state = bounce_bros_line_up;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void bounce_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_BOUNCE;
    gWorld->advance =
        (gParty->bros[PARTY_LUIGI].hintJump & 1) + (gParty->bros[PARTY_LUIGI].advancedJump & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        struct ActorPart *part = mario->part;

        path_set_end(mario, part->homeX / ONE_PIXEL + 8, part->homeY / ONE_PIXEL + 16,
                     part->homeZ / ONE_PIXEL, -1);

        path_set_speed(mario, 0x300);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        mario->sprite->flipX =
            ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
        mario->sprite->endMode = ANIM_LOOP;
    }

    mario->walk_to_end();

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        struct ActorPart *part = luigi->part;

        path_set_end(luigi, part->homeX / ONE_PIXEL - 20, part->homeY / ONE_PIXEL - 16,
                     part->homeZ / ONE_PIXEL, -1);

        path_set_speed(luigi, 0x400);
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        luigi->sprite->flipX =
            ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
        luigi->sprite->endMode = ANIM_LOOP;
    }

    self->state = bounce_bros_luigi_arrive;
}

static void bounce_bros_luigi_arrive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STAND, OWN_SPRITE, 0);
            luigi->sprite->flipX = 0;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        self->state = bounce_bros_wait_mario;
    }
}

static void bounce_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        luigi->path_start(16);

        self->state = bounce_bros_get_ready;
    }
}

static void bounce_bros_get_ready(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_GET_READY, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = bounce_bros_wind_up;
    }
}

static void bounce_bros_wind_up(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_WIND_UP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_WIND_UP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = bounce_bros_jump;
    }
}

static void bounce_bros_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 60, -1);

            u16 peak = 64;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x400);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_JUMP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = bounce_bros_over_mario;
    }
}

/* Luigi comes down on Mario: B for the high jump, A for the advanced form. */
static void bounce_bros_over_mario(struct Actor *self)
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

    path_step(luigi);
    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)))
    {
        play_sound(SE_WIND_UP, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_BOUNCE_TOSS, SPRITE_MARIO_BOUNCE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }
    }

    perFrame = luigi->motionStart;
    slowStart = perFrame * -8 + PATH_END;
    pressStart = PATH_END - perFrame * 4;
    goOnFrom = pressStart;
    pressEnd = perFrame * 10 + PATH_END;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* The window in which the attack splits: Luigi's button goes on with the normal form, Mario's with the advanced one */
        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            /* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else only a glimpse */
            if (gWorld->advance == ADVANCE_KNOWN)
                hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);
            else if (gWorld->advance == ADVANCE_HINT)
                hero_show_button(mario, BUTTON_IF_LEARNT, 24, 0, BUTTON_TAP);
            if (gWorld->advance != ADVANCE_NONE && (gSys.keys[1].pressed & A_BUTTON))
            {
                battle_word_show(WORD_ADVANCE, mario, 46, 0);
                hero_hide_button(luigi);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_ADVANCED << 12);
            }
            else if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_OK, luigi, 46, 0);
                hero_hide_button(luigi);
                hero_hide_button(mario);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            /* A miss in such a window */
            if (luigi->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;

                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(luigi);
                hero_hide_button(mario);
            }
            else if (luigi->progress <= pressEnd && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);
                    hero_hide_button(mario);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd))
    {
        if (result == TIMING_HIT)
        {
            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = bounce_bros_good_drop;
            self->state(self);

            return;
        }

        if (result == TIMING_ADVANCED)
        {
            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = bounce_adv_mario_jump;
            self->state(self);

            return;
        }
    }

    if (luigi->step_reached(pressStart))
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_BOUNCE_FLAP, SPRITE_LUIGI_BOUNCE, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }
    }

    if (luigi->step_reached(pressEnd))
        battle_raise_events(BATTLE_EVENT_CUE);

    if (luigi->arrived)
    {
        play_sound(SE_SWING, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, mario->baseZ / ONE_PIXEL + mario->ofsZ - 12,
                         -1);
            path_set_accel(luigi, 0, 0x33);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = bounce_bros_weak_land;
    }
}

/* Without a press Luigi sinks in and Mario is pressed flat. */
static void bounce_bros_weak_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 bZ;
    s32 aTop;

    path_accel_step(luigi);
    bZ = luigi->posZ / ONE_PIXEL;
    aTop = mario->ofsZ;
    if (bZ < aTop)
    {
        if (mario->sprite->scaleY == 0x100)
            play_sound(SE_SOFT_LANDING, -1);
        mario->sprite->scaleY = DIV(bZ << 8, aTop);
    }

    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_WIND_UP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_WIND_UP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = bounce_bros_low_jump;
    }
}

static void bounce_bros_low_jump(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ,
                         -1);

            path_set_height_over(luigi, target, 60);
            path_set_jump_speed(luigi, 0x600);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_JUMP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = bounce_bros_low_fly;
    }
}

static void bounce_bros_low_fly(struct Actor *self)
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

    path_step(luigi);
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd + perFrame * -7;
    pressEnd += perFrame * 5;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, -42, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;

            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, -42, 0);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;
        s32 contact;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (1 << 8);
            luigi->statusArg = 0;
            luigi->statusExtra = 0x100;
        }
        else
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (0 << 8);
            luigi->statusArg = 0;
            luigi->statusExtra = 0x100;
        }

        contact = bro_attack_hit(luigi, target, 0, 0, hit);
        luigi->count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(luigi);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                            luigi->posZ / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                            luigi->posZ / ONE_PIXEL, target);

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        luigi->arrived = 1;
    }

    if (mario->sprite->scaleY < 0x100)
    {
        mario->sprite->scaleY += 8;
        if (mario->sprite->scaleY > 0x100)
            mario->sprite->scaleY = 0x100;
    }

    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)) &&
        (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY))
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->step_reached(PATH_END))
    {
        play_sound(SE_BUMP, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_BOUNCE_LOW_JUMP, SPRITE_LUIGI_BOUNCE, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }
    }

    if (luigi->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x300);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            mario->sprite->flipX =
                ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->walk_to_end();

        play_sound(SE_BRO_JUMP, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                         luigi->part->homeZ / ONE_PIXEL, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 40;
            path_set_jump_speed(luigi, 0x7CC);
        }

        luigi->crouch_and_jump();
    }
}

static void bounce_bros_good_drop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        path_set_end(luigi, mario->baseX / ONE_PIXEL + mario->ofsX, mario->baseY / ONE_PIXEL + mario->ofsY,
                     mario->baseZ / ONE_PIXEL + mario->ofsZ - 16, -1);
        path_set_accel(luigi, 0, 0xB3);
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = bounce_bros_good_land;
}

static void bounce_bros_good_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 z;
    s32 ofsZ;
    s32 limitA = PATH_END;
    s32 limitB = PATH_END;

    path_accel_step(luigi);
    z = luigi->posZ / ONE_PIXEL;
    ofsZ = mario->ofsZ;
    if (z < ofsZ)
    {
        if (mario->sprite->scaleY == 0x100)
        {
            play_sound(SE_SOFT_LANDING, -1);
            if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
            {
                sprite_set_action(luigi, LUIGI_BOUNCE_LAND, SPRITE_LUIGI_BOUNCE, 0);
                luigi->sprite->endMode = ANIM_HOLD_LAST;
            }
        }

        mario->sprite->scaleY = DIV(z << 8, ofsZ);
    }

    if (luigi->step_reached(limitA))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (luigi->step_reached(limitB))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (luigi->arrived)
    {
        effect_spawn_at(EFFECT_ON_BRO, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);
        self->state = bounce_bros_high_jump;
    }
}

static void bounce_bros_high_jump(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ,
                         -1);

            path_set_height_over(luigi, target, 100);
            path_set_jump_speed(luigi, 0x600);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_JUMP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = bounce_bros_high_rise;
    }
}

/* Mario springs back to his size and walks half the way to the target; A at the top of Luigi's jump makes him
 * follow. */
static void bounce_bros_high_rise(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 goOnFrom;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(luigi);

    if (mario->sprite->scaleY < 0x100)
    {
        mario->sprite->scaleY += 0x10;
        if (mario->sprite->scaleY >= 0x100)
        {
            mario->sprite->scaleY = 0x100;

            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            {
                path_set_end(mario, ((target->baseX + mario->baseX) / ONE_PIXEL + target->ofsX) / 2,
                             ((target->baseY + mario->baseY) / ONE_PIXEL + target->ofsY) / 2, 0, -1);
                path_set_speed(mario, 0x400);
            }

            if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            {
                if (mario->part->id == PART_ID_MARIO)
                    sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
                else
                    sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

                mario->sprite->flipX =
                    ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
                mario->sprite->endMode = ANIM_LOOP;
            }

            mario->walk_to_end();
        }
    }

    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)) &&
        (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY))
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    pressEnd = DIV(luigi->ground << 14, luigi->dhStep);
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 4;
    pressStart = pressEnd - perFrame * 2;
    goOnFrom = pressStart;
    pressEnd += perFrame * 10;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, -34, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, -22, -34);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;

            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (luigi->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, -22, -34);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = bounce_bros_mario_wind_up;
        self->state(self);

        return;
    }

    if (luigi->step_reached(pressStart) && (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY))
    {
        sprite_set_action(mario, MARIO_BOUNCE_LEAP, SPRITE_MARIO_BOUNCE, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->progress >= pressEnd)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = bounce_bros_high_fall;
    }
}

static void bounce_bros_high_fall(struct Actor *self)
{
    s32 pressEnd;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 pathEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(luigi);

    if (luigi->step_reached(pressEnd))
    {
        play_sound(SE_BUMP, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_BOUNCE_HIGH_JUMP, SPRITE_LUIGI_BOUNCE, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }
    }

    perFrame = luigi->motionStart;
    slowStart = PATH_END + perFrame * -10;
    pressStart = PATH_END + perFrame * -7;
    pathEnd = PATH_END;
    pressEnd = pathEnd + perFrame * 5;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, -42, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;

            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, -42, 0);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;
        s32 contact;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (3 << 8);
            luigi->statusArg = 0;
            luigi->statusExtra = 0x100;
        }
        else
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (2 << 8);
            luigi->statusArg = 0;
            luigi->statusExtra = 0x100;
        }

        contact = bro_attack_hit(luigi, target, 0, 0, hit);
        luigi->count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(luigi);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_2, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                            luigi->posZ / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_2, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                            luigi->posZ / ONE_PIXEL, target);

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        luigi->arrived = 1;
    }

    if (!luigi->arrived)
        return;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        struct ActorPart *home = mario->part;
        path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL, -1);
        path_set_speed(mario, 0x300);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        mario->sprite->flipX =
            ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
        mario->sprite->endMode = ANIM_LOOP;
    }

    mario->walk_to_end();

    play_sound(SE_BRO_JUMP, -1);

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        path_set_end(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                     luigi->part->homeZ / ONE_PIXEL, -1);

        luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 40;
        path_set_jump_speed(luigi, 0x7CC);
    }

    luigi->crouch_and_jump();
}

static void bounce_bros_mario_wind_up(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, HERO_WIND_UP, SPRITE_MARIO, 0);
        else
            sprite_set_action(mario, HERO_WIND_UP, SPRITE_LUIGI, 0);

        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = bounce_bros_mario_jump;
}

static void bounce_bros_mario_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        effect_spawn_at(EFFECT_LEAP, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, luigi->baseX / ONE_PIXEL + luigi->ofsX,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, luigi->baseZ / ONE_PIXEL, -1);
            path_set_accel(mario, 0x600, 0);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_JUMP, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = bounce_bros_mario_join;
    }
}

static void bounce_bros_mario_join(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_accel_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_TAKE_HOLD, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, BOUNCE_PAIR_JOIN, SPRITE_MARIO_BOUNCE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, BOUNCE_PAIR_JOIN, SPRITE_LUIGI_BOUNCE, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = bounce_bros_joint_dive;
    }
}

static void bounce_bros_joint_dive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_DIVE, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ,
                         -1);
            path_set_accel(luigi, 0, 0x200);
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = bounce_bros_joint_fall;
    }
}

static void bounce_bros_joint_fall(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pressStart;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    slowStart = PATH_END;
    pressEnd = PATH_END;
    path_accel_step(luigi);

    mario->posX = luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;

    if (luigi->step_reached(pressEnd))
    {
        play_sound(SE_BUMP, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, BOUNCE_PAIR_BOUNCE, SPRITE_MARIO_BOUNCE, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, BOUNCE_PAIR_BOUNCE, SPRITE_LUIGI_BOUNCE, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }
    }

    if (luigi->step_reached(pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (luigi->step_reached(pressEnd))
        battle_raise_events(BATTLE_EVENT_CUE);

    gWorld->bothReturn = 1;

    perFrame = luigi->motionStart;
    slowStart = -(perFrame * 10) + PATH_END;
    pressStart = PATH_END - perFrame * 6;
    pressEnd = perFrame * 6 + PATH_END;
    pathEnd = PATH_END;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, -42, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;

            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, -42, 0);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;
        s32 contact;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (5 << 8);
            luigi->statusArg = 0;
            luigi->statusExtra = 0x100;
        }
        else
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (4 << 8);
            luigi->statusArg = 0;
            luigi->statusExtra = 0x100;
        }

        contact = bro_attack_hit(luigi, target, 0, 0, hit);
        luigi->count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(luigi);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_3, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                            luigi->posZ / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_3, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                            luigi->posZ / ONE_PIXEL, target);

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        luigi->arrived = 1;
    }

    gWorld->bothReturn = 0;
    if (luigi->arrived)
        self->state = bounce_bros_joint_return;
}

static void bounce_bros_joint_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                         mario->part->homeZ / ONE_PIXEL, -1);

            u16 peak = mario->baseZ / ONE_PIXEL + 40;

            mario->arcHeight = peak;
            path_set_jump_speed(mario, 0x7CC);
        }

        mario->crouch_and_jump();

        play_sound(SE_BRO_JUMP, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                         luigi->part->homeZ / ONE_PIXEL, -1);

            u16 peak = luigi->baseZ / ONE_PIXEL + 40;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x7CC);
        }

        luigi->crouch_and_jump();
    }
}

static void bounce_adv_mario_jump(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s32 ofsZ;

    gWorld->advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    actor_load_touch_box(mario, 0);
    play_sound(SE_BRO_JUMP, -1);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        ofsZ = -mario->boxMaxZ;
        path_set_end(mario, luigi->baseX / ONE_PIXEL + luigi->ofsX, luigi->baseY / ONE_PIXEL + luigi->ofsY,
                     luigi->baseZ / ONE_PIXEL + ofsZ, -1);
        path_set_speed(mario, 0x300);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, HERO_JUMP, SPRITE_MARIO, 0);
        else
            sprite_set_action(mario, HERO_JUMP, SPRITE_LUIGI, 0);

        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = bounce_adv_mario_join;
}

static void bounce_adv_mario_join(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, BOUNCE_PAIR_JOIN, SPRITE_MARIO_BOUNCE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, BOUNCE_PAIR_JOIN, SPRITE_LUIGI_BOUNCE, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX + 16,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 4;
            path_set_jump_speed(luigi, 0x600);
        }

        mario->posX = luigi->posX;
        mario->posY = luigi->posY;
        mario->posZ = luigi->posZ;
        effect_spawn_at(EFFECT_ON_BRO, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = bounce_adv_land;
    }
}

static void bounce_adv_land(struct Actor *self)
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
    pathEnd = pressEnd;

    path_step(luigi);

    mario->posX = luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;
    perFrame = luigi->motionStart;
    slowStart = pressEnd + perFrame * -10;
    pressStart = pressEnd + perFrame * -6;
    pressEnd += perFrame * 8;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 46, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;

            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = bounce_adv_split;
        self->state(self);

        return;
    }

    if (luigi->step_reached(PATH_END))
    {
        play_sound(SE_FALL_FLAT, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, BOUNCE_PAIR_BOUNCE, SPRITE_MARIO_BOUNCE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, BOUNCE_PAIR_BOUNCE, SPRITE_LUIGI_BOUNCE, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }
    }

    if (luigi->arrived)
        self->state = bounce_adv_joint_jump;
}

static void bounce_adv_joint_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_PAIR_JUMP, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, BOUNCE_PAIR_JUMP, SPRITE_MARIO_BOUNCE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, BOUNCE_PAIR_JUMP, SPRITE_LUIGI_BOUNCE, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ,
                         -1);

            path_set_height_over(luigi, target, 42);
            path_set_jump_speed(luigi, 0x800);
        }

        self->state = bounce_adv_joint_fly;
    }
}

static void bounce_adv_joint_fly(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    mario->posX = luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;
    if (luigi->arrived)
    {
        play_sound(SE_BUMP, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, BOUNCE_PAIR_FALL, SPRITE_MARIO_BOUNCE, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, BOUNCE_PAIR_FALL, SPRITE_LUIGI_BOUNCE, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = bounce_adv_joint_hit;
    }
}

static void bounce_adv_joint_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 result;

    if (luigi->sprite->animDone)
    {
        gWorld->bothReturn = 1;
        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        result = bro_attack_hit(mario, target, 0, 0,
                                HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | (6 << 8) | HIT_AS_JUMP |
                                    HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
        mario->count++;

        if (result == ATTACK_ON_SPIKES)
        {
            hero_start_return(mario);
            return;
        }

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
            s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

            effect_spawn_at(EFFECT_GOOD_HIT_3, aimX, aimY, aimZ, target);
        }

        gWorld->bothReturn = 0;
        play_sound(SE_BRO_JUMP, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                         mario->part->homeZ / ONE_PIXEL, -1);

            u16 peak = mario->baseZ / ONE_PIXEL + 16;

            mario->arcHeight = peak;
            path_set_jump_speed(mario, 0x700);
        }

        mario->crouch_and_jump();

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                         luigi->part->homeZ / ONE_PIXEL, -1);

            u16 peak = luigi->baseZ / ONE_PIXEL + 16;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x700);
        }

        luigi->crouch_and_jump();
    }
}

static void bounce_adv_split(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        mario->state = bounce_adv_mario_aim;

    play_sound(SE_BRO_JUMP, -1);
    gWorld->pressOpen = A_BUTTON | B_BUTTON;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, HERO_FLIP, SPRITE_LUIGI, 0);
        luigi->sprite->endMode = ANIM_LOOP;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX,
                     target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ, -1);

        path_set_height_over(luigi, target, 32);
        path_set_jump_speed(luigi, 0x800);
    }

    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = bounce_adv_luigi_fly;
}

/* Should the target be gone meanwhile, Luigi just comes down. */
static void bounce_adv_luigi_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(luigi);

    if (target->side == SIDE_OUT)
    {
        body_speed_slow(mario, luigi, target, 100);

        bros_undim_background();
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
            luigi->state = bounce_adv_luigi_drop;
        return;
    }

    pathEnd = PATH_END;
    perFrame = luigi->motionStart;
    slowStart = pathEnd + perFrame * -12;
    pressStart = pathEnd + perFrame * -8;
    pressEnd -= perFrame * -2;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, 46, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                luigi->timing = (luigi->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;

            luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing = (luigi->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;
        s32 contact;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (8 << 8);
            luigi->statusArg = 0;
            luigi->statusExtra = 0x100;
        }
        else
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (7 << 8);
            luigi->statusArg = 0;
            luigi->statusExtra = 0x100;
        }

        contact = bro_attack_hit(luigi, target, 0, 0, hit);
        luigi->count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(luigi);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_2, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                            luigi->posZ / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                            luigi->posZ / ONE_PIXEL, target);

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        luigi->arrived = 1;
    }

    if (luigi->arrived)
    {
        play_sound(SE_BUMP, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STOMP, SPRITE_LUIGI, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = bounce_adv_luigi_return;
    }
}

static void bounce_adv_luigi_return(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_FLIP_OFF, SPRITE_LUIGI, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                         luigi->part->homeZ / ONE_PIXEL, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 32;
            path_set_jump_speed(luigi, 0x700);
        }

        self->state = bounce_adv_luigi_land;
    }
}

static void bounce_adv_luigi_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_LAND, SPRITE_LUIGI, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = bounce_adv_luigi_end;
    }
}

static void bounce_adv_luigi_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        sprite_set_action(luigi, HERO_STAND, OWN_SPRITE, 0);
        luigi->sprite->flipX = 0;
        luigi->sprite->endMode = ANIM_LOOP;
        luigi->state = NULL;
    }
}

static void bounce_adv_luigi_drop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_jump_step(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_BRO_HURRY, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            luigi->sprite->flipX =
                ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;

            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();
    }
}

/* Any enemy but Luigi's target, or that one if it is alone */
static void bounce_adv_mario_aim(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct ActorPart *enemy;
    u32 candidates = 0;
    s32 index;

    for (index = 0; index < 6; index++)
    {
        enemy = gWorld->slots[index];
        if (enemy->body.side == SIDE_ENEMY && !enemy->untargetable && enemy != self->target->part)
        {
            candidates++;
            if (rand_below(candidates, mt19937_next()) == 0)
                target = &enemy->body;
        }
    }

    self->target = target;
    play_sound(SE_BRO_JUMP, -1);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HERO_FLIP, SPRITE_MARIO, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX,
                     target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ, -1);

        path_set_height_over(mario, target, 42);
        path_set_jump_speed(mario, 0x500);
    }

    mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = bounce_adv_mario_fly;
}

static void bounce_adv_mario_fly(struct Actor *self)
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

    if (target->side == SIDE_OUT)
    {
        body_speed_slow(mario, luigi, target, 100);

        bros_undim_background();
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            mario->state = bounce_adv_mario_drop;
        return;
    }

    pathEnd = PATH_END;
    perFrame = mario->motionStart;
    slowStart = pathEnd + perFrame * -12;
    pressStart = pathEnd + perFrame * -8;
    pressEnd -= perFrame * -2;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 46, 0);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;

            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 46, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;
        s32 contact;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (10 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }
        else
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (9 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }

        contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_2, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        mario->arrived = 1;
    }

    if (mario->arrived == 0)
        return;

    play_sound(SE_BUMP, -1);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HERO_STOMP, SPRITE_MARIO, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = bounce_adv_mario_return;
}

static void bounce_adv_mario_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_FLIP_OFF, SPRITE_MARIO, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                         mario->part->homeZ / ONE_PIXEL, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 32;
            path_set_jump_speed(mario, 0x700);
        }

        self->state = bounce_adv_mario_land;
    }
}

static void bounce_adv_mario_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_LAND_KNEELING, SPRITE_MARIO, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = bounce_adv_mario_end;
    }
}

static void bounce_adv_mario_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
        mario->sprite->flipX = 0;
        mario->sprite->endMode = ANIM_LOOP;
        mario->state = NULL;
    }
}

static void bounce_adv_mario_drop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_jump_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_BRO_HURRY, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            mario->sprite->flipX =
                ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->walk_to_end();
    }
}
