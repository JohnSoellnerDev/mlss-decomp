/* Attack of the Blue, Red and Yellow Virus: they jump into the hero. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/unpacking.h"
#include "battle/enemies/virus.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* work[AIM_VARIANT] */
enum VirusColor
{
    VIRUS_BLUE = 0,
    VIRUS_RED = 1,
    VIRUS_YELLOW = 2
};

enum VirusAction
{
    VIRUS_IS_HURT = 1,
    VIRUS_STRETCHES = 2, /* one picture */
    VIRUS_RUNS_UP = 3,
    VIRUS_STEPS = 4, /* back and forth */
    VIRUS_LEAPS = 5,
    VIRUS_LEAPS_BACK = 6,
    VIRUS_RUNS_HOME = 7
};

enum VirusSprite
{
    SPRITE_BLUE_VIRUS_ON_MARIO = 0x4096, /* on his head, over his face */
    SPRITE_BLUE_VIRUS_ON_LUIGI = 0x4097,
    SPRITE_RED_VIRUS_ON_MARIO = 0x409A,
    SPRITE_RED_VIRUS_ON_LUIGI = 0x409B,
    SPRITE_YELLOW_VIRUS_ON_MARIO = 0x409E,
    SPRITE_YELLOW_VIRUS_ON_LUIGI = 0x409F
};

#define POISONED_HERO 2 /* added to these sprites */

enum VirusEffect
{
    EFFECT_BLUE_VIRUS_ON_MARIO = 0x114F, /* yellow sparks, all of them */
    EFFECT_BLUE_VIRUS_ON_LUIGI = 0x115C,
    EFFECT_RED_VIRUS_ON_MARIO = 0x1172,
    EFFECT_RED_VIRUS_ON_LUIGI = 0x117F,
    EFFECT_YELLOW_VIRUS_ON_MARIO = 0x1195,
    EFFECT_YELLOW_VIRUS_ON_LUIGI = 0x11A2
};

static void virus_spawn_sparks(Actor *obj, Actor *child, u32 id)
{
    s32 x = child->baseX / ONE_PIXEL;
    s32 y = child->baseY / ONE_PIXEL;
    s32 h = child->baseZ / ONE_PIXEL;

    effect_spawn_at(id, x, y, h, obj);
}

static void virus_infect_arrive(Actor *obj);
static void virus_infect_step(Actor *obj);
static void virus_infect_enter(Actor *obj);
static void virus_infect_start(Actor *obj);
static void virus_infect_step_back(Actor *obj);

static void virus_host_wait(Actor *obj);
static void virus_infect_leave(Actor *obj);
static void virus_effect_wait(Actor *obj);
static s32 virus_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void virus_hit_wait(Actor *obj);
static void virus_knocked_back(Actor *obj);
static s32 virus_ignore_touch(Actor *obj, Actor *partner, s32 face);

/* ==========================================================================
 * The virus jumps at the hero
 * ========================================================================== */

static void virus_infect_approach(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->targetX = obj->target->part->homeX + 56 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(2.0);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, VIRUS_RUNS_UP, SAME_SPRITE, 0);
        obj->state = virus_infect_arrive;
        play_sound(SE_ENEMY_SCURRY, -1);
    }
}

/* Goes back and forth one to four times before it jumps, so that the hero cannot know when. */
static void virus_infect_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SCURRY);
        sprite_set_action(obj, VIRUS_STEPS, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX + 22 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(2.0);
        obj->motionStart = 0;
        start_motion(obj);

        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = virus_ignore_touch;
        obj->handlers[CONTACT_HAMMER] = virus_hit_by_hammer;
        obj->timer = (mt19937_next() & 3) + 1;
        obj->state = virus_infect_step;
    }
}

/* targetX and targetZ keep the kind of virus and the hero, as the arc takes their place in work. */
static void virus_infect_step(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        /* the wait is over: the virus leaps at the hero */
        if (--obj->timer < 0)
        {
            sprite_set_action(obj, VIRUS_LEAPS, SAME_SPRITE, 0);
            obj->targetZ = obj->work[AIM_HERO];
            obj->targetX = obj->target->part->homeX;
            obj->targetY = obj->target->part->homeY;

            /* the leap starts from the virus's base */
            obj->dx = obj->baseX / ONE_PIXEL;
            obj->dy = obj->baseY / ONE_PIXEL;
            obj->dh = obj->baseZ / ONE_PIXEL;

            s32 toTargetX = obj->targetX - obj->dx * ONE_PIXEL;
            s32 toTargetY = obj->targetY - obj->dy * ONE_PIXEL;
            s32 frames = gSqrt(toTargetX * toTargetX + toTargetY * toTargetY) / 256;
            s32 curve = 48 * ONE_PIXEL / ((frames / 2) * (frames / 2));
            if (curve == 1)
                curve = 2;

            obj->work[ARC_CURVE] = -curve;
            obj->targetX = obj->work[AIM_VARIANT];
            obj->work[ARC_FRAMES] = frames;
            obj->work[ARC_DX] = toTargetX;
            obj->work[ARC_DY] = toTargetY;
            obj->timer = 0;
            obj->state = virus_infect_enter;
        }
        else
        {
            /* it walks to a random spot beside the hero first */
            obj->targetX = obj->target->part->homeX + 38 * ONE_PIXEL + (mt19937_next() & 0x1D) * ONE_PIXEL;
            obj->targetY = obj->target->part->homeY;
            obj->targetZ = obj->baseZ;
            obj->arrived = 1;
            obj->motionSpeed = Q8(2.0);
            obj->motionStart = 0;
            start_motion(obj);
            obj->state = virus_infect_step_back;
        }
    }
}

/* ==========================================================================
 * The infection: the virus takes the hero's place
 * ========================================================================== */

/* Takes the hero's place for 30 frames: one picture for every virus, hero and state of health. */
static void virus_infect_enter(Actor *obj)
{
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;
    s32 fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 48 * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    /* the virus reaches the hero's height: the infection starts */
    if (obj->timer >= obj->work[ARC_FRAMES] / 2 && obj->pos.z <= 16 * ONE_PIXEL)
    {
        Actor *child;

        /* what the hero does now ends first */
        if (obj->target->onEnd != NULL)
            obj->target->onEnd(obj->target);

        /* the hero waits while the virus is on him */
        obj->target->state = virus_host_wait;
        ActorPart *targetPart = obj->target->part;
        s32 poisoned = (targetPart->status & STATUS_POISONED) != 0;

        /* the picture depends on the virus, the hero and his poison */
        switch (obj->targetX)
        {
        case VIRUS_BLUE:
            /* the pictures for Mario; Luigi's are in the else */
            if (obj->targetZ == PARTY_MARIO)
            {
                /* a poisoned hero has a picture of his own */
                if (poisoned == 0)
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_BLUE_VIRUS_ON_MARIO, targetPart->homeX / ONE_PIXEL,
                                        targetPart->homeY / ONE_PIXEL, targetPart->homeZ / ONE_PIXEL,
                                        obj->sprite->flipX, 1);
                }

                else
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_BLUE_VIRUS_ON_MARIO + POISONED_HERO,
                                        targetPart->homeX / ONE_PIXEL, targetPart->homeY / ONE_PIXEL,
                                        targetPart->homeZ / ONE_PIXEL, obj->sprite->flipX, 1);
                }

                /* sparks fly where the virus lands */
                virus_spawn_sparks(obj, child, EFFECT_BLUE_VIRUS_ON_MARIO);
            }
            else
            {
                if (poisoned == 0)
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_BLUE_VIRUS_ON_LUIGI, targetPart->homeX / ONE_PIXEL,
                                        targetPart->homeY / ONE_PIXEL, targetPart->homeZ / ONE_PIXEL,
                                        obj->sprite->flipX, 1);
                }

                else
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_BLUE_VIRUS_ON_LUIGI + POISONED_HERO,
                                        targetPart->homeX / ONE_PIXEL, targetPart->homeY / ONE_PIXEL,
                                        targetPart->homeZ / ONE_PIXEL, obj->sprite->flipX, 1);
                }

                virus_spawn_sparks(obj, child, EFFECT_BLUE_VIRUS_ON_LUIGI);
            }

            break;

        case VIRUS_RED:
            if (obj->targetZ == PARTY_MARIO)
            {
                if (poisoned == 0)
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_RED_VIRUS_ON_MARIO, targetPart->homeX / ONE_PIXEL,
                                        targetPart->homeY / ONE_PIXEL, targetPart->homeZ / ONE_PIXEL,
                                        obj->sprite->flipX, 1);
                }

                else
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_RED_VIRUS_ON_MARIO + POISONED_HERO,
                                        targetPart->homeX / ONE_PIXEL, targetPart->homeY / ONE_PIXEL,
                                        targetPart->homeZ / ONE_PIXEL, obj->sprite->flipX, 1);
                }

                virus_spawn_sparks(obj, child, EFFECT_RED_VIRUS_ON_MARIO);
            }
            else
            {
                if (poisoned == 0)
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_RED_VIRUS_ON_LUIGI, targetPart->homeX / ONE_PIXEL,
                                        targetPart->homeY / ONE_PIXEL, targetPart->homeZ / ONE_PIXEL,
                                        obj->sprite->flipX, 1);
                }

                else
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_RED_VIRUS_ON_LUIGI + POISONED_HERO,
                                        targetPart->homeX / ONE_PIXEL, targetPart->homeY / ONE_PIXEL,
                                        targetPart->homeZ / ONE_PIXEL, obj->sprite->flipX, 1);
                }

                virus_spawn_sparks(obj, child, EFFECT_RED_VIRUS_ON_LUIGI);
            }

            break;

        case VIRUS_YELLOW:
            if (obj->targetZ == PARTY_MARIO)
            {
                if (poisoned == 0)
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_YELLOW_VIRUS_ON_MARIO, targetPart->homeX / ONE_PIXEL,
                                        targetPart->homeY / ONE_PIXEL, targetPart->homeZ / ONE_PIXEL,
                                        obj->sprite->flipX, 1);
                }

                else
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_YELLOW_VIRUS_ON_MARIO + POISONED_HERO,
                                        targetPart->homeX / ONE_PIXEL, targetPart->homeY / ONE_PIXEL,
                                        targetPart->homeZ / ONE_PIXEL, obj->sprite->flipX, 1);
                }

                virus_spawn_sparks(obj, child, EFFECT_YELLOW_VIRUS_ON_MARIO);
            }
            else
            {
                if (poisoned == 0)
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_YELLOW_VIRUS_ON_LUIGI, targetPart->homeX / ONE_PIXEL,
                                        targetPart->homeY / ONE_PIXEL, targetPart->homeZ / ONE_PIXEL,
                                        obj->sprite->flipX, 1);
                }

                else
                {
                    ActorPart *part = obj->part;

                    child = actor_spawn(part, SPRITE_YELLOW_VIRUS_ON_LUIGI + POISONED_HERO,
                                        targetPart->homeX / ONE_PIXEL, targetPart->homeY / ONE_PIXEL,
                                        targetPart->homeZ / ONE_PIXEL, obj->sprite->flipX, 1);
                }

                virus_spawn_sparks(obj, child, EFFECT_YELLOW_VIRUS_ON_LUIGI);
            }

            break;

        default:
            break;
        }

        /* the picture waits 30 frames on the hero */
        obj->child = child;
        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;

        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;
        child->drawGroup = obj->drawGroup;
        child->timer = 30;
        child->state = virus_effect_wait;

        /* the virus and the hero are hidden: the picture takes over */
        sprite_hide(obj->sprite);
        sprite_hide(obj->target->sprite);
        obj->state = virus_infect_leave;
        play_sound(SE_ENEMY_STRIKE, -1);
    }
}

/* ==========================================================================
 * The virus flies back and leaves the hero
 * ========================================================================== */

/* The same arc backwards. */
static void virus_infect_fly_back(Actor *obj)
{
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;
    s32 fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 48 * ONE_PIXEL + obj->dh * ONE_PIXEL;

    if (--obj->timer < 0)
    {
        sprite_set_action(obj, VIRUS_RUNS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

bool blue_virus_infect(Actor *obj)
{
    obj->work[AIM_VARIANT] = VIRUS_BLUE;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = virus_infect_start;
    return true;
}

bool red_virus_infect(Actor *obj)
{
    obj->work[AIM_VARIANT] = VIRUS_RED;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = virus_infect_start;
    return true;
}

bool yellow_virus_infect(Actor *obj)
{
    obj->work[AIM_VARIANT] = VIRUS_YELLOW;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = virus_infect_start;
    return true;
}

static void virus_infect_start(Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, VIRUS_STRETCHES, SAME_SPRITE, 0);
        obj->state = virus_infect_approach;
    }
}

static void virus_infect_step_back(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->targetX = obj->target->part->homeX + 22 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(2.0);
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = virus_infect_step;
    }
}

/* State of the hero while the virus is in it. */
static void virus_host_wait(Actor *obj) {}

static void virus_infect_leave(Actor *obj)
{
    if (obj->child == NULL)
    {
        sound_stop_song(SE_ENEMY_STRIKE);
        obj->target->state = NULL;
        sprite_show(obj->sprite);
        sprite_show(obj->target->sprite);
        sprite_set_action(obj, VIRUS_LEAPS_BACK, SAME_SPRITE, 0);

        obj->timer--;
        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
        obj->state = virus_infect_fly_back;
    }
}

static void virus_effect_wait(Actor *obj)
{
    if (--obj->timer <= 0)
        actor_release(obj);
}

/* ==========================================================================
 * Hits on the virus: the hammer and knock-back
 * ========================================================================== */

static s32 virus_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = enemy_hit_by_hammer(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    sprite_set_action(obj, VIRUS_IS_HURT, SAME_SPRITE, 0);
    obj->motionLeft = 0;
    obj->targetX = 20; /* frames */
    obj->state = virus_hit_wait;
    return CONTACT_PARRIED;
}

static void virus_hit_wait(Actor *obj)
{
    if (--obj->targetX <= 0)
    {
        obj->targetZ = 3 * ONE_PIXEL;
        obj->state = virus_knocked_back;
    }
}

static void virus_knocked_back(Actor *obj)
{
    obj->pos.x += 2 * ONE_PIXEL;
    obj->pos.z -= obj->targetZ;
    obj->targetZ += 0x66;

    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        obj->state = enemy_go_home_when_there;
    }
}

static s32 virus_ignore_touch(Actor *obj, Actor *partner, s32 face)
{
    return -1;
}
