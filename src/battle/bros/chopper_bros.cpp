/* Chopper Bros. (gMarioBrosAttacks[3]): Mario hammers Luigi into the ground (A), jumps, and Luigi pops up
 * under him (B) and whirls him over the target. In the advanced form Luigi goes on under the enemy and
 * throws it up for Mario's hammer. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/bros/chopper_bros.h"
#include "system/interwork_glue.h"
#include "math/mt19937.h"
#include "battle/bros/hero_moves.h"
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

enum DashWork
{
    DASH_PRESSES = 2,
    DASH_UNTIL /* progress after which presses no longer count */
};

#define EFFECT_DIRT 0x5DF /* where somebody comes out of the ground */

extern const s8 gChopperDelayFirst[][2];
extern const s8 gChopperDelayRange[];

extern const s8 gChopperWindowFirst[][2];

extern const s8 gChopperWindowRange[];
extern const u8 gChopperMaxRounds[];

static void chopper_bros_line_up(struct Actor *self);
static void chopper_bros_mario_arrive(struct Actor *self);
static void chopper_bros_wait_luigi(struct Actor *self);
static void chopper_bros_get_ready(struct Actor *self);
static void chopper_bros_raise_hammer(struct Actor *self);
static void chopper_bros_hammer_luigi(struct Actor *self);
static void chopper_bros_missed_start(struct Actor *self);
static void chopper_bros_missed_dash(struct Actor *self);
static void chopper_bros_missed_hit(struct Actor *self);
static void chopper_bros_missed_recoil(struct Actor *self);
static void chopper_bros_missed_land(struct Actor *self);
static void chopper_bros_missed_return(struct Actor *self);
static void chopper_bros_bury_luigi(struct Actor *self);
static void chopper_bros_wait_buried(struct Actor *self);
static void chopper_bros_jump(struct Actor *self);
static void chopper_bros_fly(struct Actor *self);
static void chopper_bros_weak_swing(struct Actor *self);
static void chopper_bros_weak_hit(struct Actor *self);
static void chopper_bros_weak_recoil(struct Actor *self);
static void chopper_bros_weak_return(struct Actor *self);
static void chopper_bros_luigi_dig_out(struct Actor *self);
static void chopper_bros_luigi_hop(struct Actor *self);
static void chopper_bros_luigi_return(struct Actor *self);
static void chopper_bros_lift_off(struct Actor *self);
static void chopper_bros_rise(struct Actor *self);
static void chopper_bros_short_fall(struct Actor *self);
static void chopper_bros_short_land(struct Actor *self);
static void chopper_bros_short_return(struct Actor *self);
static void chopper_bros_luigi_pop_out(struct Actor *self);
static void chopper_bros_luigi_hop_off(struct Actor *self);
static void chopper_bros_luigi_land(struct Actor *self);
static void chopper_adv_start(struct Actor *self);
static void chopper_adv_send_luigi(struct Actor *self);
static void chopper_adv_burrow(struct Actor *self);
static void chopper_adv_weak_hit(struct Actor *self);
static void chopper_adv_weak_recoil(struct Actor *self);
static void chopper_adv_weak_land(struct Actor *self);
static void chopper_adv_weak_return(struct Actor *self);
static void chopper_adv_luigi_look_out(struct Actor *self);
static void chopper_adv_luigi_leave(struct Actor *self);
static void chopper_adv_luigi_come_home(struct Actor *self);
static void chopper_bros_whirl_start(struct Actor *self);
static void chopper_bros_whirl_down(struct Actor *self);
static void chopper_bros_whirl(struct Actor *self);
static void chopper_bros_whirl_land(struct Actor *self);
static void chopper_bros_whirl_return(struct Actor *self);
static void chopper_adv_pop_up(struct Actor *self);
static void chopper_adv_push(struct Actor *self);
static void chopper_adv_luigi_jump(struct Actor *self);
static void chopper_adv_hammer_luigi(struct Actor *self);
static void chopper_adv_stop(struct Actor *self);
static void chopper_adv_stop_land(struct Actor *self);
static void chopper_adv_stop_return(struct Actor *self);
static void chopper_adv_target_launch(struct Actor *self);
static void chopper_adv_target_fly(struct Actor *self);
static void chopper_adv_target_land(struct Actor *self);
static void chopper_adv_luigi_stop(struct Actor *self);
static void chopper_adv_luigi_walk_off(struct Actor *self);
static void chopper_adv_bury_luigi(struct Actor *self);
static void chopper_adv_sink(struct Actor *self);
static void chopper_adv_pick_delay(struct Actor *self);
static void chopper_adv_wait_fall(struct Actor *self);
static void chopper_adv_wait_press(struct Actor *self);
static void chopper_adv_slip(struct Actor *self);
static void chopper_adv_slip_catch(struct Actor *self);
static void chopper_adv_slip_carry(struct Actor *self);
static void chopper_adv_slip_jump_off(struct Actor *self);
static void chopper_adv_slip_dig_out(struct Actor *self);
static void chopper_adv_pop_up_again(struct Actor *self);
static void chopper_adv_push_again(struct Actor *self);
static void chopper_adv_luigi_jump_again(struct Actor *self);
static void chopper_adv_hammer_again(struct Actor *self);
static void chopper_adv_mario_return(struct Actor *self);
static void chopper_adv_finish(struct Actor *self);

/* The first state of the attack */
s32 chopper_bros_start(struct Actor *self)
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
    self->state = chopper_bros_line_up;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void chopper_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_CHOPPER;
    gWorld->advance =
        (gParty->bros[PARTY_MARIO].hintHammer & 1) + (gParty->bros[PARTY_MARIO].advancedHammer & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        struct ActorPart *part = luigi->part;

        path_set_end(luigi, part->homeX / ONE_PIXEL + 20, part->homeY / ONE_PIXEL - 16,
                     part->homeZ / ONE_PIXEL, -1);

        path_set_speed(luigi, 0x200);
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

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        struct ActorPart *part = mario->part;

        path_set_end(mario, part->homeX / ONE_PIXEL - 20, part->homeY / ONE_PIXEL + 16,
                     part->homeZ / ONE_PIXEL, -1);

        path_set_speed(mario, 0x200);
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

    self->state = chopper_bros_mario_arrive;
}

static void chopper_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = chopper_bros_wait_luigi;
    }
}

static void chopper_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == 0)
    {
        mario->path_start(16);

        self->state = chopper_bros_get_ready;
    }
}

static void chopper_bros_get_ready(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_advance_flagged(mario);
    if (mario->arrived)
    {
        play_sound(SE_SWING, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAMMER_RAISE, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_bros_raise_hammer;
    }
}

static void chopper_bros_raise_hammer(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->path_start(20);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = chopper_bros_hammer_luigi;
    }
}

static void chopper_bros_hammer_luigi(struct Actor *self)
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

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressStart))
        {
            body_speed_slow(mario, luigi, target, 20);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_OK, mario, 22, 0);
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
                    battle_word_show(WORD_MISS, mario, 22, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = chopper_bros_bury_luigi;
        self->state(self);

        return;
    }

    if (!mario->arrived)
        return;

    play_sound(SE_HAMMER_WEAK_HIT, -1);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_CHOPPER_KNOCKED_FLAT, SPRITE_LUIGI_CHOPPER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    effect_spawn_at(EFFECT_NONE, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL, mario->posZ / ONE_PIXEL,
                    luigi);

    self->state = chopper_bros_missed_start;
}

/* Mario only knocks Luigi over, who tumbles into the target. */
static void chopper_bros_missed_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_SWING, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_CHOPPER_DROP_HANDLE, SPRITE_MARIO_CHOPPER, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_CHOPPER_GET_UP, SPRITE_LUIGI_CHOPPER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_bros_missed_dash;
    }
}

static void chopper_bros_missed_dash(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        effect_spawn_at(EFFECT_NONE, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_CHOPPER_HOP, SPRITE_LUIGI_CHOPPER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX - 8,
                         target->baseY / ONE_PIXEL + target->ofsY, 8, -1);
            path_set_speed(luigi, 0x200);
        }

        self->state = chopper_bros_missed_hit;
    }
}

static void chopper_bros_missed_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_HIT, -1);

        luigi->statusArg = 0;
        luigi->statusExtra = 0x100;

        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | (0 << 8) | HIT_AS_HAMMER | HIT_PIERCES |
                           HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_WEAK_HIT, aimX, aimY, 20, target);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_CHOPPER_DASH, SPRITE_LUIGI_CHOPPER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        self->state = chopper_bros_missed_recoil;
    }
}

static void chopper_bros_missed_recoil(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX - 12,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 4;
            path_set_jump_speed(luigi, 0x500);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_BACKWARDS, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_bros_missed_land;
    }
}

static void chopper_bros_missed_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL, luigi);
        self->state = chopper_bros_missed_return;
    }
}

static void chopper_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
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

static void chopper_bros_bury_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HAMMER_STRIKE, SPRITE_MARIO_HAMMER, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_CHOPPER_POUNDED_IN, SPRITE_LUIGI_CHOPPER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    effect_spawn_at(EFFECT_HIT_BRO, mario->posX / ONE_PIXEL + 24, mario->posY / ONE_PIXEL,
                    mario->posZ / ONE_PIXEL + 24, luigi);
    self->state = chopper_bros_wait_buried;
}

static void chopper_bros_wait_buried(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAMMER_LEAN, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_bros_jump;
    }
}

static void chopper_bros_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_CHOPPER_IN_GROUND, SPRITE_LUIGI_CHOPPER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX - 24,
                         target->baseY / ONE_PIXEL + target->ofsY, 0, -1);

            u16 peak = 40;

            mario->arcHeight = peak;
            path_set_jump_speed(mario, 0x399);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAMMER_WAIT, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = chopper_bros_fly;
    }
}

static void chopper_bros_fly(struct Actor *self)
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
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* The window in which the attack splits: Luigi's button goes on with the normal form, Mario's with the advanced one */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            /* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else only a glimpse */
            if (gWorld->advance == ADVANCE_KNOWN)
                hero_show_button(mario, A_BUTTON, -24, 0, BUTTON_TAP);
            else if (gWorld->advance == ADVANCE_HINT)
                hero_show_button(mario, BUTTON_IF_LEARNT, -24, 0, BUTTON_TAP);
            if (gWorld->advance != ADVANCE_NONE && (gSys.keys[1].pressed & A_BUTTON))
            {
                battle_word_show(WORD_ADVANCE, mario, -36, 0);
                hero_hide_button(luigi);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_ADVANCED << 12);
            }
            else if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 46, -8);
                hero_hide_button(luigi);
                hero_hide_button(mario);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            /* A miss in such a window */
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;

                mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(luigi);
                hero_hide_button(mario);
            }
            else if (mario->progress <= pressEnd && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);
                    hero_hide_button(mario);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, -8);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        if (result == TIMING_HIT)
        {
            mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = chopper_bros_lift_off;
            self->state(self);

            return;
        }

        if (result == TIMING_ADVANCED)
        {
            mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = chopper_adv_start;
            self->state(self);

            return;
        }
    }

    if (mario->step_reached(PATH_END) && (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY))
    {
        sprite_set_action(mario, MARIO_CHOPPER_RISE_LOW, SPRITE_MARIO_CHOPPER, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (!mario->arrived)
        return;

    play_sound(SE_SOFT_LANDING, -1);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HAMMER_RAISE, SPRITE_MARIO_HAMMER, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_CHOPPER_LOOK_OUT, SPRITE_LUIGI_CHOPPER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX, mario->baseY / ONE_PIXEL + mario->ofsY,
                     16, -1);
        path_set_speed(mario, 0x100);
    }

    mario->motionStart = DIV(PATH_END, 4);
    self->state = chopper_bros_weak_swing;
}

static void chopper_bros_weak_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_SWING, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_HAMMER_BOUNCE, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_CHOPPER_LAUGH, SPRITE_LUIGI_CHOPPER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        effect_spawn_at(EFFECT_WEAK_HIT, luigi->posX / ONE_PIXEL + 28, luigi->posY / ONE_PIXEL,
                        luigi->posZ / ONE_PIXEL + 24, luigi);
        mario->path_start(5);

        self->state = chopper_bros_weak_hit;
    }
}

static void chopper_bros_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);

        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | (1 << 8) | HIT_AS_HAMMER | HIT_PIERCES |
                           HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX - 20;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_HIT_BRO, aimX, aimY, 16, target);
        }

        self->state = chopper_bros_weak_recoil;
    }
}

static void chopper_bros_weak_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX - 32,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 4;
            path_set_jump_speed(mario, 0x500);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_JUMP, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_bros_weak_return;
    }
}

static void chopper_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    if (mario->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
            luigi->state = chopper_bros_luigi_dig_out;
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

static void chopper_bros_luigi_dig_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_ENEMY_DIG, -1);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_CHOPPER_CLIMB_OUT, SPRITE_LUIGI_CHOPPER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->drawGroup = 0;
    luigi->drawDepth = 0;

    self->state = chopper_bros_luigi_hop;
}

static void chopper_bros_luigi_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_JUMP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->sprite->flipX = 1;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX - 24,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            luigi->arcHeight = luigi->baseZ / ONE_PIXEL + 32;
            path_set_jump_speed(luigi, 0x600);
        }

        self->state = chopper_bros_luigi_return;
    }
}

static void chopper_bros_luigi_return(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
    {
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

static void chopper_bros_lift_off(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        luigi->state = chopper_bros_luigi_pop_out;

    play_sound(SE_LIFT_OFF, -1);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_CHOPPER_SWING_DOWN, SPRITE_MARIO_CHOPPER, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, mario->baseX / ONE_PIXEL, mario->baseY / ONE_PIXEL,
                     target->baseZ / ONE_PIXEL + target->ofsZ + 6, -1);

        path_set_height_over(mario, target, 48);
        path_set_jump_speed(mario, 0x300);
    }

    mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = chopper_bros_rise;
}

/* A at the top keeps Mario in the air for the whirl. */
static void chopper_bros_rise(struct Actor *self)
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
        mario->arrived = 0;

    if ((mario->timing >> 12) == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 4, BUTTON_MASH);
            if ((gSys.keys[1].pressed & A_BUTTON) != 0)
            {
                battle_word_show(WORD_GREAT, mario, -8, -36);
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }

        if ((mario->timing >> 12) == TIMING_PENDING)
        {
            if (mario->step_reached(landing))
            {
                gWorld->pressDone |= A_BUTTON;

                mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(mario);
            }
            else if (mario->progress <= landing)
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
                        battle_word_show(WORD_MISS, mario, -8, -36);
                    }
                }
            }
        }
    }

    result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, landing) && result == TIMING_HIT)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            mario->state = chopper_bros_whirl_start;
        return;
    }

    if (mario->step_reached(slowStart) && (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY))
    {
        sprite_set_action(mario, MARIO_CHOPPER_RISE, SPRITE_MARIO_CHOPPER, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (!mario->arrived)
        return;

    play_sound(SE_LANDING, -1);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_CHOPPER_FLY, SPRITE_MARIO_CHOPPER, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX, mario->baseY / ONE_PIXEL + mario->ofsY, 0,
                     -1);
        path_set_accel(mario, 0, 0x66);
    }

    self->state = chopper_bros_short_fall;
}

/* One hit, when Mario passes the top of the target */
static void chopper_bros_short_fall(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 hitZ;

    path_accel_step(mario);
    hitZ = target->baseZ + target->ofsZ * ONE_PIXEL - 4 * ONE_PIXEL;
    if ((mario->posZ - hitZ) * (mario->baseZ - hitZ) < 0)
    {
        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | (2 << 8) | HIT_AS_HAMMER | HIT_PIERCES |
                           HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(EFFECT_WEAK_HIT, aimX, aimY, 20, target);
        }
    }

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL + 2,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_CHOPPER_FALL_FLAT, SPRITE_MARIO_CHOPPER, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = chopper_bros_short_land;
    }
}

static void chopper_bros_short_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_CHOPPER_GET_UP, SPRITE_MARIO_CHOPPER, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = chopper_bros_short_return;
    }
}

static void chopper_bros_short_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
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

static void chopper_bros_luigi_pop_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_LIFT_OFF, -1);
    effect_spawn_at(EFFECT_DIRT, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL, luigi->posZ / ONE_PIXEL,
                    luigi);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_CHOPPER_SPIN_OUT, SPRITE_LUIGI_CHOPPER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->drawGroup = 0;
    luigi->drawDepth = 0;

    self->state = chopper_bros_luigi_hop_off;
}

static void chopper_bros_luigi_hop_off(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->baseX / ONE_PIXEL + luigi->ofsX - 32,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, 0, -1);

            u16 peak = 24;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x400);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            luigi->state = chopper_bros_luigi_land;
            hero_jump(luigi);
        }
    }
}

static void chopper_bros_luigi_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_FALL_FLAT, -1);
    effect_spawn_at(EFFECT_LANDING, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL, luigi->posZ / ONE_PIXEL,
                    luigi);
    luigi->state = NULL;
}

static void chopper_adv_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX, mario->baseY / ONE_PIXEL + mario->ofsY,
                     23, -1);

        u16 peak = 24;

        mario->arcHeight = peak;
        path_set_jump_speed(mario, 0x300);
    }

    self->state = chopper_adv_send_luigi;
}

static void chopper_adv_send_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    path_step(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX + 24,
                         target->baseY / ONE_PIXEL + target->ofsY, 0, -1);
            path_set_speed(luigi, 0x166);
        }

        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = chopper_adv_burrow;
    }
}

/* Luigi on his way: B when he is under the target. Too late, and he passes below it while Mario strikes it
 * once. */
static void chopper_adv_burrow(struct Actor *self)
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
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 25);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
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
                    }
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing = (luigi->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = chopper_adv_pop_up;
        self->state(self);

        return;
    }

    if (luigi->arrived)
    {
        play_sound(SE_ENEMY_DIG, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_CHOPPER_HOP_OUT, SPRITE_LUIGI_CHOPPER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->drawGroup = 0;
        luigi->drawDepth = 0;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
            luigi->state = chopper_adv_luigi_look_out;

        play_sound(SE_SWING, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->path_start(5);

        self->state = chopper_adv_weak_hit;
    }
}

static void chopper_adv_weak_hit(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);

        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | (3 << 8) | HIT_AS_HAMMER | HIT_PIERCES |
                           HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

            effect_spawn_at(0, aimX, aimY, 0, target);
        }

        self->state = chopper_adv_weak_recoil;
    }
}

static void chopper_adv_weak_recoil(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->animDone) /* animation done */
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX - 32,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 2;
            path_set_jump_speed(mario, 0x300);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_FALL, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_adv_weak_land;
    }
}

static void chopper_adv_weak_land(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_LAND, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_adv_weak_return;
    }
}

static void chopper_adv_weak_return(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->animDone)
    {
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

static void chopper_adv_luigi_look_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_CHOPPER_LOOK_ROUND, SPRITE_LUIGI_CHOPPER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        self->state = chopper_adv_luigi_leave;
    }
}

/* Out of the picture on the right, to come home from the left */
static void chopper_adv_luigi_leave(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end_on_screen(luigi, 272, luigi->baseY / ONE_PIXEL, 0);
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

        self->state = chopper_adv_luigi_come_home;
    }
}

static void chopper_adv_luigi_come_home(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    if (luigi->arrived)
    {
        luigi->posX -= 304 * ONE_PIXEL;
        luigi->baseX = luigi->posX;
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

static void chopper_bros_whirl_start(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    target->part->staysUp = 1;

    mario->statusArg = 0;
    mario->statusExtra = 0x100;

    bro_attack_hit(mario, target, 0, 0,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | (4 << 8) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
    mario->count++;

    if (target->part->hp > 0 || target->part->staysUp)
    {
        s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
        s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;

        effect_spawn_at(EFFECT_WHIRL_HIT, aimX, aimY, 16, target);
    }

    mario->work[DASH_UNTIL] = mario->progress + 10 * PATH_END;
    mario->work[DASH_PRESSES] = 0;
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_CHOPPER_WHIRL, SPRITE_MARIO_CHOPPER, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    hero_show_button(mario, A_BUTTON, 24, 4, BUTTON_TAP);

    self->state = chopper_bros_whirl_down;
}

static void chopper_bros_whirl_down(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, mario->baseX / ONE_PIXEL, mario->baseY / ONE_PIXEL, target->baseZ / ONE_PIXEL,
                     -1);
        path_set_speed(mario, 0x400);
    }

    mario->path_start(50);

    hero_show_button(mario, A_BUTTON, 24, 4, BUTTON_TAP);
    self->state = chopper_bros_whirl;
}

/* Every press of A is another hit; while the player's help slows things down it takes three. The whirl lasts
 * 50 frames at full speed: the limit for a pause (dash.until) is ten times as long and never reached. */
static void chopper_bros_whirl(struct Actor *self)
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
        mario->work[DASH_PRESSES]++;
    if ((mario->motionSpeed == 0x100 && mario->work[DASH_PRESSES] > 0) || mario->work[DASH_PRESSES] > 2)
    {
        battle_word_show(WORD_GREAT, mario, -8, -36);

        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | (4 << 8) | HIT_AS_HAMMER | HIT_PIERCES |
                           HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 x;
            s32 y;

            x = target->baseX / ONE_PIXEL + target->ofsX;
            y = target->baseY / ONE_PIXEL + target->ofsY;
            effect_spawn_at(EFFECT_WHIRL_HIT, x, y, 16, target);
        }

        mario->work[DASH_UNTIL] = mario->progress + 10 * PATH_END;
        mario->work[DASH_PRESSES] = 0;
    }

    if (mario->work[DASH_UNTIL] < mario->progress)
        mario->arrived = 1;
    if (!mario->arrived)
        return;

    play_sound(SE_WIND_UP, -1);

    body_speed_slow(mario, luigi, target, 100);

    bros_undim_background();
    hero_hide_button(mario);
    target->part->staysUp = 0;

    if (target->part->hp == 0)
        enemy_defeat(target);

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        struct ActorPart *home = luigi->part;
        path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL, -1);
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

    if (mario->posZ == 0)
    {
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
    else
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);
            path_set_accel(mario, 0, 0x66);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_FALL, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_bros_whirl_land;
    }
}

static void chopper_bros_whirl_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_LAND, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_bros_whirl_return;
    }
}

static void chopper_bros_whirl_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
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

static void chopper_adv_pop_up(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    target->part->staysUp = 1;
    target->work[PARTNER_JOINED] = 1;
    if (target->baseZ == 0 && (target->side == SIDE_HERO || target->side == SIDE_ENEMY))
        target->state = chopper_adv_target_launch;

    effect_spawn_at(EFFECT_DIRT, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL, luigi->posZ / ONE_PIXEL,
                    luigi);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_CHOPPER_POP_UP, SPRITE_LUIGI_CHOPPER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    luigi->path_start(8);

    self->state = chopper_adv_push;
}

/* The target flies up as soon as Luigi's head reaches it. */
static void chopper_adv_push(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (target->work[PARTNER_JOINED] != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        (target->side == SIDE_HERO || target->side == SIDE_ENEMY))
    {
        target->state = chopper_adv_target_launch;
    }

    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, 0, -1);

            luigi->arcHeight = 32;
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

        self->state = chopper_adv_luigi_jump;
    }
}

static void chopper_adv_luigi_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)))
    {
        if (target->work[PARTNER_JOINED] != 0)
        {
            target->work[PARTNER_JOINED] = 0;
            battle_word_show(WORD_MISS, luigi, 46, 8);
            target->part->staysUp = 0;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }
    }

    if (target->work[PARTNER_JOINED] != 0 && target->baseZ < luigi->posZ + luigi->ofsZ &&
        (target->side == SIDE_HERO || target->side == SIDE_ENEMY))
        target->state = chopper_adv_target_launch;

    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STAND, OWN_SPRITE, 0);
            luigi->sprite->flipX = 0;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->path_start(10);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = chopper_adv_hammer_luigi;
    }
}

static void chopper_adv_hammer_luigi(struct Actor *self)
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
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressStart))
        {
            body_speed_slow(mario, luigi, target, 25);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, -24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, -42, 16);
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
                    battle_word_show(WORD_MISS, mario, -42, 16);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = chopper_adv_bury_luigi;
        self->state(self);

        return;
    }

    if (!mario->arrived)
        return;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        luigi->state = chopper_adv_luigi_stop;

    self = mario;
    if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
    {
        sprite_set_action(self, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = chopper_adv_stop;
}

static void chopper_adv_stop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);
            path_set_accel(mario, 0, 0x66);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_FALL, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_adv_stop_land;
    }
}

static void chopper_adv_stop_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_LAND, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_LAND, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_adv_stop_return;
    }
}

static void chopper_adv_stop_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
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

/* State of the enemy: hit from below it flies up and back to its place, with the whole enemy if it is a part
 * of one. Enemies that dodge hammers do not mind. */
static void chopper_adv_target_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *owner;
    struct ActorPart *part;
    void (*next)(struct Actor *);

    if (self->part->tmpl->reaction & AVOIDS_HAMMER)
    {
        next = NULL;
    }
    else
    {
        battle_word_show(WORD_GREAT, luigi, 46, 8);
        owner = self;
        play_sound(SE_LAUNCH, -1);

        self->part->tossed = 1;

        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        bro_attack_hit(mario, self, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | (5 << 8) | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        mario->count++;

        if (self->part->hp > 0 || self->part->staysUp)
        {
            s32 aimX = self->baseX / ONE_PIXEL + self->ofsX;
            s32 aimY = self->baseY / ONE_PIXEL + self->ofsY;

            effect_spawn_at(EFFECT_GREAT_HIT_3, aimX, aimY, 22, self);
        }

        self->work[PARTNER_JOINED] = 0;

        if (self->part->link != NULL)
        {
            /* a part of a bigger enemy: the main part flies */
            self->state = NULL;
            part = self->part;
            while (!(part->tmpl->status & IS_MAIN_PART))
                part = part->link;

            self = &part->body;
            self->motionSpeed = owner->motionSpeed;
        }

        self->target = owner;

        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
        {
            path_set_end(self, self->part->homeX / ONE_PIXEL, self->part->homeY / ONE_PIXEL,
                         self->part->homeZ / ONE_PIXEL, -1);

            self->arcHeight = self->part->homeZ / ONE_PIXEL + 96;
            path_set_jump_speed(self, 0x600);
        }

        next = chopper_adv_target_fly;
    }

    self->state = next;
}

static void chopper_adv_target_fly(struct Actor *self)
{
    struct Actor *target = self->target;

    path_step(self);
    if (self->arrived)
    {
        self->state = NULL;
        target->state = chopper_adv_target_land;
    }
}

/* State of the enemy: waits until Luigi is done with it. */
static void chopper_adv_target_land(struct Actor *self)
{
    if (self->work[PARTNER_JOINED] == 0)
    {
        self->part->staysUp = 0;
        if (self->part->hp == 0)
            enemy_defeat(self);
        else
            self->state = NULL;
    }
}

static void chopper_adv_luigi_stop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_CHOPPER_FALL_FLAT, SPRITE_LUIGI_CHOPPER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = chopper_adv_luigi_walk_off;
}

static void chopper_adv_luigi_walk_off(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->baseX += 32 * ONE_PIXEL;
        luigi->posX = luigi->baseX;

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end_on_screen(luigi, 272, luigi->baseY / ONE_PIXEL, 0);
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

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
            luigi->state = chopper_adv_luigi_come_home;
    }
}

static void chopper_adv_bury_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    self->target->work[PARTNER_JOINED] = 1;
    effect_spawn_at(EFFECT_HIT_BRO, mario->posX / ONE_PIXEL + 28, mario->posY / ONE_PIXEL,
                    mario->posZ / ONE_PIXEL + 16, mario);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HAMMER_POSE_SWING, SPRITE_MARIO_DODGE_HAMMER, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    mario->path_start(5);

    self->state = chopper_adv_sink;
}

static void chopper_adv_sink(struct Actor *self)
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

    if (mario->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_CHOPPER_POUNDED_IN, SPRITE_LUIGI_CHOPPER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = chopper_adv_pick_delay;
    }
}

/* A random number between two of the bounds, whichever of them is the lower one. */
static s32 rand_between_bounds(const s8 *bounds, s32 a, s32 b)
{
    s32 start;

    if (bounds[a] < bounds[b])
        start = bounds[a] + rand_below(bounds[b] - bounds[a], mt19937_next());
    else
        start = bounds[b] + rand_below(bounds[a] - bounds[b], mt19937_next());

    return start;
}

/* How long this round waits: fixed for the first four, random after */
static void chopper_adv_pick_delay(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    if (mario->sprite->animDone)
    {
        s16 round = mario->timing & 0xFFF;

        if (round >= 0 && round < 4)
        {
            mario->dy = gChopperDelayFirst[round][0];
            mario->dh = gChopperDelayFirst[mario->timing & 0xFFF][1];
        }
        else
        {
            const s8 *bounds = gChopperDelayRange;

            marioPart->body.dy = rand_between_bounds(bounds, 0, 2);
            mario->dh = rand_between_bounds(bounds, 1, 3);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            mario->motionStart = mario->dy != 0 ? DIV(PATH_END, mario->dy) : PATH_END;
            mario->progress = 0;
            mario->arrived = 0;
        }

        self->state = chopper_adv_wait_fall;
    }
}

/* Until the target has come down far enough; a press here is too early. */
static void chopper_adv_wait_fall(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0 &&
        (self->side == SIDE_HERO || self->side == SIDE_ENEMY))
        self->state = chopper_adv_slip;
    if (target->state != NULL)
    {
        if (target->baseZ < target->posZ)
            return;
        if (mario->dh < target->posZ / ONE_PIXEL)
            return;
    }

    mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = chopper_adv_wait_press;
}

static void chopper_adv_wait_press(struct Actor *self)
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
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressStart))
        {
            body_speed_slow(mario, luigi, target, 25);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }

                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;

                mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(luigi);
            }
            else if (mario->progress <= pressEnd)
            {
                if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
                {
                    gWorld->pressDone |= B_BUTTON;

                    if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                    {
                        mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                        body_speed_slow(mario, luigi, target, 100);

                        bros_undim_background();
                        hero_hide_button(luigi);
                    }
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = chopper_adv_pop_up_again;
        self->state(self);

        return;
    }

    if (!mario->arrived)
        return;

    mario->path_start(1);

    self->state = chopper_adv_slip;
}

static void chopper_adv_slip(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        target->work[PARTNER_JOINED] = 0;
        play_sound(SE_HOP, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(mario, HERO_JUMP, SPRITE_LUIGI, 0);

            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 8, -1);

            u16 peak = 24;

            mario->arcHeight = peak;
            path_set_jump_speed(mario, 0x400);
        }

        mario->path_start(15);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);
            path_set_speed(luigi, 0x400);
        }

        luigi->path_start(12);

        self->state = chopper_adv_slip_catch;
    }
}

static void chopper_adv_slip_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct ActorPart *data = self->part;

    path_step(mario);
    path_step(luigi);
    if (luigi->arrived)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_CHOPPER_LOOK_OUT, SPRITE_LUIGI_CHOPPER, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->sprite->flipX = 1;
        self->state = chopper_adv_slip_carry;
    }
}

static void chopper_adv_slip_carry(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    path_step(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_CHOPPER_CARRIED, SPRITE_MARIO_CHOPPER, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_CHOPPER_CARRY, SPRITE_LUIGI_CHOPPER, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->sprite->flipX = 0;

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            data = mario->part;
            path_set_end(mario, data->homeX / ONE_PIXEL + 16, data->homeY / ONE_PIXEL + 24,
                         data->homeZ / ONE_PIXEL + 8, -1);
            path_set_speed(mario, 0x180);
        }

        self->state = chopper_adv_slip_jump_off;
    }
}

static void chopper_adv_slip_jump_off(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;

    if (mario->arrived)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                         mario->part->homeZ / ONE_PIXEL, -1);

            mario->arcHeight = mario->part->homeZ / ONE_PIXEL + 32;
            path_set_jump_speed(mario, 0x500);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            mario->state = NULL;
            hero_jump(mario);
        }

        self = luigi;
        play_sound(SE_ENEMY_DIG, -1);
        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
        {
            sprite_set_action(self, LUIGI_CHOPPER_JUMP_OUT, SPRITE_LUIGI_CHOPPER, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;
        }

        luigi->drawGroup = 0;
        luigi->drawDepth = 0;

        self->state = chopper_adv_slip_dig_out;
    }
}

static void chopper_adv_slip_dig_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                         luigi->part->homeZ / ONE_PIXEL, -1);

            luigi->arcHeight = luigi->part->homeZ / ONE_PIXEL + 32;
            path_set_jump_speed(luigi, 0x500);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            luigi->state = NULL;
            hero_jump(luigi);
        }
    }
}

static void chopper_adv_pop_up_again(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    target->work[PARTNER_JOINED] = 1;
    if (target->baseZ == 0 && (target->side == SIDE_HERO || target->side == SIDE_ENEMY))
        target->state = chopper_adv_target_launch;

    effect_spawn_at(EFFECT_DIRT, luigi->posX / ONE_PIXEL, luigi->posY / ONE_PIXEL, luigi->posZ / ONE_PIXEL,
                    luigi);
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_CHOPPER_POP_UP, SPRITE_LUIGI_CHOPPER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    luigi->path_start(8);

    self->state = chopper_adv_push_again;
}

/* Picks the next window for Mario's hammer and ends the attack after the most rounds this Bros. level allows
 * (0: no end). */
static void chopper_adv_push_again(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 limit;

    path_advance_flagged(luigi);
    if (target->work[PARTNER_JOINED] != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        (target->side == SIDE_HERO || target->side == SIDE_ENEMY))
    {
        target->state = chopper_adv_target_launch;
    }

    if (!luigi->arrived)
        return;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX,
                     target->baseY / ONE_PIXEL + target->ofsY, 0, -1);

        luigi->arcHeight = 32;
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

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HAMMER_POSE_WAIT, SPRITE_MARIO_DODGE_HAMMER, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    s16 round = mario->timing & 0xFFF;

    if (round >= 0 && round < 3)
    {
        mario->dy = gChopperWindowFirst[round][0];
        mario->dh = gChopperWindowFirst[mario->timing & 0xFFF][1];
    }
    else
    {
        const s8 *bounds = gChopperWindowRange;

        mario->dy = rand_between_bounds(bounds, 0, 2);
        mario->dh = rand_between_bounds(bounds, 1, 3);
    }

    mario->timing++;

    limit = gChopperMaxRounds[gWorld->brosLevel];
    if (limit != 0 && limit <= (mario->timing & 0xFFF))
    {
        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = chopper_adv_finish;
    }
    else
    {
        self->state = chopper_adv_luigi_jump_again;
    }
}

static void chopper_adv_luigi_jump_again(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    s32 whole = luigi->dhStep;
    s32 rise = luigi->ground;
    if (luigi->step_reached_at(DIV(rise << 14, whole)))
    {
        if (target->work[PARTNER_JOINED] != 0)
        {
            target->work[PARTNER_JOINED] = 0;
            battle_word_show(WORD_MISS, luigi, 46, 8);
            target->part->staysUp = 0;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }
    }

    if (target->work[PARTNER_JOINED] != 0 && target->baseZ < luigi->posZ + luigi->ofsZ &&
        (target->side == SIDE_HERO || target->side == SIDE_ENEMY))
        target->state = chopper_adv_target_launch;

    if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
    {
        if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
            self->state = chopper_adv_finish;
        play_sound(SE_CHOPPER_FINISH, -1);
    }

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STAND, OWN_SPRITE, 0);
            luigi->sprite->flipX = 0;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        mario->path_start(12);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);

        self->state = chopper_adv_hammer_again;
    }
}

static void chopper_adv_hammer_again(struct Actor *self)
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

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 25);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, -24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, -42, 0);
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
                    battle_word_show(WORD_MISS, mario, -42, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = chopper_adv_bury_luigi;
        self->state(self);

        return;
    }

    if (mario->step_reached(pressStart) && (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY))
    {
        sprite_set_action(mario, HAMMER_POSE_UP, SPRITE_MARIO_DODGE_HAMMER, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (!mario->arrived)
        return;

    target->work[PARTNER_JOINED] = 0;
    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_CHOPPER_FALL_FLAT, SPRITE_LUIGI_CHOPPER, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        luigi->state = chopper_adv_luigi_stop;

    self = mario;
    if (self->side == SIDE_HERO || self->side == SIDE_ENEMY)
    {
        sprite_set_action(self, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = chopper_adv_mario_return;
}

static void chopper_adv_mario_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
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

static void chopper_adv_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        target->work[PARTNER_JOINED] = 0;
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
