/* Attack of the Koopalings: fireballs from their wands that can be hit back. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/koopaling_wand.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* Where the tip of the wand is, in pixels from the Koopaling */
#define WAND_TIP_AT(obj, x, z) \
    {                          \
        (obj)->targetX = x;    \
        (obj)->targetY = 1;    \
        (obj)->targetZ = z;    \
    }

/* The target is used for the tip of the wand here, in pixels from the actor. */
void koopaling_fireball_raise_wand(struct Actor *obj)
{
    u32 type = SPRITE_ID(obj->sprite);

    if (type == 0x4018)
    {
        WAND_TIP_AT(obj, -1, 0x18);
    }
    else if (type == 0x401A)
    {
        WAND_TIP_AT(obj, -1, 0x13);
    }
    else if (type == 0x401E)
    {
        WAND_TIP_AT(obj, -3, 0x13);
    }
    else if (type == 0x401D)
    {
        WAND_TIP_AT(obj, -2, 0x1A);
    }
    else if (type == 0x401C)
    {
        WAND_TIP_AT(obj, -4, 0x16);
    }
    else if (type == 0x4019)
    {
        WAND_TIP_AT(obj, -3, 0x16);
    }
    else if (type == 0x401B)
    {
        WAND_TIP_AT(obj, -5, 0x15);
    }
    sprite_set_action(obj, 3, 0, 0);

    obj->sprite->flags.mode = ANIM_HOLD_LAST;
    obj->state = koopaling_fireball_charge;
}

void koopaling_fireball_charge(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        play_sound(SE_SPIN, -1);
        PLAY_LOOP(obj, 4);
        if (obj->part->hp != 0)
        {
            obj->motionStart = UDIV(0x4000, 0x3C);
            obj->progress = 0;
            obj->flags.absTarget = 0;
        }
        obj->work.wand.effectTimer = 0;
        obj->state = koopaling_fireball_charging;
    }
}

void koopaling_fireball_charging(struct Actor *obj)
{
    path_advance_flagged(obj);
    obj->work.wand.effectTimer += 1;
    if (obj->work.wand.effectTimer > 12)
    {
        obj->work.wand.effectTimer = 0;
        effect_spawn_at(0x2622, TO_PIXELS(obj->posX) + obj->targetX, TO_PIXELS(obj->posY) + obj->targetY,
                        TO_PIXELS(obj->posZ) + obj->targetZ, obj);
    }
    if (obj->flags.arrived)
    {
        play_sound(SE_ENEMY_SHOOT, -1);
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->state = koopaling_fireball_shoot;
    }
}

void koopaling_fireball_shoot(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct Actor *shot;

        effect_spawn_at(0x263A, TO_PIXELS(obj->posX) + obj->targetX, TO_PIXELS(obj->posY) + obj->targetY,
                        TO_PIXELS(obj->posZ) + obj->targetZ, obj);
        shot = actor_spawn_child(obj, SPRITE_KOOPALING_FIRE, NULL);
        shot->posX += PIXELS(obj->targetX);
        shot->posY += PIXELS(obj->targetY);
        shot->posZ += PIXELS(obj->targetZ);
        shot->showFlags.shadow = 2;
        shot->state = wand_fireball_start;
        sprite_set_action(obj, 6, 0, 0);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->state = koopaling_fireball_end;
    }
}

void wand_fireball_start(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = wand_fireball_touch;
    obj->handlers[CONTACT_HAMMER] = wand_fireball_hit_by_hammer;
    if (obj->part->hp != 0)
    {
        s32 height = obj->work.wand.height;

        path_set_end(obj, TO_PIXELS(partner->baseX), TO_PIXELS(partner->baseY), height, -1);
        obj->arcHeight = obj->work.wand.arcHeight;
        path_set_jump_speed(obj, PIXELS(obj->work.wand.speed));
    }
    obj->state = wand_fireball_fly;
}

void wand_fireball_fly_back(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    path_step(obj);
    if (obj->flags.arrived)
    {
        struct Actor *member = obj->part->body.target;

        play_sound(SE_SHOT_BURST, -1);
        bro_attack_hit(member, partner, 0, 0,
                       (member->part->id != -1) ? HIT_LUIGI | HIT_HAMMER | HIT_COUNTER
                                                : HIT_MARIO | HIT_HAMMER | HIT_COUNTER);
        partner->hitEffect = 0x193;
        effect_spawn_at(0x2659, POS_PX(partner), partner);
        sprite_hide(obj->sprite);
        obj->state = wand_fireball_wait;
    }
}

void wand_fireball_wait(struct Actor *obj)
{
    if (obj->part->body.sprite->anim == 0)
        actor_release(obj);
}

void wand_fireball_fly(struct Actor *obj)
{
    path_step(obj);
    if (obj->flags.arrived)
        actor_release(obj);
}

s32 wand_fireball_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind)
{
    s32 slot = hammer_contact_check(obj, other, kind);

    if (slot == 0)
    {
        effect_spawn_at(EFFECT_SHOT_RETURNED, POS_PX(obj), obj);
        contact_list_remove(obj);
        obj->target = &obj->part->body;
        obj->state = wand_fireball_turn_back;
    }
    return slot;
}

s32 wand_fireball_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 result = enemy_attack_hit(obj, partner, kind);

    effect_spawn_at(0x2651, POS_PX(obj), obj);
    actor_release(obj);
    return result;
}

void koopaling_fireball_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_LOOP(obj, 7);
        obj->state = NULL;
    }
}

/* The arguments: height it goes for, speed and height of the arc. */
s32 koopaling_fireball(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = koopaling_fireball_raise_wand;
    obj->motionSpeed = 0x100;
    return 1;
}

void wand_fireball_turn_back(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    if (obj->part->hp != 0)
    {
        u16 height;

        path_set_end(obj, TO_PIXELS(partner->baseX), TO_PIXELS(partner->baseY), 0x10, -1);
        height = 0x10;
        obj->arcHeight = height;
        path_set_jump_speed(obj, 0x600);
    }
    obj->state = wand_fireball_fly_back;
}
