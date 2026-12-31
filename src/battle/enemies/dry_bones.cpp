/* Attack of the Dry Bones: it throws its head, which comes back. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/dry_bones.h"
#include "battle/enemies/shot.h"
#include "math/motion.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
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

static void thrown_head_fly(struct Actor *obj);
static s32 thrown_head_hit_by_jump(struct Actor *target, struct Actor *attacker, s32 face);
static s32 thrown_head_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face);
static void dry_bones_toss_head_aim(struct Actor *obj);
static void dry_bones_toss_head_swing(struct Actor *obj);
static void dry_bones_toss_head_end(struct Actor *obj);
static void thrown_head_stop(struct Actor *obj);
static void thrown_head_return(struct Actor *obj);

/* It stands between the rows of the two heroes. */
static void dry_bones_toss_head_approach(struct Actor *obj)
{
    /* A place in front of the heroes: halfway between their homes, or before the one who still stands. */
    struct Actor *hero = obj->target;
    struct ActorPart *heroPart = hero->part;
    struct ActorPart *second;
    struct ActorPart *first;

    if (heroPart->id == PART_ID_MARIO)
    {
        first = heroPart;
        second = heroPart + 1;
    }
    else if (heroPart->id == PART_ID_LUIGI)
    {
        first = heroPart - 1;
        second = heroPart;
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
    obj->motionSpeed = 0x600;
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, DRY_BONES_WALKS, SAME_SPRITE, 0);
    obj->state = dry_bones_toss_head_aim;
}

/* The head slows down evenly and turns round at the hero. */
static void dry_bones_toss_head_release(struct Actor *obj)
{
    struct Sprite *spr = obj->sprite;
    struct Actor *child;

    if (spr->animDone)
    {
        s32 headSprite = obj->target->part->id == PART_ID_MARIO ? SPRITE_DRY_BONES_HEAD_AT_MARIO
                                                                : SPRITE_DRY_BONES_HEAD_AT_LUIGI;

        child = actor_spawn(obj->part, headSprite, obj->baseX / ONE_PIXEL - 10, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL + 13, spr->flipX, 1);
        obj->child = child;
        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;

        child->state = thrown_head_fly;
        child->onEnd = actor_end_attack;
        child->onHit = thrown_head_stop;
        child->attack = obj->attack;
        contact_list_add_enemy(child);
        child->handlers[CONTACT_JUMP] = thrown_head_hit_by_jump;
        child->handlers[CONTACT_HAMMER] = thrown_head_hit_by_hammer;

        child->work[0] = obj->work[0];
        child->work[1] = obj->work[1];
        child->work[2] = obj->work[2];
        child->work[3] = obj->work[3];

        child->target = obj->target;

        /* The head is thrown so that it stops at its target and comes back. */
        struct ActorPart *targetPart = child->target->part;
        s32 dx = (targetPart->homeX - child->baseX) / 4;
        s32 dy = (targetPart->homeY - child->baseY) / 4;
        s32 dz = (targetPart->homeZ - child->baseZ + 8 * ONE_PIXEL) / 4;
        s32 distance = gSqrt(dx * dx + dy * dy + dz * dz);

        child->dx = obj->work[TOSS_SPEED];
        s32 divisor = child->dx + distance * 8;
        child->dy = DIV(-child->dx * child->dx + divisor / 2, divisor);

        play_sound(SE_THROW_RELEASE, -1);

        sprite_set_action(obj, DRY_BONES_HEADLESS, SAME_SPRITE, 0);
        obj->attack = NULL;
        obj->state = NULL;
        obj->onEnd = NULL;
    }
}

static void thrown_head_fly(struct Actor *obj)
{
    /* The head slows down on its way to the target, turns and is caught by its body. */
    struct ActorPart *part = obj->part;
    struct Actor *target = obj->target;
    s16 stepX;
    s16 stepY;
    s16 stepH;
    s32 heightOffset = 5 * ONE_PIXEL;

    obj->dx += obj->dy;
    set_velocity_3d(&stepX, &stepY, &stepH, target->part->homeX - part->body.baseX,
                    target->part->homeY - part->body.baseY,
                    target->part->homeZ - (part->body.baseZ + heightOffset), obj->dx);
    obj->pos.x = obj->baseX + stepX;
    obj->pos.y = obj->baseY + stepY;
    obj->pos.z = obj->baseZ + stepH;

    if (obj->dx <= -obj->work[TOSS_SPEED])
    {
        struct Actor *owner = &part->body;

        owner->state = dry_bones_toss_head_end;
        owner->onEnd = actor_end_attack;
        owner->attack = obj->attack;
        sprite_set_action(owner, DRY_BONES_CATCHES_HEAD, SAME_SPRITE, 0);
        obj->attack = NULL;
        actor_release(obj);
    }
}

static s32 thrown_head_hit_by_jump(struct Actor *target, struct Actor *attacker, s32 face)
{
    s32 contact = jump_contact_check(target, attacker, face);

    if (contact == CONTACT_PARRIED)
    {
        s32 damage = counter_damage(attacker, target, attacker->part->damageScale);

        hit_apply(attacker, target, damage, 0, attacker->pos.x / ONE_PIXEL, attacker->pos.z / ONE_PIXEL, 0);
        thrown_head_stop(target);
        target->timer = 8;
    }

    return contact;
}

static s32 thrown_head_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face)
{
    s32 contact = hammer_contact_check(obj, other, face);

    if (contact == CONTACT_PARRIED)
    {
        s32 damage = counter_damage(other, obj, other->part->damageScale);

        hit_apply(other, obj, damage, 0, other->pos.x / ONE_PIXEL, other->pos.z / ONE_PIXEL, 0);
        thrown_head_stop(obj);
        obj->timer = 8;
    }

    return contact;
}

static void thrown_head_wait(struct Actor *obj)
{
    if (obj->timer != 0)
    {
        obj->timer -= 1;
    }
    else if (obj->sprite->anim == DRY_BONES_HEAD_SPINS)
    {
        struct ActorPart *part = obj->part;

        obj->targetX = part->body.baseX - 10 * ONE_PIXEL;
        obj->targetY = part->body.baseY;
        obj->targetZ = part->body.baseZ + 13 * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);

        obj->dy = part->body.baseZ + 0x680;
        obj->dh = 0;
        obj->state = thrown_head_return;
    }
}

/* The arguments: speed of the head, frames before the throw, and how far away it stands. */
s32 dry_bones_toss_head(struct Actor *obj)
{
    obj->state = dry_bones_toss_head_approach;
    return 1;
}

static void dry_bones_toss_head_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct Actor *target = obj->target;

        obj->timer = obj->work[TOSS_DELAY];
        actor_play_timed(obj, DRY_BONES_AIMS_AT_MARIO + PART_ID_MARIO - target->part->id, 0);
        obj->savedState = dry_bones_toss_head_swing;

        play_sound(SE_LIFT_OFF, -1);
    }
}

static void dry_bones_toss_head_swing(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (target->part->id == PART_ID_MARIO)
        sprite_set_action(obj, DRY_BONES_THROWS_AT_MARIO, SAME_SPRITE, 0);
    if (target->part->id == PART_ID_LUIGI)
        sprite_set_action(obj, DRY_BONES_THROWS_AT_LUIGI, SAME_SPRITE, 0);
    obj->state = dry_bones_toss_head_release;
}

static void dry_bones_toss_head_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = enemy_go_home_when_there;
}

static void thrown_head_stop(struct Actor *obj)
{
    obj->motionLeft = 0;
    obj->state = thrown_head_wait;
    obj->timer = 0;
}

static void thrown_head_return(struct Actor *obj)
{
    obj->dh += (obj->dy - obj->baseZ) / 8;
    obj->pos.z += obj->dh;

    if (obj->motionLeft == 0)
    {
        /* The head of a Dry Bones comes back: its body goes on, or falls apart when it has no HP left. */
        struct Actor *owner = &obj->part->body;

        owner->onEnd = actor_end_attack;
        owner->attack = obj->attack;
        obj->attack = NULL;

        if (owner->part->hp != 0)
        {
            owner->state = dry_bones_toss_head_end;
            sprite_set_action(owner, DRY_BONES_CATCHES_HEAD, SAME_SPRITE, 0);
        }
        else
        {
            enemy_defeat(owner);
        }

        actor_release(obj);
    }
}
