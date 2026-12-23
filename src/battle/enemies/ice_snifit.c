/* Attacks of the Ice Snifit: a block of ice that slides at the hero, or a volley of shots. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/ice_snifit.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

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

void ice_snifit_toss_throw(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ICE_SNIFIT_SPITS_BLOCK, 0, 0);
        effect_spawn_at(EFFECT_ICE_SNIFIT_SPITS_BLOCK, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, SPRITE_ICE_BLOCK, TO_PIXELS(obj->baseX) - 0x12, TO_PIXELS(obj->baseY),
                            TO_PIXELS(obj->baseZ) + 0x10, obj->sprite->oam.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 1);
        SEND_SHOT(child, obj);
        child->handlers[CONTACT_HAMMER] = ice_block_hit_by_hammer;
        child->drawGroup = obj->drawGroup;
        child->timer = 0;
        child->targetX = obj->target->part->homeX + PIXELS(54);
        child->targetY = obj->target->part->homeY;
        child->targetZ = child->baseZ;
        ARC_FROM_BASE(child);
        START_ARC(child, PIXELS(48), 0x200);
        child->timer = 0;
        child->state = ice_block_fly;
        child->targetZ = obj->work.iceToss.spin;
        play_sound(SE_ENEMY_SPIT, -1);
        obj->state = ice_snifit_toss_end;
    }
}

/* targetZ is its spin, targetX becomes the speed of the slide. */
void ice_block_fly(struct Actor *obj)
{
    obj->sprite->rotation += obj->targetZ;
    FLY_ARC(obj, PIXELS(48));
    if (TO_PIXELS(obj->posZ) <= 8)
    {
        obj->posZ = 8;
        obj->posY = obj->target->part->homeY + 2;
        effect_spawn_at(EFFECT_ICE_BLOCK_LANDS, BASE_PX(obj), obj);
        sprite_set_action(obj, ICE_BLOCK_SPIKES, 0, 0);
        obj->flags.noShadow = 1;
        switch (obj->targetZ)
        {
        case 0:
            obj->targetX = 0x99;
            break;
        case 1:
            obj->targetX = 0x180;
            break;
        default:
            obj->targetX = PIXELS(3);
            break;
        }
        obj->state = ice_block_slide;
        play_sound(SE_SHOT_HITS, -1);
    }
}

void ice_snifit_shoot_approach(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, ICE_SNIFIT_RUNS_TO_HERO, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(56), obj->target->part->homeY, obj->baseZ, 0x200);
        obj->timer = obj->work.burst.shots;
        play_sound(SE_ENEMY_RUN, -1);
        obj->state = ice_snifit_shoot_arrive;
    }
}

void ice_snifit_shoot_fire(struct Actor *obj)
{
    struct Actor *spawned;
    struct Actor *tail;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ICE_SNIFIT_SHOOTS, 0, 0);
        effect_spawn_at(EFFECT_ICE_SNIFIT_SHOOTS, BASE_PX(obj), obj);
        spawned = actor_spawn(obj->part, SPRITE_ICE_SHOT, TO_PIXELS(obj->baseX) - 0x12, TO_PIXELS(obj->baseY),
                              TO_PIXELS(obj->baseZ) + 4, obj->sprite->oam.flipX, 1);
        /* the walk always ends at NULL: a bug of the original, the store goes to address 0x30 */
        for (tail = obj->child; tail != NULL; tail = tail->child)
        {
        }
        tail->child = spawned;
        obj_child_flags(obj, spawned, 1);
        SEND_SHOT(spawned, obj);
        spawned->handlers[CONTACT_BODY] = ice_shot_touch;
        spawned->handlers[CONTACT_JUMP] = ice_shot_hit_by_jump;
        spawned->drawGroup = obj->drawGroup;
        spawned->state = ice_shot_fly;
        obj->u.dx = obj->work.burst.pause;
        play_sound(SE_ENEMY_SHOOT, -1);
        obj->state = ice_snifit_shoot_next;
    }
}

/* u.dx counts the frames until the next shot, timer the shots. */
void ice_snifit_shoot_next(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->timer == 0)
        {
            sprite_set_action(obj, ICE_SNIFIT_RUNS_HOME, 0, 0);
            obj->state = enemy_go_home_when_there;
            return;
        }
        sprite_set_action(obj, ICE_SNIFIT_TAKES_AIM, 0, 0);
    }
    if (--obj->u.dx > 0)
        return;
    if (--obj->timer > 0)
    {
        sprite_set_action(obj, ICE_SNIFIT_LOADS, 0, 0);
        obj->state = ice_snifit_shoot_fire;
    }
    else
    {
        sprite_set_action(obj, ICE_SNIFIT_RUNS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 ice_shot_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result = jump_contact_check(obj, partner, face);

    if (result != CONTACT_PARRIED)
        return result;
    obj->state = ice_shot_fall;
    effect_spawn_at(EFFECT_ICE_SHOT_STOMPED, BASE_PX(obj), obj);
    return CONTACT_PARRIED;
}

s32 ice_shot_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = ice_shot_burst;
    return 0;
}

void ice_shot_fly(struct Actor *obj)
{
    obj->posX -= 0x133;
    if (TO_PIXELS(obj->posX) <= -0x20)
        actor_release(obj);
}

void ice_snifit_shoot_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, ICE_SNIFIT_TAKES_AIM, 0, 0);
        obj->u.dx = obj->work.burst.shots;
        obj->state = ice_snifit_shoot_charge;
    }
}

s32 ice_block_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face)
{
    if (other != other->part->body.child)
        return CONTACT_HITS;
    effect_spawn_at(EFFECT_ICE_BLOCK_SMASHED, BASE_PX(obj), obj);
    obj->state = ice_block_remove;
    return CONTACT_PARRIED;
}

void ice_block_slide(struct Actor *obj)
{
    obj->posX -= obj->targetX;
    if (TO_PIXELS(obj->posX) < -0x20)
        actor_release(obj);
}

void ice_snifit_toss_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        obj->state = enemy_go_home_when_there;
}

/* The arguments: how many shots (0: 2) and the frames between them. */
u32 ice_snifit_shoot(struct Actor *obj)
{
    if (obj->work.burst.shots == 0)
    {
        obj->work.burst.shots = 2;
        obj->work.burst.pause = 1;
    }
    obj->state = ice_snifit_shoot_approach;
    return 1;
}

u32 ice_snifit_toss(struct Actor *obj)
{
    obj->state = ice_snifit_toss_start;
    return 1;
}

void ice_shot_fall(struct Actor *obj)
{
    obj->posX -= 0x133;
    obj->posZ -= PIXELS(2);
    if (TO_PIXELS(obj->posX) <= -0x20 || TO_PIXELS(obj->posZ) <= 0)
        actor_release(obj);
}

void ice_shot_burst(struct Actor *obj)
{
    effect_spawn_at(EFFECT_ICE_SHOT_BURSTS, BASE_PX(obj), obj);
    actor_release(obj);
}

void ice_snifit_shoot_charge(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->u.dx <= 0)
    {
        sprite_set_action(obj, ICE_SNIFIT_LOADS, 0, 0);
        obj->state = ice_snifit_shoot_fire;
    }
}

void ice_block_remove(struct Actor *obj)
{
    actor_release(obj);
}

void ice_snifit_toss_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, ICE_SNIFIT_STRAIGHTENS_UP, 0, 0);
        obj->state = ice_snifit_toss_raise;
    }
}

void ice_snifit_toss_raise(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ICE_SNIFIT_DRAWS_BREATH, 0, 0);
        obj->state = ice_snifit_toss_throw;
    }
}
