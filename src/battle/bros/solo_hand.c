/* The solo hand attacks (gMarioSoloAttacks[2], gLuigiSoloAttacks[2]): Mario's Firebrand and Luigi's
 * Thunderhand. The flame or spark charges over the hero's hand (Actor.link.handLight); a press once it is
 * full makes a strong hit. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/pair_start.h"
#include "battle/bros/solo_hand.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/sound.h"

s32 mario_hand_start(struct Actor *self)
{
    START_HERO_ATTACK(self, mario_hand_walk);
    return 1;
}

/* The weight changes the speed at random here: 0.4 to 0.7 times the normal one when Mario is heavy, 1.5 to
 * 1.8 times when he is light. */
void mario_hand_walk(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 0.4) * 256;
        self->sprite->animSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 0.4) * ANIM_SPEED(1);
    }

    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 1.5) * 256;
        self->sprite->animSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 1.5) * ANIM_SPEED(1);
    }

    play_sound(SE_BRO_RUN, -1);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 32, AIM_Y(target), 0, -1);
        path_set_speed(mario, FIXED(3));
    }

    HERO_WALK(mario);
    self->state = mario_hand_raise;
}

void mario_hand_raise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_HAND_CHARGE, -1);
        HERO_PLAY_ONCE(mario, HAND_RAISE, SPRITE_MARIO_HAND);
        mario->link.handLight = sprite_create(SPRITE_FLAME, HAND_LIGHT_GROW, 2, 1);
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
    s32 pressEnd;
    s32 pressStart;
    struct Sprite *spr;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(mario);
    node = mario->link.handLight;
    sprite_show(node);
    node->x = mario->sprite->x + 20;
    node->y = mario->sprite->y - 14;
    node->depth = mario->sprite->depth - 1;

    if (mario->progress < pressEnd)
        mario->flags.arrived = 0;

    PRESS_ALONE(mario, A_BUTTON, pressStart, pressEnd);
    ON_GOOD_PRESS(mario, pressStart, pressEnd, mario_hand_weak_throw)
    if (!mario->flags.arrived)
        return;

    play_sound(SE_HAND_FULL, -1);
    spr = mario->link.handLight;
    sprite_set_anim(spr, HAND_LIGHT_FULL, -1, NULL, 0);
    spr->flags.mode = ANIM_LOOP;
    HERO_START_PATH(mario, 120);
    SET_TIMING_RESULT(mario, TIMING_PENDING);

    self->state = mario_hand_charged;
}

/* The flame has its full size: 120 frames to press A in. */
void mario_hand_charged(struct Actor *self)
{
    struct Actor *mario;
    struct Sprite *node;
    s32 pressEnd;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(mario);
    node = mario->link.handLight;
    sprite_show(node);
    node->x = mario->sprite->x + 20;
    node->y = mario->sprite->y - 14;
    node->depth = mario->sprite->depth - 1;

    if (mario->progress < pressEnd)
        mario->flags.arrived = 0;

    PRESS_ALONE(mario, A_BUTTON, pressStart, pressEnd);
    ON_GOOD_PRESS(mario, pressStart, pressEnd, mario_hand_good_throw)
    if (mario->flags.arrived)
        self->state = mario_hand_weak_throw;
}

void mario_hand_weak_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    play_sound(SE_SHOT_BURST, -1);
    hidden_sprite_release(mario->link.handLight);
    mario->link.handLight = NULL;
    HERO_PLAY_ONCE(mario, HAND_FAIL, SPRITE_MARIO_HAND);
    HERO_START_PATH(mario, 2);

    self->state = mario_hand_weak_hit;
}

void mario_hand_weak_rest(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_START_PATH(mario, 15);
        self->state = mario_hand_weak_end;
    }
}

void mario_hand_weak_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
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

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

void mario_hand_good_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    play_sound(SE_FIRE_BALL, -1);
    hidden_sprite_release(mario->link.handLight);
    mario->link.handLight = NULL;
    HERO_PLAY_ONCE(mario, HAND_THROW, SPRITE_MARIO_HAND);
    HERO_START_PATH(mario, 2);

    self->state = mario_hand_good_hit;
}

void mario_hand_good_rest(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_START_PATH(mario, 18);
        self->state = mario_hand_good_end;
    }
}

void mario_hand_good_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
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

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

void mario_hand_good_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target;

    target = self->target;
    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAND | HIT_SOLO | HIT_STEP(1) | HIT_FIRE | HIT_PIERCES |
                       HIT_POPUP_ON_GROUND);
        self->state = mario_hand_good_rest;
    }
}

void mario_hand_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target;

    target = self->target;
    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAND | HIT_SOLO | HIT_STEP(0) | HIT_FIRE | HIT_PIERCES |
                       HIT_POPUP_ON_GROUND);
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
        self->motionSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 0.4) * 256;
        self->sprite->animSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 0.4) * ANIM_SPEED(1);
    }

    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 1.5) * 256;
        self->sprite->animSpeed = ((u32)rand_below(4, mt19937_next()) * 0.1 + 1.5) * ANIM_SPEED(1);
    }

    play_sound(SE_BRO_RUN, -1);

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_X(target) - 32, AIM_Y(target), 0, -1);
        path_set_speed(luigi, FIXED(3));
    }

    HERO_WALK(luigi);
    self->state = luigi_hand_raise;
}

void luigi_hand_raise(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_THUNDER_SPARK, -1);
        HERO_PLAY_ONCE(luigi, HAND_RAISE, SPRITE_LUIGI_HAND);
        luigi->link.handLight = sprite_create(SPRITE_SPARK, HAND_LIGHT_GROW, 2, 1);
        HERO_START_PATH(luigi, 82);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);

        self->state = luigi_hand_charge;
    }
}

void luigi_hand_charge(struct Actor *self)
{
    struct Actor *luigi;
    struct Sprite *node;
    s32 pressEnd;
    s32 pressStart;
    struct Sprite *rec;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(luigi);
    node = luigi->link.handLight;
    sprite_show(node);
    node->x = luigi->sprite->x + 20;
    node->y = luigi->sprite->y - 14;
    node->depth = luigi->sprite->depth - 1;

    if (luigi->progress < pressEnd)
        luigi->flags.arrived = 0;

    PRESS_ALONE(luigi, B_BUTTON, pressStart, pressEnd);
    ON_GOOD_PRESS(luigi, pressStart, pressEnd, luigi_hand_weak_throw)
    if (!luigi->flags.arrived)
        return;

    play_sound(SE_THUNDER_READY, -1);
    rec = luigi->link.handLight;

    sprite_set_anim(rec, HAND_LIGHT_FULL, -1, NULL, 0);
    rec->flags.mode = ANIM_LOOP;
    HERO_START_PATH(luigi, 120);
    SET_TIMING_RESULT(luigi, TIMING_PENDING);

    self->state = luigi_hand_charged;
}

void luigi_hand_charged(struct Actor *self)
{
    struct Actor *luigi;
    struct Sprite *node;
    s32 pressEnd;
    s32 pressStart;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(luigi);
    node = luigi->link.handLight;
    sprite_show(node);
    node->x = luigi->sprite->x + 20;
    node->y = luigi->sprite->y - 14;
    node->depth = luigi->sprite->depth - 1;

    if (luigi->progress < pressEnd)
        luigi->flags.arrived = 0;

    PRESS_ALONE(luigi, B_BUTTON, pressStart, pressEnd);
    ON_GOOD_PRESS(luigi, pressStart, pressEnd, luigi_hand_good_throw)
    if (luigi->flags.arrived)
        self->state = luigi_hand_weak_throw;
}

void luigi_hand_weak_throw(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    sound_stop_song(SE_THUNDER_SPARK);
    sound_stop_song(SE_THUNDER_READY);
    play_sound(SE_THUNDER_BOLT, -1);
    hidden_sprite_release(luigi->link.handLight);
    luigi->link.handLight = NULL;
    HERO_PLAY_ONCE(luigi, HAND_FAIL, SPRITE_LUIGI_HAND);
    HERO_START_PATH(luigi, 8);

    self->state = luigi_hand_weak_hit;
}

void luigi_hand_weak_rest(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_START_PATH(luigi, 15);
        self->state = luigi_hand_weak_end;
    }
}

void luigi_hand_weak_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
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

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

void luigi_hand_good_throw(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    sound_stop_song(SE_THUNDER_READY);
    play_sound(SE_THUNDER_THROW, -1);
    hidden_sprite_release(luigi->link.handLight);
    luigi->link.handLight = NULL;
    HERO_PLAY_ONCE(luigi, HAND_THROW, SPRITE_LUIGI_HAND);
    HERO_START_PATH(luigi, 1);

    self->state = luigi_hand_good_hit;
}

void luigi_hand_good_rest(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_START_PATH(luigi, 18);
        self->state = luigi_hand_good_end;
    }
}

void luigi_hand_good_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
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

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(4));
    }
}

void luigi_hand_good_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;

    target = self->target;
    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAND | HIT_SOLO | HIT_STEP(1) | HIT_THUNDER | HIT_PIERCES |
                       HIT_POPUP_ON_GROUND);
        self->state = luigi_hand_good_rest;
    }
}

void luigi_hand_weak_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;

    target = self->target;
    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAND | HIT_SOLO | HIT_STEP(0) | HIT_THUNDER | HIT_PIERCES |
                       HIT_POPUP_ON_GROUND);
        self->state = luigi_hand_weak_rest;
    }
}
