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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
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

/* It stands between the rows of the two heroes. */
void dry_bones_toss_head_approach(struct Actor *obj)
{
    AIM_BEFORE_HEROES(obj, obj->work.toss.distance);
    START_MOVE(obj, 0x600);
    sprite_set_action(obj, DRY_BONES_WALKS, 0, 0);
    obj->state = dry_bones_toss_head_aim;
}

/* The head slows down evenly and turns round at the hero. */
void dry_bones_toss_head_release(struct Actor *obj)
{
    struct Sprite *spr = obj->sprite;
    struct Actor *child;

    if (spr->flags.animDone)
    {
        s32 headSprite = obj->target->part->id == PART_ID_MARIO ? SPRITE_DRY_BONES_HEAD_AT_MARIO
                                                                : SPRITE_DRY_BONES_HEAD_AT_LUIGI;

        child = actor_spawn(obj->part, headSprite, TO_PIXELS(obj->baseX) - 10, TO_PIXELS(obj->baseY),
                            TO_PIXELS(obj->baseZ) + 13, spr->oam.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 1);
        child->state = thrown_head_fly;
        child->onEnd = actor_end_attack;
        child->onHit = thrown_head_stop;
        child->attack = obj->attack;
        contact_list_add_enemy(child);
        child->handlers[CONTACT_JUMP] = thrown_head_hit_by_jump;
        child->handlers[CONTACT_HAMMER] = thrown_head_hit_by_hammer;
        pass_work(child, obj);
        child->target = obj->target;
        THROW_AND_RETURN(child, obj->work.toss.speed);
        play_sound(SE_THROW_RELEASE, -1);
        sprite_set_action(obj, DRY_BONES_HEADLESS, 0, 0);
        obj->attack = NULL;
        obj->state = NULL;
        obj->onEnd = NULL;
    }
}

void thrown_head_fly(struct Actor *obj)
{
    DRY_BONES_HEAD_FLY(obj, DRY_BONES_CATCHES_HEAD, dry_bones_toss_head_end);
}

s32 thrown_head_hit_by_jump(struct Actor *target, struct Actor *attacker, s32 face)
{
    s32 contact = jump_contact_check(target, attacker, face);

    if (contact == CONTACT_PARRIED)
    {
        s32 damage = counter_damage(attacker, target, attacker->part->damageScale);

        hit_apply(attacker, target, damage, 0, TO_PIXELS(attacker->posX), TO_PIXELS(attacker->posZ), 0);
        thrown_head_stop(target);
        target->timer = 8;
    }
    return contact;
}

s32 thrown_head_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face)
{
    s32 missed = hammer_contact_check(obj, other, face);

    if (missed == CONTACT_PARRIED)
    {
        s32 damage = counter_damage(other, obj, other->part->damageScale);

        hit_apply(other, obj, damage, 0, TO_PIXELS(other->posX), TO_PIXELS(other->posZ), 0);
        thrown_head_stop(obj);
        obj->timer = 8;
    }
    return missed;
}

void thrown_head_wait(struct Actor *obj)
{
    if (obj->timer != 0)
    {
        obj->timer -= 1;
    }
    else if (obj->sprite->anim == DRY_BONES_HEAD_SPINS)
    {
        struct ActorPart *part = obj->part;

        MOVE_TO(obj, part->body.baseX - PIXELS(10), part->body.baseY, part->body.baseZ + PIXELS(13), 0x400);
        obj->dy = part->body.baseZ + 0x680;
        obj->dh = 0;
        obj->state = thrown_head_return;
    }
}

void thrown_head_return(struct Actor *obj)
{
    u16 *fallSpeed = &obj->dh;

    *fallSpeed = (obj->dy - obj->baseZ) / 8 + *fallSpeed;
    obj->posZ += (s16)*fallSpeed;
    if (obj->motionLeft == 0)
    {
        DRY_BONES_CATCH_HEAD(obj, DRY_BONES_CATCHES_HEAD, dry_bones_toss_head_end);
    }
}

void thrown_head_stop(struct Actor *obj)
{
    obj->motionLeft = 0;
    obj->state = thrown_head_wait;
    obj->timer = 0;
}

void dry_bones_toss_head_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        obj->state = enemy_go_home_when_there;
}

void dry_bones_toss_head_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct Actor *target = obj->target;

        PLAY_THEN(obj, DRY_BONES_AIMS_AT_MARIO + PART_ID_MARIO - target->part->id, obj->work.toss.delay,
                  dry_bones_toss_head_swing);
        play_sound(SE_LIFT_OFF, -1);
    }
}

/* The arguments: speed of the head, frames before the throw, and how far away it stands. */
s32 dry_bones_toss_head(struct Actor *obj)
{
    obj->state = dry_bones_toss_head_approach;
    return 1;
}

void dry_bones_toss_head_swing(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (target->part->id == PART_ID_MARIO)
        sprite_set_action(obj, DRY_BONES_THROWS_AT_MARIO, 0, 0);
    if (target->part->id == PART_ID_LUIGI)
        sprite_set_action(obj, DRY_BONES_THROWS_AT_LUIGI, 0, 0);
    obj->state = dry_bones_toss_head_release;
}
