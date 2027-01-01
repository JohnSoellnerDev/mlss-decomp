/* Attack of Mecha-Blooper: it launches the five Bullet Bills it has in place of arms. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/goomba_and_others.h"
#include "battle/enemies/mecha_blooper.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

/* a Bullet Bill of Mecha-Blooper; the arguments of the attack come first */
enum BulletWork
{
    BULLET_SMOKE_TIMER = 3
};

enum MechaBlooperAction
{
    MECHA_BLOOPER_STANDS = 0,
    MECHA_BLOOPER_BLINKS = 2, /* the light of its eyes goes off twice */
    MECHA_BLOOPER_LAUNCHES = 3,
    MECHA_BLOOPER_REBUILDS = 4
};

#define BULLET_BILL_UPRIGHT 0 /* action; it turns upside down when it is hit */

enum MechaBlooperSprite
{
    SPRITE_MECHA_BLOOPER_BULLETS = 0x40EA, /* the five that are its arms; they have the same actions as it */
    SPRITE_LAUNCHED_BULLET_BILL = 0x40EF
};

enum MechaBlooperEffect
{
    EFFECT_BULLET_BILL_LAUNCHED = 0xE82, /* smoke all around */
    EFFECT_BULLET_BILL_SMOKE = 0xE89     /* trails behind it */
};

#define SE_MECHA_BLOOPER_REBUILDS 0x122

s8 gMechaBlooperPartOffsets[][3] = {
#include "data/battle/enemies/mecha_blooper/gMechaBlooperPartOffsets.inc"
};

static void mecha_blooper_set_up(Actor *obj);
static void bullet_bill_launched(Actor *obj);
static void mecha_blooper_launch_start(Actor *obj);
static void mecha_blooper_launch_end(Actor *obj);
static void bullet_bill_rise(Actor *obj);
static void mecha_blooper_rebuild_start(Actor *obj);
static void mecha_blooper_grow_parts(Actor *obj);
static void mecha_blooper_rebuild_end(Actor *obj);

static void mecha_blooper_add_parts(Actor *obj)
{
    Actor *part = actor_spawn_child(obj, SPRITE_MECHA_BLOOPER_BULLETS, NULL);

    part->noShadow = 1;
    part->attached = 1;
    part->drawDepth = obj->drawDepth - 1;

    part = actor_spawn_child(obj, SPRITE_MECHA_BLOOPER_BULLETS + 1, NULL);
    part->noShadow = 1;
    part->attached = 1;
    part->drawDepth = obj->drawDepth - 2;

    part = actor_spawn_child(obj, SPRITE_MECHA_BLOOPER_BULLETS + 2, NULL);
    part->noShadow = 1;
    part->attached = 1;
    part->drawDepth = obj->drawDepth - 3;

    part = actor_spawn_child(obj, SPRITE_MECHA_BLOOPER_BULLETS + 3, NULL);
    part->noShadow = 1;
    part->attached = 1;
    part->drawDepth = obj->drawDepth - 4;

    part = actor_spawn_child(obj, SPRITE_MECHA_BLOOPER_BULLETS + 4, NULL);
    part->noShadow = 1;
    part->attached = 1;
    part->drawDepth = obj->drawDepth - 5;
}

void mecha_blooper_init(ActorPart *part)
{
    part->body.state = mecha_blooper_set_up;
}

static void mecha_blooper_set_up(Actor *obj)
{
    obj->drawDepth += 5;
    mecha_blooper_add_parts(obj);
    sprite_set_action(obj, MECHA_BLOOPER_STANDS, SAME_SPRITE, 0);
    obj->state = NULL;
}

u32 bullet_bill_launch(Actor *obj)
{
    obj->savedState = NULL;
    obj->state = bullet_bill_rise;
    obj->motionSpeed = 0x100;
    return 1;
}

/* Takes the last part that is still in place. */
static void mecha_blooper_launch_part(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        /* no part is left: the blooper is rebuilt */
        if (obj->child == NULL)
        {
            obj->state = mecha_blooper_rebuild_start;
        }
        else
        {
            /* the blooper launches its last part: a bullet bill */
            sprite_set_action(obj, MECHA_BLOOPER_LAUNCHES, OWN_SPRITE, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
            sprite_copy_pose_to_ring(obj);
            s32 i = 0;

            /* the walk down the chain ends at the last part that is still in place */
            for (Actor *bullet = obj->child; true; bullet = bullet->child)
            {
                if (bullet->child == NULL || bullet->child->state != NULL)
                {
                    s32 x = gMechaBlooperPartOffsets[i][0];
                    s32 y = gMechaBlooperPartOffsets[i][1];
                    s32 z = gMechaBlooperPartOffsets[i][2];

                    /* the part is moved to its place in the launch */
                    bullet->pos.x += x * ONE_PIXEL;
                    bullet->pos.y += y * ONE_PIXEL;
                    bullet->pos.z += z * ONE_PIXEL;

                    effect_spawn_at(EFFECT_BULLET_BILL_LAUNCHED, bullet->pos.x / ONE_PIXEL,
                                    bullet->pos.y / ONE_PIXEL, bullet->pos.z / ONE_PIXEL, bullet);
                    play_sound(SE_ENEMY_FIRE, -1);
                    bullet->attached = 0;
                    sprite_set_action(bullet, BULLET_BILL_UPRIGHT, SPRITE_LAUNCHED_BULLET_BILL, 0);
                    bullet->sprite->endMode = ANIM_LOOP;

                    /* the bullet bill gets the settings of the blooper */
                    bullet->target = obj->target;
                    bullet->work[ARG_DELAY] = obj->work[ARG_DELAY];
                    bullet->work[ARG_SPEED] = obj->work[ARG_SPEED];
                    bullet->work[ARG_X] = obj->work[ARG_X];
                    bullet->attack = obj->attack;
                    bullet->noShadow = 0;
                    bullet->shadow = 2;
                    bullet_bill_launch(bullet);

                    /* the blooper's launch is over */
                    obj->state = mecha_blooper_launch_end;
                    break;
                }

                i++;
            }
        }
    }
}

/* A Bullet Bill waits in place and puffs smoke; once it has arrived, it can be hit, and it launches. */
static void bullet_bill_get_ready(Actor *obj)
{
    path_step(obj);

    /* a puff of smoke every few frames */
    if (obj->work[BULLET_SMOKE_TIMER]++ > 5)
    {
        obj->work[BULLET_SMOKE_TIMER] = 0;
        effect_spawn_at(EFFECT_BULLET_BILL_SMOKE, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL, obj);
    }

    if (obj->arrived)
    {
        /* the Bullet Bill can now be hit by a jump or a hammer */
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_JUMP] = bullet_bill_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = bullet_bill_hit_by_hammer;
        obj->dx = -2 * ONE_PIXEL; /* the speed it falls with once it is hit */

        /* a Bullet Bill that is still alive flies on to the camera's position */
        if (obj->part->hp != 0)
        {
            s32 toFocus = gWorld->battleMap->camera_x() - obj->baseX / ONE_PIXEL;

            path_set_end(obj, obj->baseX / ONE_PIXEL + toFocus, obj->baseY / ONE_PIXEL,
                         obj->baseZ / ONE_PIXEL, -1);
            path_set_accel(obj, 0x100, 0xC);
        }

        /* the bullet is launched */
        obj->state = bullet_bill_launched;
    }
}

/* The last one ends the attack. */
static void bullet_bill_launched(Actor *obj)
{
    path_accel_step(obj);

    if (obj->work[BULLET_SMOKE_TIMER]++ > 5)
    {
        obj->work[BULLET_SMOKE_TIMER] = 0;
        effect_spawn_at(EFFECT_BULLET_BILL_SMOKE, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL, obj);
    }

    if (obj->arrived)
    {
        for (Actor *member = obj->part->body.child;; member = member->child)
        {
            if (member == NULL)
            {
                sprite_set_action(&obj->part->body, MECHA_BLOOPER_STANDS, SAME_SPRITE, 0);
                break;
            }

            if (member != obj && member->state != NULL)
                break;
        }

        actor_release(obj);
    }
}

/* The arguments go to the Bullet Bill, which does not read them. */
bool mecha_blooper_launch(Actor *obj)
{
    obj->state = mecha_blooper_launch_start;
    return true;
}

static void mecha_blooper_launch_start(Actor *obj)
{
    sprite_set_action(obj, MECHA_BLOOPER_BLINKS, OWN_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = mecha_blooper_launch_part;
}

static void mecha_blooper_launch_end(Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = NULL;
}

static void bullet_bill_rise(Actor *obj)
{
    Actor *partner = obj->target;

    if (obj->part->hp != 0)
    {
        path_set_end(obj, partner->baseX / ONE_PIXEL + 72, partner->baseY / ONE_PIXEL, 20, -1);
        path_set_speed(obj, 0x200);
    }

    obj->work[BULLET_SMOKE_TIMER] = 0;
    obj->state = bullet_bill_get_ready;
}

/* Only when all parts are gone. */
bool mecha_blooper_rebuild(Actor *obj)
{
    if (obj->child != NULL)
        return false;

    obj->state = mecha_blooper_rebuild_start;
    return true;
}

static void mecha_blooper_rebuild_start(Actor *obj)
{
    obj->state = mecha_blooper_grow_parts;
}

static void mecha_blooper_grow_parts(Actor *obj)
{
    mecha_blooper_add_parts(obj);
    sprite_set_action(obj, MECHA_BLOOPER_REBUILDS, OWN_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    sprite_copy_pose_to_ring(obj);
    play_sound(SE_MECHA_BLOOPER_REBUILDS, -1);
    obj->state = mecha_blooper_rebuild_end;
}

static void mecha_blooper_rebuild_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MECHA_BLOOPER_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}
