/* Attack of the Dry Bones: it throws its head, which comes back. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/dry_bones.h"
#include "battle/enemies/shot.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum DryBonesAction
{
    DRY_BONES_WALKS = 15,
    DRY_BONES_AIMS_AT_MARIO = 16, /* turns its head */
    DRY_BONES_AIMS_AT_LUIGI = 17, /* holds its head up behind it */
    DRY_BONES_HEADLESS = 18,
    DRY_BONES_CATCHES_HEAD = 19,
    DRY_BONES_THROWS_AT_MARIO = 20,
    DRY_BONES_THROWS_AT_LUIGI = 21
};

static void thrown_head_fly(Actor *obj);
static s32 thrown_head_hit_by_jump(Actor *target, Actor *attacker, s32 face);
static s32 thrown_head_hit_by_hammer(Actor *obj, Actor *other, s32 face);
static void dry_bones_toss_head_aim(Actor *obj);
static void dry_bones_toss_head_swing(Actor *obj);
static void dry_bones_toss_head_end(Actor *obj);
static void thrown_head_stop(Actor *obj);
static void thrown_head_return(Actor *obj);

/* It stands between the rows of the two heroes. */
static void dry_bones_toss_head_approach(Actor *obj)
{
    /* A place in front of the heroes: halfway between their homes, or before the one who still stands. */
    Actor *hero = obj->target;
    ActorPart *second;
    ActorPart *first;

    if (hero->part->id == PART_ID_MARIO)
    {
        first = hero->part;
        second = hero->part + 1;
    }
    else if (hero->part->id == PART_ID_LUIGI)
    {
        first = hero->part - 1;
        second = hero->part;
    }

    if (first->id != 0)
    {
        if (second->id != 0)
        {
            obj->targetX = (first->homeX + second->homeX) / 2 + obj->work[TOSS_DISTANCE] * ONE_PIXEL;
            obj->targetY = (first->homeY + second->homeY) / 2 + 2 * ONE_PIXEL;
        }
        else
        {
            obj->targetX = first->body.baseX + obj->work[TOSS_DISTANCE] * ONE_PIXEL;
            obj->targetY = first->body.baseY + 2 * ONE_PIXEL;
        }
    }
    else
    {
        obj->targetX = second->body.baseX + obj->work[TOSS_DISTANCE] * ONE_PIXEL;
        obj->targetY = second->body.baseY + 2 * ONE_PIXEL;
    }

    obj->targetZ = hero->part->homeZ;
    obj->arrived = 1;
    obj->motionSpeed = Q8(6.0);
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, DRY_BONES_WALKS, SAME_SPRITE, 0);
    obj->state = dry_bones_toss_head_aim;
}

/* The head slows down evenly and turns round at the hero. */
static void dry_bones_toss_head_release(Actor *obj)
{
    Sprite *spr = obj->sprite;

    /* the throw is over: the head is spawned and thrown */
    if (spr->animDone)
    {
        s32 headSprite = obj->target->part->id == PART_ID_MARIO ? SPRITE_DRY_BONES_HEAD_AT_MARIO
                                                                : SPRITE_DRY_BONES_HEAD_AT_LUIGI;
        Actor *child = actor_spawn(obj->part, headSprite, obj->baseX / ONE_PIXEL - 10, obj->baseY / ONE_PIXEL,
                                   obj->baseZ / ONE_PIXEL + 13, spr->flipX, 1);

        /* the head is a child of the body and hurts like the body */
        obj->child = child;
        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;

        /* the head flies away from the body */
        child->state = thrown_head_fly;
        child->onEnd = actor_end_attack;
        child->onHit = thrown_head_stop;
        child->attack = obj->attack;
        contact_list_add_enemy(child);
        child->handlers[CONTACT_JUMP] = thrown_head_hit_by_jump;
        child->handlers[CONTACT_HAMMER] = thrown_head_hit_by_hammer;

        /* the head keeps the toss values of the body */
        child->work[0] = obj->work[0];
        child->work[1] = obj->work[1];
        child->work[2] = obj->work[2];
        child->work[3] = obj->work[3];
        child->target = obj->target;

        /* The head is thrown so that it stops at its target and comes back. */
        ActorPart *targetPart = child->target->part;
        s32 dx = (targetPart->homeX - child->baseX) / 4;
        s32 dy = (targetPart->homeY - child->baseY) / 4;
        s32 dz = (targetPart->homeZ - child->baseZ + 8 * ONE_PIXEL) / 4;
        s32 distance = gSqrt(dx * dx + dy * dy + dz * dz);

        /* the head starts at the toss speed; the distance sets how high it goes */
        child->dx = obj->work[TOSS_SPEED];
        s32 divisor = child->dx + distance * 8;
        child->dy = DIV(-child->dx * child->dx + divisor / 2, divisor);
        play_sound(SE_THROW_RELEASE, -1);

        /* the body has no head now: it goes headless */
        sprite_set_action(obj, DRY_BONES_HEADLESS, SAME_SPRITE, 0);
        obj->attack = NULL;
        obj->state = NULL;
        obj->onEnd = NULL;
    }
}

/* The thrown head of a Dry Bones flies at the hero; when it has slowed to its end, the body catches it. */
static void thrown_head_fly(Actor *obj)
{
    /* The head slows down on its way to the target, turns and is caught by its body. */
    ActorPart *part = obj->part;
    Actor *target = obj->target;
    s16 stepX, stepY;
    s16 stepH;
    s32 heightOffset = 5 * ONE_PIXEL;

    /* each frame the speed changes, so the head slows down */
    obj->dx += obj->dy;
    set_velocity_3d(&stepX, &stepY, &stepH, target->part->homeX - part->body.baseX,
                    target->part->homeY - part->body.baseY,
                    target->part->homeZ - (part->body.baseZ + heightOffset), obj->dx);
    obj->pos.x = obj->baseX + stepX;
    obj->pos.y = obj->baseY + stepY;
    obj->pos.z = obj->baseZ + stepH;

    /* the head has slowed to its end: the body catches it */
    if (obj->dx <= -obj->work[TOSS_SPEED])
    {
        Actor *owner = &part->body;

        /* the body catches the head and takes back its attack */
        owner->state = dry_bones_toss_head_end;
        owner->onEnd = actor_end_attack;
        owner->attack = obj->attack;
        sprite_set_action(owner, DRY_BONES_CATCHES_HEAD, SAME_SPRITE, 0);
        obj->attack = NULL;
        actor_release(obj);
    }
}

static s32 thrown_head_hit_by_jump(Actor *target, Actor *attacker, s32 face)
{
    s32 contact = jump_contact_check(target, attacker, face);

    if (contact == CONTACT_PARRIED)
    {
        s32 damage = attacker->counter_damage(target, attacker->part->damageScale);

        hit_apply(attacker, target, damage, 0, attacker->pos.x / ONE_PIXEL, attacker->pos.z / ONE_PIXEL, 0);
        thrown_head_stop(target);
        target->timer = 8;
    }

    return contact;
}

static s32 thrown_head_hit_by_hammer(Actor *obj, Actor *other, s32 face)
{
    s32 contact = hammer_contact_check(obj, other, face);

    if (contact == CONTACT_PARRIED)
    {
        s32 damage = other->counter_damage(obj, other->part->damageScale);

        hit_apply(other, obj, damage, 0, other->pos.x / ONE_PIXEL, other->pos.z / ONE_PIXEL, 0);
        thrown_head_stop(obj);
        obj->timer = 8;
    }

    return contact;
}

static void thrown_head_wait(Actor *obj)
{
    if (obj->timer != 0)
    {
        obj->timer -= 1;
    }
    else if (obj->sprite->anim == DRY_BONES_HEAD_SPINS)
    {
        ActorPart *part = obj->part;

        obj->targetX = part->body.baseX - 10 * ONE_PIXEL;
        obj->targetY = part->body.baseY;
        obj->targetZ = part->body.baseZ + 13 * ONE_PIXEL;
        obj->arrived = 1;
        obj->motionSpeed = Q8(4.0);
        obj->motionStart = 0;
        start_motion(obj);

        obj->dy = part->body.baseZ + 0x680;
        obj->dh = 0;
        obj->state = thrown_head_return;
    }
}

/* The arguments: speed of the head, frames before the throw, and how far away it stands. */
bool dry_bones_toss_head(Actor *obj)
{
    obj->state = dry_bones_toss_head_approach;
    return true;
}

static void dry_bones_toss_head_aim(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        Actor *target = obj->target;

        obj->timer = obj->work[TOSS_DELAY];
        actor_play_timed(obj, DRY_BONES_AIMS_AT_MARIO + PART_ID_MARIO - target->part->id, 0);
        obj->savedState = dry_bones_toss_head_swing;
        play_sound(SE_LIFT_OFF, -1);
    }
}

static void dry_bones_toss_head_swing(Actor *obj)
{
    Actor *target = obj->target;

    if (target->part->id == PART_ID_MARIO)
        sprite_set_action(obj, DRY_BONES_THROWS_AT_MARIO, SAME_SPRITE, 0);
    if (target->part->id == PART_ID_LUIGI)
        sprite_set_action(obj, DRY_BONES_THROWS_AT_LUIGI, SAME_SPRITE, 0);

    obj->state = dry_bones_toss_head_release;
}

static void dry_bones_toss_head_end(Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = enemy_go_home_when_there;
}

static void thrown_head_stop(Actor *obj)
{
    obj->motionLeft = 0;
    obj->state = thrown_head_wait;
    obj->timer = 0;
}

/* A thrown head that has come to the end of its way returns to the body. */
static void thrown_head_return(Actor *obj)
{
    obj->dh += (obj->dy - obj->baseZ) / 8;
    obj->pos.z += obj->dh;

    /* the head is back at the body */
    if (obj->motionLeft == 0)
    {
        /* The head of a Dry Bones comes back: its body goes on, or falls apart when it has no HP left. */
        Actor *owner = &obj->part->body;

        /* the body takes the attack back from the head */
        owner->onEnd = actor_end_attack;
        owner->attack = obj->attack;
        obj->attack = NULL;

        /* the body still has hit points: it catches the head and goes on */
        if (owner->part->hp != 0)
        {
            owner->state = dry_bones_toss_head_end;
            sprite_set_action(owner, DRY_BONES_CATCHES_HEAD, SAME_SPRITE, 0);
        }
        else
        {
            /* the body has no hit points left: it falls apart */
            enemy_defeat(owner);
        }

        /* the head is done */
        actor_release(obj);
    }
}
