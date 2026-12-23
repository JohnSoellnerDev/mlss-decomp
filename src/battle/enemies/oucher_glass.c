/* Attacks of the Oucher Glass: one drops something from above, the other lets a spout rise under the hero. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/oucher_glass.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

void oucher_glass_drop_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        effect_spawn_at(0xEDB, BASE_PX(obj), obj);
        obj->timer = 0x4A;
        effect_spawn_at(0xEEA, obj->target->part->homeX / 0x100 + 0x30, obj->target->part->homeY / 0x100,
                        obj->baseZ / 0x100 + 0x48, obj);
        obj->timer = 0x4A;
        play_sound(0x10C, -1);
        obj->state = oucher_glass_drop_release;
    }
}

void oucher_glass_drop_release(struct Actor *obj)
{
    struct Actor *child;

    if (--obj->timer > 0)
        return;
    sprite_set_action(obj, 4, 0, 0);
    child =
        actor_spawn(obj->part, 0x40DC, obj->target->part->homeX / 256 + 0x30, obj->target->part->homeY / 256,
                    obj->baseZ / 256 + 0x48, obj->sprite->oam.bits.flipX, 1);
    obj->child = child;
    obj_child_flags(obj, child, 2);
    SEND_SHOT(child, obj);
    child->handlers[CONTACT_HAMMER] = glass_drop_hit_by_hammer;
    child->targetX = child->baseX;
    child->targetZ = child->baseZ;
    child->state = glass_drop_fall;
    play_sound(0x10F, -1);
    obj->state = oucher_glass_drop_wait;
}

void oucher_glass_spout_release(struct Actor *obj)
{
    struct Actor *child;

    if (--obj->timer > 0)
        return;
    child = actor_spawn(obj->part, 0x40DD, obj->target->part->homeX / 256, obj->target->part->homeY / 256 + 2,
                        obj->baseZ / 256, obj->sprite->oam.bits.flipX, 1);
    obj->child = child;
    obj_child_flags(obj, child, 1);
    SEND_SHOT(child, obj);
    child->timer = 8;
    child->state = glass_spout_rise;
    play_sound(0x8C, -1);
    obj->state = oucher_glass_spout_wait;
}

void glass_spout_rise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 1, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, 0x14F2);
        obj->handlers[CONTACT_JUMP] = glass_spout_jumped_low;
        effect_spawn_at(0xF16, BASE_PX(obj), obj);
        obj->state = glass_spout_grow;
    }
}

s32 glass_spout_jumped_low(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 contact = jump_contact_check(obj);

    if (contact == 0)
    {
        effect_spawn_at(0xF24, BASE_PX(obj), obj);
        actor_release(obj);
        obj->state = glass_spout_end;
    }
    return contact;
}

void glass_spout_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
        actor_release(obj);
}

void glass_spout_grow(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 2, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, 0x1509);
        obj->handlers[CONTACT_JUMP] = glass_spout_jumped_middle;
        obj->state = glass_spout_full;
    }
}

s32 glass_drop_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 slot = hammer_contact_check(obj, partner, kind);

    if (slot != 0)
        return slot;
    obj->state = glass_drop_burst;
    return 0;
}

/* The path is a parabola in x. */
void glass_drop_fall(struct Actor *obj)
{
    s32 dxPx;
    s32 drop;

    obj->sprite->rotation += 0x200;
    obj->posX -= 0xE6;
    dxPx = (obj->posX - obj->targetX) / 0x100;
    drop = (dxPx * dxPx) * 17;
    obj->posZ = obj->targetZ - drop;
    if (obj->posZ <= 2047)
    {
        effect_spawn_at(0xF08, BASE_PX(obj), obj);
        actor_release(obj);
    }
}

void oucher_glass_spout_wait(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void oucher_glass_drop_wait(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 oucher_glass_spout(struct Actor *obj)
{
    obj->state = oucher_glass_spout_start;
    return 1;
}

s32 oucher_glass_drop(struct Actor *obj)
{
    obj->state = oucher_glass_drop_start;
    return 1;
}

s32 glass_spout_jumped_middle(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 result = jump_contact_check(obj, partner, kind);

    if (result == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->state = glass_spout_end;
    }
    return result;
}

void glass_spout_full(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, 0x151D);
        obj->handlers[CONTACT_JUMP] = glass_spout_jumped_high;
        obj->state = glass_spout_end;
    }
}

void glass_drop_burst(struct Actor *obj)
{
    play_sound(SE_SHOT_BURST, -1);
    effect_spawn_at(0xEFF, BASE_PX(obj), obj);
    actor_release(obj);
}

void oucher_glass_spout_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = oucher_glass_spout_raise;
    }
}

void oucher_glass_drop_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = oucher_glass_drop_raise;
    }
}

s32 glass_spout_jumped_high(struct Actor *obj, struct Actor *other, s32 kind)
{
    return jump_contact_check(obj, other, kind);
}

void oucher_glass_spout_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        effect_spawn_at(0x230A, BASE_PX(obj), obj);
        obj->timer = 0x4A;
        play_sound(0x119, -1);
        obj->state = oucher_glass_spout_release;
    }
}
