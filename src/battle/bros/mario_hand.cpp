/* The solo hand attack of Mario, his Firebrand (gMarioSoloAttacks[2]). The flame charges over his hand
 * (Actor.handLight); a press once it is full makes a strong hit.
 *
 * Luigi's Thunderhand (luigi_hand.cpp) has the same steps. Both hold the full charge for 120 frames at most.
 * What differs, apart from the sounds:
 *                                   Mario        Luigi
 *   button                          A            B
 *   element                         HIT_FIRE     HIT_THUNDER
 *   time to charge                  70           82 frames
 *   from the throw to a weak hit    2            8 frames
 *   from the throw to a good hit    2            1 frame */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/bros/hero_moves.h"
#include "struct/party.h"
#include "battle/bros/solo_hand.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/sound.h"

static void mario_hand_walk(Actor *self);
static void mario_hand_raise(Actor *self);
static void mario_hand_charge(Actor *self);
static void mario_hand_charged(Actor *self);
static void mario_hand_weak_throw(Actor *self);
static void mario_hand_weak_hit(Actor *self);

static void mario_hand_weak_rest(Actor *self);
static void mario_hand_weak_end(Actor *self);
static void mario_hand_weak_return(Actor *self);
static void mario_hand_good_throw(Actor *self);
static void mario_hand_good_hit(Actor *self);
static void mario_hand_good_rest(Actor *self);
static void mario_hand_good_end(Actor *self);
static void mario_hand_good_return(Actor *self);

bool mario_hand_start(Actor *self)
{
    BroStats *stats = hero_stats(self);

    self->part->damageScale = stats->jumpScale;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    luigi->target = target;

    mario->target = target;
    mario->attack = luigi->attack = self->attack;
    target->savedState = NULL;
    luigi->savedState = NULL;
    mario->savedState = NULL;

    target->motionSpeed = Q8(1.0);
    luigi->motionSpeed = Q8(1.0);
    mario->motionSpeed = Q8(1.0);
    self->state = mario_hand_walk;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

/* The weight changes the speed at random here: 0.4 to 0.7 times the normal one when Mario is heavy, 1.5 to
 * 1.8 times when he is light. */
static void mario_hand_walk(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = (rand_below(4, mt19937_next()) * 0.1 + 0.4) * 256;
        self->sprite->animSpeed = (rand_below(4, mt19937_next()) * 0.1 + 0.4) * 16;
    }

    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = (rand_below(4, mt19937_next()) * 0.1 + 1.5) * 256;
        self->sprite->animSpeed = (rand_below(4, mt19937_next()) * 0.1 + 1.5) * 16;
    }

    play_sound(SE_BRO_RUN, -1);
    HERO_GO_TO(mario, target->aim_x() - 32, target->aim_y(), 0, Q8(3.0));
    HERO_WALK(mario);
    self->state = mario_hand_raise;
}

static void mario_hand_raise(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FIRE_CHARGE, -1);
        HERO_PLAY(mario, HAND_RAISE, SPRITE_MARIO_HAND, ANIM_HOLD_LAST);
        mario->handLight = sprite_create(SPRITE_FLAME, HAND_LIGHT_GROW, 2, 1);
        mario->path_start(70);
        mario->timing &= 0xFFF;
        self->state = mario_hand_charge;
    }
}

/* The first 70 frames: a press is too early and hits weakly. */
static void mario_hand_charge(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    s32 pressEnd = PATH_END;
    s32 pressStart = 0;

    /* the glow sits on the hand, in front of Mario */
    path_advance_flagged(mario);
    Sprite *node = mario->handLight;
    sprite_show(node);
    node->x = mario->sprite->x + 20;
    node->y = mario->sprite->y - 14;
    node->depth = mario->sprite->depth - 1;

    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_in_window(pressStart, pressEnd) && (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON))
        {
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_HIT << 12;
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= A_BUTTON;
                mario->timing &= 0xFFF;
                mario->timing |= TIMING_MISSED << 12;
            }
            else if (mario->progress <= pressEnd &&
                     ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                      (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON))))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                }
            }
        }
    }

    /* a press while charging throws a weak spark */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = mario_hand_weak_throw;
        self->state(self);
        return;
    }

    if (!mario->arrived)
        return;

    /* the hand is full: a sound, and the light stays on full */
    play_sound(SE_FIRE_READY, -1);
    Sprite *spr = mario->handLight;
    sprite_set_anim(spr, HAND_LIGHT_FULL, -1, NULL, 0);
    spr->endMode = ANIM_LOOP;

    /* the charged hand waits 120 frames for the press */
    mario->path_start(120);
    mario->timing &= 0xFFF;
    self->state = mario_hand_charged;
}

/* The flame has its full size: 120 frames to press A in. */
static void mario_hand_charged(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    s32 pressEnd = PATH_END;
    s32 pressStart = 0;

    path_advance_flagged(mario);
    Sprite *node = mario->handLight;
    sprite_show(node);
    node->x = mario->sprite->x + 20;
    node->y = mario->sprite->y - 14;
    node->depth = mario->sprite->depth - 1;

    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_in_window(pressStart, pressEnd) && (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON))
        {
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_HIT << 12;
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= A_BUTTON;
                mario->timing &= 0xFFF;
                mario->timing |= TIMING_MISSED << 12;
            }
            else if (mario->progress <= pressEnd &&
                     ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                      (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON))))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                }
            }
        }
    }

    /* a press in time: the good throw */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = mario_hand_good_throw;
        self->state(self);
        return;
    }

    /* the wait ends without a press: the weak throw */
    if (mario->arrived)
        self->state = mario_hand_weak_throw;
}

static void mario_hand_weak_throw(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    play_sound(SE_SHOT_BURST, -1);
    hidden_sprite_release(mario->handLight);
    mario->handLight = NULL;
    HERO_PLAY(mario, HAND_FAIL, SPRITE_MARIO_HAND, ANIM_HOLD_LAST);
    mario->path_start(2);
    self->state = mario_hand_weak_hit;
}

static void mario_hand_weak_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_SOLO | HIT_GRADE(SOLO_WEAK) | HIT_FIRE | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        mario->pos.count++;
        self->state = mario_hand_weak_rest;
    }
}

static void mario_hand_weak_rest(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        mario->path_start(15);
        self->state = mario_hand_weak_end;
    }
}

static void mario_hand_weak_end(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_STAND_STILL(mario);
        mario->path_start(2);
        self->state = mario_hand_weak_return;
    }
}

static void mario_hand_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void mario_hand_good_throw(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    play_sound(SE_FIRE_BALL, -1);
    hidden_sprite_release(mario->handLight);
    mario->handLight = NULL;
    HERO_PLAY(mario, HAND_THROW, SPRITE_MARIO_HAND, ANIM_HOLD_LAST);
    mario->path_start(2);
    self->state = mario_hand_good_hit;
}

static void mario_hand_good_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_SOLO | HIT_GRADE(SOLO_GOOD) | HIT_FIRE | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        mario->pos.count++;
        self->state = mario_hand_good_rest;
    }
}

static void mario_hand_good_rest(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        mario->path_start(18);
        self->state = mario_hand_good_end;
    }
}

static void mario_hand_good_end(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_STAND_STILL(mario);
        mario->path_start(2);
        self->state = mario_hand_good_return;
    }
}

static void mario_hand_good_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}
