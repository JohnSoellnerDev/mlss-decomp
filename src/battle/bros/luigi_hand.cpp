/* The solo hand attack of Luigi, his Thunderhand (gLuigiSoloAttacks[2]). The spark charges over his hand
 * (Actor.handLight); a press once it is full makes a strong hit. It takes 12 frames longer to charge than
 * Mario's flame; mario_hand.cpp has the list. */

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

static void luigi_hand_walk(Actor *self);
static void luigi_hand_raise(Actor *self);
static void luigi_hand_charge(Actor *self);
static void luigi_hand_charged(Actor *self);
static void luigi_hand_weak_throw(Actor *self);
static void luigi_hand_weak_hit(Actor *self);

static void luigi_hand_weak_rest(Actor *self);
static void luigi_hand_weak_end(Actor *self);
static void luigi_hand_weak_return(Actor *self);
static void luigi_hand_good_throw(Actor *self);
static void luigi_hand_good_hit(Actor *self);
static void luigi_hand_good_rest(Actor *self);
static void luigi_hand_good_end(Actor *self);
static void luigi_hand_good_return(Actor *self);

bool luigi_hand_start(Actor *self)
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
    self->state = luigi_hand_walk;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

static void luigi_hand_walk(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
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
    HERO_GO_TO(luigi, target->aim_x() - 32, target->aim_y(), 0, Q8(3.0));
    HERO_WALK(luigi);
    self->state = luigi_hand_raise;
}

static void luigi_hand_raise(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_THUNDER_SPARK, -1);
        HERO_PLAY(luigi, HAND_RAISE, SPRITE_LUIGI_HAND, ANIM_HOLD_LAST);
        luigi->handLight = sprite_create(SPRITE_SPARK, HAND_LIGHT_GROW, 2, 1);
        luigi->path_start(82);
        luigi->timing &= 0xFFF;
        self->state = luigi_hand_charge;
    }
}

/* Luigi charges his hand with lightning. A press of B while it charges throws a weak spark; full, it
 * waits. */
static void luigi_hand_charge(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 pressEnd = PATH_END;
    s32 pressStart = 0;

    /* the glow sits on the hand, in front of Luigi */
    path_advance_flagged(luigi);
    Sprite *node = luigi->handLight;
    sprite_show(node);
    node->x = luigi->sprite->x + 20;
    node->y = luigi->sprite->y - 14;
    node->depth = luigi->sprite->depth - 1;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_in_window(pressStart, pressEnd) && (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON))
        {
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_HIT << 12;
        }

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (luigi->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;
                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_MISSED << 12;
            }
            else if (luigi->progress <= pressEnd &&
                     ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                      (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON))))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                }
            }
        }
    }

    /* a press while charging throws a weak spark */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = luigi_hand_weak_throw;
        self->state(self);
        return;
    }

    if (!luigi->arrived)
        return;

    /* the hand is full: a sound, and the light stays on full */
    play_sound(SE_THUNDER_READY, -1);
    Sprite *rec = luigi->handLight;
    sprite_set_anim(rec, HAND_LIGHT_FULL, -1, NULL, 0);
    rec->endMode = ANIM_LOOP;

    /* the charged hand waits 120 frames for the press */
    luigi->path_start(120);
    luigi->timing &= 0xFFF;
    self->state = luigi_hand_charged;
}

/* The hand is fully charged: a press of B in time throws hard; without one, the wait ends in a weak throw. */
static void luigi_hand_charged(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 pressEnd = PATH_END;
    s32 pressStart = 0;

    path_advance_flagged(luigi);
    Sprite *node = luigi->handLight;
    sprite_show(node);
    node->x = luigi->sprite->x + 20;
    node->y = luigi->sprite->y - 14;
    node->depth = luigi->sprite->depth - 1;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_in_window(pressStart, pressEnd) && (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON))
        {
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_HIT << 12;
        }

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (luigi->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;
                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_MISSED << 12;
            }
            else if (luigi->progress <= pressEnd &&
                     ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                      (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON))))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                }
            }
        }
    }

    /* a press in time: the good throw */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = luigi_hand_good_throw;
        self->state(self);
        return;
    }

    /* the wait ends without a press: the weak throw */
    if (luigi->arrived)
        self->state = luigi_hand_weak_throw;
}

static void luigi_hand_weak_throw(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    sound_stop_song(SE_THUNDER_SPARK);
    sound_stop_song(SE_THUNDER_READY);
    play_sound(SE_THUNDER_BOLT, -1);

    hidden_sprite_release(luigi->handLight);
    luigi->handLight = NULL;
    HERO_PLAY(luigi, HAND_FAIL, SPRITE_LUIGI_HAND, ANIM_HOLD_LAST);
    luigi->path_start(8);
    self->state = luigi_hand_weak_hit;
}

static void luigi_hand_weak_hit(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_SOLO | HIT_GRADE(SOLO_WEAK) | HIT_THUNDER | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        luigi->pos.count++;
        self->state = luigi_hand_weak_rest;
    }
}

static void luigi_hand_weak_rest(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(15);
        self->state = luigi_hand_weak_end;
    }
}

static void luigi_hand_weak_end(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_STAND_STILL(luigi);
        luigi->path_start(2);
        self->state = luigi_hand_weak_return;
    }
}

static void luigi_hand_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void luigi_hand_good_throw(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    sound_stop_song(SE_THUNDER_READY);
    play_sound(SE_THUNDER_THROW, -1);
    hidden_sprite_release(luigi->handLight);
    luigi->handLight = NULL;
    HERO_PLAY(luigi, HAND_THROW, SPRITE_LUIGI_HAND, ANIM_HOLD_LAST);
    luigi->path_start(1);
    self->state = luigi_hand_good_hit;
}

static void luigi_hand_good_hit(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAND | HIT_SOLO | HIT_GRADE(SOLO_GOOD) | HIT_THUNDER | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        luigi->pos.count++;
        self->state = luigi_hand_good_rest;
    }
}

static void luigi_hand_good_rest(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(18);
        self->state = luigi_hand_good_end;
    }
}

static void luigi_hand_good_end(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_STAND_STILL(luigi);
        luigi->path_start(2);
        self->state = luigi_hand_good_return;
    }
}

static void luigi_hand_good_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}
