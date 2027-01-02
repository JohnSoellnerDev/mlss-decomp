/* Attacks of the Eeker: it lobs drops at the hero, or lunges at it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/eeker.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum EekerWork
{
    EEKER_STEP, /* in the first frame: the argument for count */
    EEKER_SPEED,
    EEKER_ANIM_SPEED,
    EEKER_COUNT /* of drops or threats */
};

/* The Eeker is a flask with two torches. For the lob it holds them under itself until its liquid is hot. */
enum EekerAction
{
    EEKER_IS_HIT = 1,
    EEKER_SETS_OFF = 2,
    EEKER_WALKS = 3,
    EEKER_LOWERS_TORCHES = 4,
    EEKER_HEATS_UP = 5,
    EEKER_HEATS_UP_MORE = 6,
    EEKER_STEPS_BACK = 7,
    EEKER_CROUCHES = 8, /* before it spits */
    EEKER_SPITS = 9,
    EEKER_THREATENS_AGAIN = 10,
    EEKER_LUNGES = 11,

    EEKER_WALKS_HOME = 12,
    EEKER_LUNGE_WALKS = 13,
    EEKER_SWINGS_TORCHES = 14,
    EEKER_LUNGE_WALKS_HOME = 15,
    EEKER_WAITS_HOT = 16, /* between two drops */
    EEKER_COOLS_DOWN = 17 /* and raises its torches again */
};

enum EekerSprite
{
    SPRITE_EEKER_DROP = 0x40A4,
    SPRITE_EEKER_FLAMES = 0x40A5 /* under it while it heats up */
};

enum EekerEffect
{
    EFFECT_EEKER_SPITS = 0x112B,
    EFFECT_EEKER_DROP_BURSTS = 0x113D
};

/* work[EEKER_STEP] while it charges: which step it is, and how often it was hit in it */
#define EEKER_STEP_MASK 0xF0

#define EEKER_HITS_MASK 0x0F
#define EEKER_CHARGE    0x00
#define EEKER_CHARGE_ON 0x10

static void eeker_lob_charge_on(Actor *obj);
static void eeker_lob_step_back(Actor *obj);
static void eeker_lob_start(Actor *obj);
static void eeker_drop_fly(Actor *obj);

static void eeker_lob_arrive(Actor *obj);
static void eeker_lob_ready(Actor *obj);
static void eeker_lob_aim(Actor *obj);
static void eeker_lob_throw(Actor *obj);
static void eeker_lob_next(Actor *obj);
static void eeker_lob_wait_next(Actor *obj);
static void eeker_lob_done(Actor *obj);
static void eeker_lob_wait_drops(Actor *obj);

static void eeker_lunge_start(Actor *obj);
static s32 eeker_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static s32 eeker_drop_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void eeker_lunge_arrive(Actor *obj);
static void eeker_lunge_threaten(Actor *obj);
static void eeker_lunge_threaten_on(Actor *obj);
static void eeker_lunge_strike(Actor *obj);
static void eeker_lunge_hit(Actor *obj);
static void eeker_lunge_end(Actor *obj);

static void eeker_lob_approach(Actor *obj)
{
    if (!obj->sprite->animDone)
        return;

    sprite_set_action(obj, EEKER_WALKS, SAME_SPRITE, 0);
    obj->targetX = obj->target->part->homeX + 24 * ONE_PIXEL;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->baseZ;
    obj->arrived = 1;
    obj->motionSpeed = Q8(2.0);
    obj->motionStart = 0;
    start_motion(obj);

    obj->state = eeker_lob_arrive;
    play_sound(SE_ENEMY_RUN, -1);
}

/* ==========================================================================
 * Eeker's flames and the lob charge
 * ========================================================================== */

/* The flames around it. */
static void eeker_add_flames(Actor *obj)
{
    Actor *child = actor_spawn(obj->part, SPRITE_EEKER_FLAMES, obj->baseX / ONE_PIXEL,
                               obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);

    obj->child = child;
    child->noShadow = 1;
    child->attached = 1;
}

static void eeker_lob_charge(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        play_sound(SE_SPIN, -1);
        obj->work[EEKER_STEP] = EEKER_CHARGE;
        sprite_set_action(obj, EEKER_HEATS_UP, SAME_SPRITE, 0);

        eeker_add_flames(obj);
        obj->sprite->animSpeed = obj->work[EEKER_ANIM_SPEED];
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = eeker_hit_by_hammer;
        obj->state = eeker_lob_charge_on;
    }
}

static void eeker_lob_charge_on(Actor *obj)
{
    if (obj->work[EEKER_STEP] == EEKER_CHARGE + 1)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = eeker_hit_by_hammer;
        obj->work[EEKER_STEP]++;
    }

    if (obj->sprite->animDone)
    {
        actor_release(obj->child);
        obj->work[EEKER_STEP] |= EEKER_CHARGE_ON;
        sprite_set_action(obj, EEKER_HEATS_UP_MORE, SAME_SPRITE, 0);
        eeker_add_flames(obj);
        obj->state = eeker_lob_step_back;
    }
}

/* Eeker steps back after its lob charge: it gets flames around it and moves to a spot to the side of the
 * hero. */
static void eeker_lob_step_back(Actor *obj)
{
    /* the charge is over: Eeker can now be hit by a hammer */
    if (obj->work[EEKER_STEP] == EEKER_CHARGE_ON + 1)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = eeker_hit_by_hammer;
        obj->work[EEKER_STEP]++;
    }

    /* the step back begins when its animation is done */
    if (obj->sprite->animDone)
    {
        actor_release(obj->child);
        contact_list_remove(obj);
        sprite_set_action(obj, EEKER_STEPS_BACK, SAME_SPRITE, 0);
        obj->sprite->animSpeed = 16;
        eeker_add_flames(obj);

        /* the target is a spot 48 pixels to the side of the hero */
        obj->targetX = obj->target->part->homeX + 48 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(2.0);
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = eeker_lob_ready;
    }
}

/* The arguments: how many drops (0: 3) and the speed of the charging animation. */
bool eeker_lob(Actor *obj)
{
    if (obj->work[EEKER_STEP] == 0)
    {
        obj->work[EEKER_STEP] = 3;
        obj->work[EEKER_SPEED] = 32;
    }

    obj->work[EEKER_ANIM_SPEED] = obj->work[EEKER_SPEED];
    obj->work[EEKER_COUNT] = obj->work[EEKER_STEP];
    obj->state = eeker_lob_start;
    return true;
}

static void eeker_lob_start(Actor *obj)
{
    sprite_set_action(obj, EEKER_SETS_OFF, SAME_SPRITE, 0);
    obj->sprite->animSpeed = 16;
    obj->state = eeker_lob_approach;
}

/* Eeker spawns a drop, which flies on an arc toward the hero. */
static void eeker_spawn_drop(Actor *obj)
{
    Actor *child =
        actor_spawn(obj->part, SPRITE_EEKER_DROP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                    obj->baseZ / ONE_PIXEL + 32, obj->sprite->flipX, 1);

    /* walks to the end of the child list (the result is unused) */
    for (Actor *walk = obj->child; walk != NULL; walk = walk->child)
    {
    }

    /* the drop hurts like Eeker */
    child->shadow = 1;
    child->hitOnce = obj->hitOnce;
    child->skipHurt = obj->skipHurt;
    child->onEnd = actor_end_attack;
    child->attack = obj->attack;
    child->target = obj->target;

    /* the drop can be hit by a hammer */
    contact_list_add_enemy(child);
    child->handlers[CONTACT_HAMMER] = eeker_drop_hit_by_hammer;
    child->drawGroup = obj->drawGroup;
    child->targetX = obj->target->part->homeX;
    child->dx = child->baseX / ONE_PIXEL;
    child->dh = child->baseZ / ONE_PIXEL;

    /* the arc: its curve and number of frames depend on the distance */
    s32 offsetX = child->dx * ONE_PIXEL - child->targetX;
    s32 frames = offsetX / 0x200;
    s32 curve = 48 * ONE_PIXEL / ((frames / 2) * (frames / 2));
    if (curve == 1)
        curve = 2;

    /* the arc is stored for the flight */
    child->work[ARC_CURVE] = -curve;
    child->work[ARC_FRAMES] = frames;
    child->work[ARC_DX] = -offsetX;
    child->timer = 0;
    child->state = eeker_drop_fly;
}

/* ==========================================================================
 * Hits on Eeker: it takes up its step again
 * ========================================================================== */

/* After a hit it takes up the step it was in again; the second hit in the same step sends it home. */
static void eeker_hit_wait(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        switch (obj->work[EEKER_STEP] & EEKER_STEP_MASK)
        {
        case EEKER_CHARGE:
            /* no hit yet in this step: it heats up and charges the lob */
            if ((obj->work[EEKER_STEP] & EEKER_HITS_MASK) == 0)
            {
                sprite_set_action(obj, EEKER_HEATS_UP, SAME_SPRITE, 0);
                obj->work[EEKER_STEP]++;
                obj->state = eeker_lob_charge_on;
            }
            else
            {
                sprite_set_action(obj, EEKER_WALKS_HOME, SAME_SPRITE, 0);
                obj->state = enemy_go_home_when_there;
            }

            break;

        case EEKER_CHARGE_ON:
            /* no hit yet in this step: it heats up more and steps back for the lob */
            if ((obj->work[EEKER_STEP] & EEKER_HITS_MASK) == 0)
            {
                sprite_set_action(obj, EEKER_HEATS_UP_MORE, SAME_SPRITE, 0);
                obj->work[EEKER_STEP]++;
                obj->state = eeker_lob_step_back;
            }
            else
            {
                sprite_set_action(obj, EEKER_WALKS_HOME, SAME_SPRITE, 0);
                obj->state = enemy_go_home_when_there;
            }

            break;

        /* any other step: it walks home */
        default:
            sprite_set_action(obj, EEKER_WALKS_HOME, SAME_SPRITE, 0);
            obj->sprite->animSpeed = 16;
            obj->state = enemy_go_home_when_there;
            break;
        }
    }
}

static void eeker_drop_fly(Actor *obj)
{
    obj->pos.x = obj->work[ARC_DX] * obj->timer / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    s32 fromPeak = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = (fromPeak * fromPeak) * obj->work[ARC_CURVE] + 48 * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    if (obj->pos.z <= 8 * ONE_PIXEL)
    {
        effect_spawn_at(EFFECT_EEKER_DROP_BURSTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        actor_release(obj);
    }
}

static void eeker_lunge_approach(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, EEKER_LUNGE_WALKS, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX + 48 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(1.5);
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = eeker_lunge_arrive;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

/* The argument says how often it threatens before it strikes (0: twice). */
bool eeker_lunge(Actor *obj)
{
    if (obj->work[EEKER_STEP] == 0)
        obj->work[EEKER_STEP] = 2;

    obj->work[EEKER_COUNT] = obj->work[EEKER_STEP];
    obj->state = eeker_lunge_start;
    return true;
}

/* ==========================================================================
 * The lob: arriving, aiming and throwing drops
 * ========================================================================== */

static void eeker_lob_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, EEKER_LOWERS_TORCHES, SAME_SPRITE, 0);
        obj->state = eeker_lob_charge;
        sound_stop_song(SE_ENEMY_RUN);
    }
}

static void eeker_lob_ready(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        actor_release(obj->child);
        obj->timer = 3;
        obj->state = eeker_lob_aim;
    }
}

static void eeker_lob_aim(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, EEKER_CROUCHES, SAME_SPRITE, 0);
        obj->timer = obj->work[EEKER_COUNT];
        obj->state = eeker_lob_throw;
    }
}

static void eeker_lob_throw(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, EEKER_SPITS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_EEKER_SPITS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        eeker_spawn_drop(obj);
        play_sound(SE_FIRE_BALL, -1);
        obj->state = eeker_lob_next;
    }
}

static void eeker_lob_next(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (--obj->timer > 0)
        {
            sprite_set_action(obj, EEKER_WAITS_HOT, SAME_SPRITE, 0);
            obj->work[EEKER_STEP] = 4; /* how often it plays EEKER_WAITS_HOT */
            obj->state = eeker_lob_wait_next;
        }
        else
        {
            sprite_set_action(obj, EEKER_COOLS_DOWN, SAME_SPRITE, 0);
            obj->state = eeker_lob_done;
        }
    }
}

static void eeker_lob_wait_next(Actor *obj)
{
    if (obj->sprite->animDone && --obj->work[EEKER_STEP] <= 0)
    {
        sprite_set_action(obj, EEKER_CROUCHES, SAME_SPRITE, 0);
        obj->state = eeker_lob_throw;
    }
}

static void eeker_lob_done(Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = eeker_lob_wait_drops;
}

static void eeker_lob_wait_drops(Actor *obj)
{
    u8 childCount = 0;

    for (Actor *child = obj->child; child != NULL; child = child->child)
        childCount++;

    if (childCount == 0)
    {
        sprite_set_action(obj, EEKER_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void eeker_lunge_start(Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, EEKER_SETS_OFF, SAME_SPRITE, 0);
        obj->state = eeker_lunge_approach;
    }
}

static s32 eeker_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 result = enemy_hit_by_hammer(obj, partner, face);

    if (result != 0)
        return result;
    if (obj->child != NULL)
        actor_release(obj->child);

    sprite_set_action(obj, EEKER_IS_HIT, SAME_SPRITE, 0);
    obj->timer = 8;
    obj->state = eeker_hit_wait;
    return CONTACT_PARRIED;
}

/* A hammer breaks the shot. Returns what hammer_contact_check does. */
static s32 eeker_drop_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    effect_spawn_at(EFFECT_EEKER_DROP_BURSTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);
    return CONTACT_PARRIED;
}

/* ==========================================================================
 * The lunge: arriving, threatening and striking
 * ========================================================================== */

static void eeker_lunge_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, EEKER_SWINGS_TORCHES, SAME_SPRITE, 0);
        obj->timer = obj->work[EEKER_COUNT];
        obj->state = eeker_lunge_threaten;
        sound_stop_song(SE_ENEMY_RUN);
        play_sound(SE_SWING, -1);
    }
}

static void eeker_lunge_threaten(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (--obj->timer > 0)
        {
            play_sound(SE_SWING, -1);
        }
        else
        {
            sprite_set_action(obj, EEKER_THREATENS_AGAIN, SAME_SPRITE, 0);
            obj->timer = obj->work[EEKER_COUNT] - 1;
            obj->state = eeker_lunge_threaten_on;
            play_sound(SE_APPARITION, -1);
        }
    }
}

static void eeker_lunge_threaten_on(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (--obj->timer > 0)
        {
            play_sound(SE_APPARITION, -1);
        }
        else
        {
            sprite_set_action(obj, EEKER_LUNGES, SAME_SPRITE, 0);
            contact_list_add_enemy(obj);
            obj->state = eeker_lunge_strike;
        }
    }
}

static void eeker_lunge_strike(Actor *obj)
{
    obj->targetX = obj->target->part->homeX + 8 * ONE_PIXEL;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->baseZ;
    obj->arrived = 1;
    obj->motionSpeed = Q8(2.0);
    obj->motionStart = 0;
    start_motion(obj);
    obj->state = eeker_lunge_hit;
}

static void eeker_lunge_hit(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 20;
        obj->state = eeker_lunge_end;
    }
}

static void eeker_lunge_end(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        contact_list_remove(obj);
        sprite_set_action(obj, EEKER_LUNGE_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}
