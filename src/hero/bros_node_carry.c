/* The solo hand attacks (gMarioSoloAttacks[2], gLuigiSoloAttacks[2]): Mario's Firebrand and Luigi's
 * Thunderhand. The flame or spark charges over the hero's hand (Actor.link.heroNode); a press once it is full
 * makes a strong hit. */

#include "global.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_node_carry.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_parts.h"
#include "hero/body_steps.h"
#include "battle/partner_contact.h"
#include "hero/timed_press.h"
#include "hero/world_mode.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

s32 mario_hand_start(struct Actor *self)
{
    START_HERO_ATTACK(self, mario_hand_walk);
    return 1;
}

/* The weight changes the speed at random here: 0.4 to 0.7 times the normal one when Mario is heavy, 1.5 to 1.8
 * times when he is light. */
void mario_hand_walk(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 0.4) * 0x100;
        self->sprite->animSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 0.4) * 0x10;
    }
    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 1.5) * 0x100;
        self->sprite->animSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 1.5) * 0x10;
    }
    play_sound(0x3F, -1);
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, AIM_X(target) - 0x20, AIM_Y(target), 0, -1);
        set_motion_start(mario, 0x300);
    }
    HERO_REST(mario);
    self->state = mario_hand_raise;
}

void mario_hand_raise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x157, -1);
        HERO_PLAY_ONCE(mario, 0, 0x2026);
        mario->link.heroNode = spawn_obj_by_id(0x208A, 0, 2, 1);
        HERO_START_PATH(mario, 70);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = mario_hand_charge;
    }
}

/* The first 70 frames: a press is too early and hits weakly. */
void mario_hand_charge(struct Actor *self)
{
    struct Actor *mario;
    struct Sprite *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerAction;
    struct Sprite *spr;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    progressEnd = 0x4000;
    progressStart = 0;
    state_stack_advance_progress(mario);
    node = mario->link.heroNode;
    sprite_entry_update(node);
    node->x = mario->sprite->x + 0x14;
    node->y = mario->sprite->y - 0xE;
    node->depth = mario->sprite->depth - 1;
    if (mario->progress < progressEnd)
        mario->flags.bits.absTarget = 0;
    PRESS_ALONE(mario, A_BUTTON, progressStart, progressEnd);
    timerAction = TIMING_RESULT(mario);
    if (timerAction != TIMING_PENDING && step_in_window(mario, progressStart, progressEnd) &&
        timerAction > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, mario_hand_weak_throw);
        return;
    }
    if (!mario->flags.motion.done)
        return;
    play_sound(0x158, -1);
    spr = mario->link.heroNode;
    obj_load_record(spr, 1, -1, NULL, 0);
    spr->flags.bits.mode = ANIM_LOOP;
    HERO_START_PATH(mario, 0x78);
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = mario_hand_charged;
}

/* The flame has its full size: 120 frames to press A in. */
void mario_hand_charged(struct Actor *self)
{
    struct Actor *mario;
    struct Sprite *node;
    s32 windowEnd;
    s32 windowStart;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    windowEnd = PATH_END;
    windowStart = 0;
    state_stack_advance_progress(mario);
    node = mario->link.heroNode;
    sprite_entry_update(node);
    node->x = mario->sprite->x + 0x14;
    node->y = mario->sprite->y - 0xE;
    node->depth = mario->sprite->depth - 1;
    if (mario->progress < windowEnd)
        mario->flags.bits.absTarget = 0;
    PRESS_ALONE(mario, A_BUTTON, windowStart, windowEnd);
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, windowStart, windowEnd) &&
        timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, mario_hand_good_throw);
        return;
    }
    if (mario->flags.motion.done)
        self->state = mario_hand_weak_throw;
}

extern const u8 gPartShapeRow02[];

void mario_hand_weak_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    play_sound(0xAD, -1); /* plays sound 0xAD */
    obj_release_node(mario->link.heroNode);
    mario->link.heroNode = NULL;
    HERO_PLAY_ONCE(mario, 2, 0x2026);
    HERO_START_PATH(mario, 2);
    self->state = mario_hand_weak_hit;
}

void mario_hand_weak_rest(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(mario, 0xF);
        self->state = mario_hand_weak_end;
    }
}

void mario_hand_weak_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        HERO_STAND(mario);
        HERO_START_PATH(mario, 2);
        self->state = mario_hand_weak_return;
    }
}

void mario_hand_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        /* hero A */
        HERO_RETURN_HOME(mario, 0x400);

        /* hero B */
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

void mario_hand_good_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    play_sound(0x9C, -1);
    obj_release_node(mario->link.heroNode);
    mario->link.heroNode = NULL;
    HERO_PLAY_ONCE(mario, 1, 0x2026);
    HERO_START_PATH(mario, 2);
    self->state = mario_hand_good_hit;
}

void mario_hand_good_rest(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(mario, 0x12);
        self->state = mario_hand_good_end;
    }
}

void mario_hand_good_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        HERO_STAND(mario);
        HERO_START_PATH(mario, 2);
        self->state = mario_hand_good_return;
    }
}

void mario_hand_good_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        HERO_RETURN_HOME(mario, 0x400);
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

void mario_hand_good_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target;

    target = self->target;
    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        SET_HIT_STATUS(mario, 0, 0x100);
        resolve_contact_action(mario, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_SOLO | HIT_STEP(1) | HIT_FIRE | HIT_PIERCES |
                                   HIT_POPUP_ON_GROUND);
        mario->count++;
        self->state = mario_hand_good_rest;
    }
}

void mario_hand_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target;

    target = self->target;
    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        SET_HIT_STATUS(mario, 0, 0x100);
        resolve_contact_action(mario, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_SOLO | HIT_STEP(0) | HIT_FIRE | HIT_PIERCES |
                                   HIT_POPUP_ON_GROUND);
        mario->count++;
        self->state = mario_hand_weak_rest;
    }
}

s32 luigi_hand_start(struct Actor *self)
{
    START_HERO_ATTACK(self, luigi_hand_walk);
    return 1;
}

void luigi_hand_walk(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 0.4) * 0x100;
        self->sprite->animSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 0.4) * 0x10;
    }
    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 1.5) * 0x100;
        self->sprite->animSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 1.5) * 0x10;
    }
    play_sound(0x3F, -1);
    if (ACTOR_ACTIVE(luigi))
    {
        place_targets(luigi, AIM_X(target) - 0x20, AIM_Y(target), 0, -1);
        set_motion_start(luigi, 0x300);
    }
    HERO_REST(luigi);
    self->state = luigi_hand_raise;
}

void luigi_hand_raise(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x87, -1);
        HERO_PLAY_ONCE(luigi, 0, 0x2055);
        luigi->link.heroNode = spawn_obj_by_id(0x208B, 0, 2, 1);
        HERO_START_PATH(luigi, 82);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = luigi_hand_charge;
    }
}

void luigi_hand_charge(struct Actor *self)
{
    struct Actor *luigi;
    struct Sprite *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerMode;
    struct Sprite *rec;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    progressEnd = PATH_END;
    progressStart = 0;
    state_stack_advance_progress(luigi);
    node = luigi->link.heroNode;
    sprite_entry_update(node);
    node->x = luigi->sprite->x + 0x14;
    node->y = luigi->sprite->y - 0xE;
    node->depth = luigi->sprite->depth - 1;
    if (luigi->progress < progressEnd)
        luigi->flags.bits.absTarget = 0;
    PRESS_ALONE(luigi, B_BUTTON, progressStart, progressEnd);
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, progressStart, progressEnd) &&
        timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, luigi_hand_weak_throw);
        return;
    }
    if (!luigi->flags.motion.done)
        return;
    play_sound(0x156, -1);
    rec = luigi->link.heroNode;

    obj_load_record(rec, 1, -1, NULL, 0);
    rec->flags.bits.mode = ANIM_LOOP;
    HERO_START_PATH(luigi, 0x78);
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = luigi_hand_charged;
}

void luigi_hand_charged(struct Actor *self)
{
    struct Actor *luigi;
    struct Sprite *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerMode;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    progressEnd = PATH_END;
    progressStart = 0;
    state_stack_advance_progress(luigi);
    node = luigi->link.heroNode;
    sprite_entry_update(node);
    node->x = luigi->sprite->x + 0x14;
    node->y = luigi->sprite->y - 0xE;
    node->depth = luigi->sprite->depth - 1;
    if (luigi->progress < progressEnd)
        luigi->flags.bits.absTarget = 0;
    PRESS_ALONE(luigi, B_BUTTON, progressStart, progressEnd);
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, progressStart, progressEnd) &&
        timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, luigi_hand_good_throw);
        return;
    }
    if (luigi->flags.motion.done)
        self->state = luigi_hand_weak_throw;
}

/* sprite_set_action arguments for a hero standing still, without and with a pose. */

void luigi_hand_weak_throw(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    sound_stop_song(0x87);
    sound_stop_song(0x156);
    play_sound(0x9B, -1);
    obj_release_node(luigi->link.heroNode);
    luigi->link.heroNode = NULL;
    HERO_PLAY_ONCE(luigi, 2, 0x2055);
    HERO_START_PATH(luigi, 8);
    self->state = luigi_hand_weak_hit;
}

void luigi_hand_weak_rest(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(luigi, 0xF);
        self->state = luigi_hand_weak_end;
    }
}

void luigi_hand_weak_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_STAND(luigi);
        HERO_START_PATH(luigi, 2);
        self->state = luigi_hand_weak_return;
    }
}

void luigi_hand_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        /* hero A */
        HERO_GO_HOME(mario, 0x400);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            /* face left unless the move goes right */
            mario->sprite->oam.bits.flipX = PATH_GOES_LEFT(mario);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(mario);

        /* hero B */
        HERO_GO_HOME(luigi, 0x400);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = PATH_GOES_LEFT(luigi);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(luigi);
    }
}

void luigi_hand_good_throw(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    sound_stop_song(0x156);
    play_sound(0x9A, -1);
    obj_release_node(luigi->link.heroNode);
    luigi->link.heroNode = NULL;
    HERO_PLAY_ONCE(luigi, 1, 0x2055);
    HERO_START_PATH(luigi, 1);
    self->state = luigi_hand_good_hit;
}

void luigi_hand_good_rest(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(luigi, 0x12);
        self->state = luigi_hand_good_end;
    }
}

void luigi_hand_good_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_STAND(luigi);
        HERO_START_PATH(luigi, 2);
        self->state = luigi_hand_good_return;
    }
}

void luigi_hand_good_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        /* hero A */
        HERO_GO_HOME(mario, 0x400);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            mario->sprite->oam.bits.flipX = PATH_GOES_LEFT(mario);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(mario);

        /* hero B */
        HERO_GO_HOME(luigi, 0x400);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = PATH_GOES_LEFT(luigi);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_END(luigi);
    }
}

void luigi_hand_good_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;

    target = self->target;
    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        SET_HIT_STATUS(luigi, 0, 0x100);
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_SOLO | HIT_STEP(1) | HIT_THUNDER | HIT_PIERCES |
                                   HIT_POPUP_ON_GROUND);
        luigi->count++;
        self->state = luigi_hand_good_rest;
    }
}

void luigi_hand_weak_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;

    target = self->target;
    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        SET_HIT_STATUS(luigi, 0, 0x100);
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_SOLO | HIT_STEP(0) | HIT_THUNDER | HIT_PIERCES |
                                   HIT_POPUP_ON_GROUND);
        luigi->count++;
        self->state = luigi_hand_weak_rest;
    }
}
