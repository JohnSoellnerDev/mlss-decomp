/* Attacks of the Oucher Glass: one drops a ball of sand from above, the other lets a fist of sand
 * rise under the hero. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/oucher_glass.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum OucherGlassAction
{
    OUCHER_GLASS_STANDS = 0,
    OUCHER_GLASS_SHAKES = 2,
    OUCHER_GLASS_GATHERS_SAND = 3,
    OUCHER_GLASS_DROPS_SAND = 4
};

/* At first (0) only the ground stirs */
enum SandFistAction
{
    SAND_FIST_RISES = 1,
    SAND_FIST_STANDS = 2,
    SAND_FIST_SINKS = 3
};

#define SPRITE_SAND_FIST 0x40DD

enum OucherGlassEffect
{
    EFFECT_OUCHER_GLASS_GATHERS_SAND = 0xEDB,
    EFFECT_SAND_BALL_GROWS = 0xEEA, /* it gets dark meanwhile */
    EFFECT_SAND_BALL_BURSTS = 0xEFF,
    EFFECT_SAND_BALL_LANDS = 0xF08,
    EFFECT_SAND_FIST_RISES = 0xF16,         /* the map shakes */
    EFFECT_SAND_FIST_BURSTS = 0xF24,        /* jumped on before it is up */
    EFFECT_OUCHER_GLASS_CALLS_FIST = 0x230A /* only its colours */
};

/* Rows for actor_spawn_hitbox */
enum SandFistHitbox
{
    HITBOX_SAND_FIST_RISES = 0x14F2,
    HITBOX_SAND_FIST_STANDS = 0x1509,
    HITBOX_SAND_FIST_SINKS = 0x151D
};

static void oucher_glass_drop_release(struct Actor *obj);
static void oucher_glass_drop_start(struct Actor *obj);
static void glass_fist_rise(struct Actor *obj);
static void oucher_glass_fist_start(struct Actor *obj);
static void oucher_glass_fist_raise(struct Actor *obj);
static void oucher_glass_drop_wait(struct Actor *obj);
static void oucher_glass_fist_wait(struct Actor *obj);
static void glass_drop_fall(struct Actor *obj);
static s32 glass_drop_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void glass_drop_burst(struct Actor *obj);
static void glass_fist_grow(struct Actor *obj);
static void glass_fist_full(struct Actor *obj);
static void glass_fist_end(struct Actor *obj);
static s32 glass_fist_jumped_high(struct Actor *obj, struct Actor *other, s32 face);
static s32 glass_fist_jumped_middle(struct Actor *obj, struct Actor *partner, s32 face);
static s32 glass_fist_jumped_low(struct Actor *obj, struct Actor *partner, s32 face);

static void oucher_glass_drop_raise(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, OUCHER_GLASS_GATHERS_SAND, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_OUCHER_GLASS_GATHERS_SAND, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 74;
        effect_spawn_at(EFFECT_SAND_BALL_GROWS, obj->target->part->homeX / ONE_PIXEL + 48,
                        obj->target->part->homeY / ONE_PIXEL, obj->baseZ / ONE_PIXEL + 72, obj);
        obj->timer = 74;
        play_sound(SE_ENERGY_CHARGE, -1);

        obj->state = oucher_glass_drop_release;
    }
}

static void oucher_glass_drop_release(struct Actor *obj)
{
    struct Actor *child;

    if (--obj->timer > 0)
        return;

    sprite_set_action(obj, OUCHER_GLASS_DROPS_SAND, SAME_SPRITE, 0);

    child =
        actor_spawn(obj->part, FX_SPRITE_SAND_BALL, obj->target->part->homeX / ONE_PIXEL + 48,
                    obj->target->part->homeY / ONE_PIXEL, obj->baseZ / ONE_PIXEL + 72, obj->sprite->flipX, 1);
    obj->child = child;
    child->shadow = 2;

    child->hitOnce = obj->hitOnce;
    child->skipHurt = obj->skipHurt;
    child->onEnd = actor_end_attack;
    child->attack = obj->attack;
    child->target = obj->target;

    contact_list_add_enemy(child);

    child->handlers[CONTACT_HAMMER] = glass_drop_hit_by_hammer;

    child->targetX = child->baseX;
    child->targetZ = child->baseZ;
    child->state = glass_drop_fall;
    play_sound(SE_WHIRR, -1);

    obj->state = oucher_glass_drop_wait;
}

s32 oucher_glass_drop(struct Actor *obj)
{
    obj->state = oucher_glass_drop_start;
    return 1;
}

static void oucher_glass_drop_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, OUCHER_GLASS_SHAKES, SAME_SPRITE, 0);
        obj->state = oucher_glass_drop_raise;
    }
}

static void oucher_glass_fist_release(struct Actor *obj)
{
    struct Actor *child;

    if (--obj->timer > 0)
        return;

    child =
        actor_spawn(obj->part, SPRITE_SAND_FIST, obj->target->part->homeX / ONE_PIXEL,
                    obj->target->part->homeY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
    obj->child = child;
    child->shadow = 1;

    child->hitOnce = obj->hitOnce;
    child->skipHurt = obj->skipHurt;
    child->onEnd = actor_end_attack;
    child->attack = obj->attack;
    child->target = obj->target;

    contact_list_add_enemy(child);

    child->timer = 8;
    child->state = glass_fist_rise;
    play_sound(SE_QUAKE, -1);

    obj->state = oucher_glass_fist_wait;
}

static void glass_fist_rise(struct Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, SAND_FIST_RISES, SAME_SPRITE, 0);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_SAND_FIST_RISES);
        obj->handlers[CONTACT_JUMP] = glass_fist_jumped_low;
        effect_spawn_at(EFFECT_SAND_FIST_RISES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        obj->state = glass_fist_grow;
    }
}

s32 oucher_glass_fist(struct Actor *obj)
{
    obj->state = oucher_glass_fist_start;
    return 1;
}

static void oucher_glass_fist_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, OUCHER_GLASS_SHAKES, SAME_SPRITE, 0);
        obj->state = oucher_glass_fist_raise;
    }
}

static void oucher_glass_fist_raise(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, OUCHER_GLASS_GATHERS_SAND, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_OUCHER_GLASS_CALLS_FIST, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 74;
        play_sound(SE_VANISH, -1);

        obj->state = oucher_glass_fist_release;
    }
}

static void oucher_glass_drop_wait(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, OUCHER_GLASS_STANDS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void oucher_glass_fist_wait(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, OUCHER_GLASS_STANDS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* The path is a parabola in x. */
static void glass_drop_fall(struct Actor *obj)
{
    s32 dxPx;
    s32 drop;

    obj->sprite->rotation += 0x200;
    obj->pos.x -= 0xE6;
    dxPx = (obj->pos.x - obj->targetX) / ONE_PIXEL;
    drop = (dxPx * dxPx) * 17;

    obj->pos.z = obj->targetZ - drop;
    if (obj->pos.z < 8 * ONE_PIXEL)
    {
        effect_spawn_at(EFFECT_SAND_BALL_LANDS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        actor_release(obj);
    }
}

static s32 glass_drop_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    obj->state = glass_drop_burst;
    return CONTACT_PARRIED;
}

static void glass_drop_burst(struct Actor *obj)
{
    play_sound(SE_SHOT_BURST, -1);
    effect_spawn_at(EFFECT_SAND_BALL_BURSTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);
}

static void glass_fist_grow(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SAND_FIST_STANDS, SAME_SPRITE, 0);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_SAND_FIST_STANDS);
        obj->handlers[CONTACT_JUMP] = glass_fist_jumped_middle;
        obj->state = glass_fist_full;
    }
}

static void glass_fist_full(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SAND_FIST_SINKS, SAME_SPRITE, 0);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_SAND_FIST_SINKS);
        obj->handlers[CONTACT_JUMP] = glass_fist_jumped_high;
        obj->state = glass_fist_end;
    }
}

static void glass_fist_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_release(obj);
}

static s32 glass_fist_jumped_high(struct Actor *obj, struct Actor *other, s32 face)
{
    return jump_contact_check(obj, other, face);
}

static s32 glass_fist_jumped_middle(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 result = jump_contact_check(obj, partner, face);

    if (result == CONTACT_PARRIED)
    {
        sprite_set_action(obj, SAND_FIST_SINKS, SAME_SPRITE, 0);
        obj->state = glass_fist_end;
    }

    return result;
}

static s32 glass_fist_jumped_low(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = jump_contact_check(obj, partner, face);

    if (contact == CONTACT_PARRIED)
    {
        effect_spawn_at(EFFECT_SAND_FIST_BURSTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        actor_release(obj);
        obj->state = glass_fist_end;
    }

    return contact;
}
