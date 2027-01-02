/* Attacks of the Ice Snifit: a block of ice that slides at the hero, or a volley of shots. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/ice_snifit.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum BurstWork
{
    BURST_SHOTS,
    BURST_PAUSE /* frames between them */
};

/* the ice an Ice Snifit throws */
enum IceTossWork
{
    ICE_TOSS_SPIN /* per frame; also picks the speed it slides at */
};

enum IceSnifitAction
{
    ICE_SNIFIT_STRAIGHTENS_UP = 2,
    ICE_SNIFIT_DRAWS_BREATH = 3,
    ICE_SNIFIT_SPITS_BLOCK = 4,
    ICE_SNIFIT_RUNS_TO_HERO = 5,
    ICE_SNIFIT_TAKES_AIM = 6,
    ICE_SNIFIT_LOADS = 7,
    ICE_SNIFIT_SHOOTS = 8,
    ICE_SNIFIT_RUNS_HOME = 9
};

/* Of SPRITE_ICE_BLOCK; it tumbles through the air with action 0 */
#define ICE_BLOCK_SPIKES 1 /* a row of spikes that runs along the ground */

enum IceSnifitSprite
{
    SPRITE_ICE_BLOCK = 0x4106,
    SPRITE_ICE_SHOT = 0x4107
};

enum IceSnifitEffect
{
    EFFECT_ICE_SNIFIT_SPITS_BLOCK = 0x1092, /* dust at the muzzle */
    EFFECT_ICE_BLOCK_LANDS = 0x10A5,
    EFFECT_ICE_BLOCK_SMASHED = 0x10AD,
    EFFECT_ICE_SNIFIT_SHOOTS = 0x10B5, /* dust at the muzzle */
    EFFECT_ICE_SHOT_BURSTS = 0x10BE,
    EFFECT_ICE_SHOT_STOMPED = 0x10C6
};

static void ice_block_fly(Actor *obj);
static void ice_snifit_shoot_next(Actor *obj);
static void ice_snifit_toss_start(Actor *obj);
static void ice_snifit_toss_raise(Actor *obj);
static void ice_snifit_toss_end(Actor *obj);
static void ice_block_slide(Actor *obj);
static s32 ice_block_hit_by_hammer(Actor *obj, Actor *other, s32 face);
static void ice_block_remove(Actor *obj);

static void ice_snifit_shoot_arrive(Actor *obj);
static void ice_snifit_shoot_charge(Actor *obj);
static void ice_shot_fly(Actor *obj);
static s32 ice_shot_touch(Actor *obj, Actor *partner, s32 face);
static void ice_shot_burst(Actor *obj);
static s32 ice_shot_hit_by_jump(Actor *obj, Actor *partner, s32 face);
static void ice_shot_fall(Actor *obj);

/* The Snifit spits a block of ice, which flies in an arc to a point in front of the hero. */
static void ice_snifit_toss_throw(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ICE_SNIFIT_SPITS_BLOCK, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_ICE_SNIFIT_SPITS_BLOCK, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        Actor *child =
            actor_spawn(obj->part, SPRITE_ICE_BLOCK, obj->baseX / ONE_PIXEL - 18, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL + 16, obj->sprite->flipX, 1);
        obj->child = child;

        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;

        /* the hammer breaks it */
        contact_list_add_enemy(child);
        child->handlers[CONTACT_HAMMER] = ice_block_hit_by_hammer;
        child->drawGroup = obj->drawGroup;
        child->timer = 0;

        child->targetX = obj->target->part->homeX + 54 * ONE_PIXEL;
        child->targetY = obj->target->part->homeY;
        child->targetZ = child->baseZ;
        child->dx = child->baseX / ONE_PIXEL;
        child->dy = child->baseY / ONE_PIXEL;
        child->dh = child->baseZ / ONE_PIXEL;

        /* the arc: 2 pixels a frame, 48 pixels high */
        s32 distX = child->targetX - child->dx * ONE_PIXEL;
        s32 distY = child->targetY - child->dy * ONE_PIXEL;
        s32 frames = gSqrt(distX * distX + distY * distY) / 0x200;
        s32 curve = 48 * ONE_PIXEL / ((frames / 2) * (frames / 2));
        if (curve == 1)
            curve = 2;

        child->work[ARC_CURVE] = -curve;
        child->work[ARC_FRAMES] = frames;
        child->work[ARC_DX] = distX;
        child->work[ARC_DY] = distY;

        child->timer = 0;
        child->state = ice_block_fly;
        child->targetZ = obj->work[ICE_TOSS_SPIN];
        play_sound(SE_SPLASH, -1);
        obj->state = ice_snifit_toss_end;
    }
}

/* targetZ is its spin, targetX becomes the speed of the slide. */
static void ice_block_fly(Actor *obj)
{
    obj->sprite->rotation += obj->targetZ;
    s32 fromMiddle;
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 48 * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    /* the block reaches the ground: it lands and its spikes show */
    if (obj->pos.z / ONE_PIXEL <= 8)
    {
        obj->pos.z = 8;
        obj->pos.y = obj->target->part->homeY + 2;
        effect_spawn_at(EFFECT_ICE_BLOCK_LANDS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        sprite_set_action(obj, ICE_BLOCK_SPIKES, SAME_SPRITE, 0);
        obj->noShadow = 1;

        /* the spin decides how fast the block slides on */
        switch (obj->targetZ)
        {
        case 0:
            obj->targetX = 0x99;
            break;
        case 1:
            obj->targetX = 0x180;
            break;
        default:
            obj->targetX = 3 * ONE_PIXEL;
            break;
        }

        obj->state = ice_block_slide;
        play_sound(SE_GLASS_CHIME, -1);
    }
}

static void ice_snifit_shoot_approach(Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, ICE_SNIFIT_RUNS_TO_HERO, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX + 56 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(2.0);
        obj->motionStart = 0;
        start_motion(obj);

        obj->timer = obj->work[BURST_SHOTS];
        play_sound(SE_ENEMY_RUN, -1);
        obj->state = ice_snifit_shoot_arrive;
    }
}

/* The ice Snifit shoots an ice shot once its animation is done, and the shot then flies on its own. */
static void ice_snifit_shoot_fire(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        Actor *tail;

        sprite_set_action(obj, ICE_SNIFIT_SHOOTS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_ICE_SNIFIT_SHOOTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        Actor *spawned =
            actor_spawn(obj->part, SPRITE_ICE_SHOT, obj->baseX / ONE_PIXEL - 18, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL + 4, obj->sprite->flipX, 1);

        /* the walk always ends at NULL: a bug of the original, the store goes to address 0x30 */
        for (tail = obj->child; tail != NULL; tail = tail->child)
        {
        }

        /* the shot is added at the end of the chain */
        tail->child = spawned;
        spawned->shadow = 1;
        spawned->hitOnce = obj->hitOnce;
        spawned->skipHurt = obj->skipHurt;
        spawned->onEnd = actor_end_attack;
        spawned->attack = obj->attack;
        spawned->target = obj->target;

        /* the ice shot hurts on touch and on a jump */
        contact_list_add_enemy(spawned);
        spawned->handlers[CONTACT_BODY] = ice_shot_touch;
        spawned->handlers[CONTACT_JUMP] = ice_shot_hit_by_jump;
        spawned->drawGroup = obj->drawGroup;
        spawned->state = ice_shot_fly;

        /* the pause before the next burst */
        obj->dx = obj->work[BURST_PAUSE];
        play_sound(SE_ENEMY_SHOOT, -1);
        obj->state = ice_snifit_shoot_next;
    }
}

/* u.dx counts the frames until the next shot, timer the shots. */
static void ice_snifit_shoot_next(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->timer == 0)
        {
            sprite_set_action(obj, ICE_SNIFIT_RUNS_HOME, SAME_SPRITE, 0);
            obj->state = enemy_go_home_when_there;
            return;
        }

        sprite_set_action(obj, ICE_SNIFIT_TAKES_AIM, SAME_SPRITE, 0);
    }

    if (--obj->dx > 0)
        return;

    if (--obj->timer > 0)
    {
        sprite_set_action(obj, ICE_SNIFIT_LOADS, SAME_SPRITE, 0);
        obj->state = ice_snifit_shoot_fire;
    }
    else
    {
        sprite_set_action(obj, ICE_SNIFIT_RUNS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

bool ice_snifit_toss(Actor *obj)
{
    obj->state = ice_snifit_toss_start;
    return true;
}

static void ice_snifit_toss_start(Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, ICE_SNIFIT_STRAIGHTENS_UP, SAME_SPRITE, 0);
        obj->state = ice_snifit_toss_raise;
    }
}

static void ice_snifit_toss_raise(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ICE_SNIFIT_DRAWS_BREATH, SAME_SPRITE, 0);
        obj->state = ice_snifit_toss_throw;
    }
}

/* The arguments: how many shots (0: 2) and the frames between them. */
bool ice_snifit_shoot(Actor *obj)
{
    if (obj->work[BURST_SHOTS] == 0)
    {
        obj->work[BURST_SHOTS] = 2;
        obj->work[BURST_PAUSE] = 1;
    }

    obj->state = ice_snifit_shoot_approach;
    return true;
}

static void ice_snifit_toss_end(Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = enemy_go_home_when_there;
}

static void ice_block_slide(Actor *obj)
{
    obj->pos.x -= obj->targetX;
    if (obj->pos.x / ONE_PIXEL < -32)
        actor_release(obj);
}

static s32 ice_block_hit_by_hammer(Actor *obj, Actor *other, s32 face)
{
    if (other != other->part->body.child)
        return CONTACT_HITS;

    effect_spawn_at(EFFECT_ICE_BLOCK_SMASHED, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    obj->state = ice_block_remove;
    return CONTACT_PARRIED;
}

static void ice_block_remove(Actor *obj)
{
    actor_release(obj);
}

static void ice_snifit_shoot_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, ICE_SNIFIT_TAKES_AIM, SAME_SPRITE, 0);
        obj->dx = obj->work[BURST_SHOTS];
        obj->state = ice_snifit_shoot_charge;
    }
}

static void ice_snifit_shoot_charge(Actor *obj)
{
    if (obj->sprite->animDone && --obj->dx <= 0)
    {
        sprite_set_action(obj, ICE_SNIFIT_LOADS, SAME_SPRITE, 0);
        obj->state = ice_snifit_shoot_fire;
    }
}

static void ice_shot_fly(Actor *obj)
{
    obj->pos.x -= Q8(1.2);
    if (obj->pos.x / ONE_PIXEL <= -32)
        actor_release(obj);
}

static s32 ice_shot_touch(Actor *obj, Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = ice_shot_burst;
    return 0;
}

static void ice_shot_burst(Actor *obj)
{
    effect_spawn_at(EFFECT_ICE_SHOT_BURSTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);
}

static s32 ice_shot_hit_by_jump(Actor *obj, Actor *partner, s32 face)
{
    u32 result = jump_contact_check(obj, partner, face);

    if (result != CONTACT_PARRIED)
        return result;

    obj->state = ice_shot_fall;
    effect_spawn_at(EFFECT_ICE_SHOT_STOMPED, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    return CONTACT_PARRIED;
}

static void ice_shot_fall(Actor *obj)
{
    obj->pos.x -= Q8(1.2);
    obj->pos.z -= 2 * ONE_PIXEL;
    if (obj->pos.x / ONE_PIXEL <= -0x20 || obj->pos.z / ONE_PIXEL <= 0)
        actor_release(obj);
}
