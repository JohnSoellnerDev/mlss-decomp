/* Attack of the Koopalings: fireballs from their mouths that can be hit back. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/koopaling_fire.h"
#include "battle/enemies/koopalings.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* a Koopaling's fireball */
enum FireballWork
{
    FIREBALL_HEIGHT, /* pixels */
    FIREBALL_SPEED,  /* pixels per frame */
    FIREBALL_ARC_HEIGHT,
    FIREBALL_EFFECT_TIMER
};

/* All of them sparks */
enum KoopalingFireEffect
{
    EFFECT_KOOPALING_GATHERS_FIRE = 0x2622,
    EFFECT_KOOPALING_SPITS_FIRE = 0x263A,
    EFFECT_KOOPALING_FIRE_HITS = 0x2651,
    EFFECT_KOOPALING_BURNT = 0x2659 /* by his own fire */
};

static void koopaling_fireball_charge(struct Actor *obj);
static void koopaling_fireball_charging(struct Actor *obj);
static void koopaling_fireball_shoot(struct Actor *obj);
static void koopaling_fire_start(struct Actor *obj);
static void koopaling_fireball_end(struct Actor *obj);
static s32 koopaling_fire_touch(struct Actor *obj, struct Actor *partner, s32 face);
static s32 koopaling_fire_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face);
static void koopaling_fire_turn_back(struct Actor *obj);
static void koopaling_fire_fly(struct Actor *obj);
static void koopaling_fire_wait(struct Actor *obj);

/* The target is used for the mouth here, in pixels from the actor. */
static void koopaling_fireball_get_ready(struct Actor *obj)
{
    u32 type = obj->sprite->spriteId | ((obj->sprite->bank + 1) << 12);

    if (type == SPRITE_IGGY)
    {
        obj->targetX = -1;
        obj->targetY = 1;
        obj->targetZ = 24;
    }
    else if (type == SPRITE_LEMMY)
    {
        obj->targetX = -1;
        obj->targetY = 1;
        obj->targetZ = 19;
    }
    else if (type == SPRITE_LARRY)
    {
        obj->targetX = -3;
        obj->targetY = 1;
        obj->targetZ = 19;
    }
    else if (type == SPRITE_WENDY)
    {
        obj->targetX = -2;
        obj->targetY = 1;
        obj->targetZ = 26;
    }
    else if (type == SPRITE_ROY)
    {
        obj->targetX = -4;
        obj->targetY = 1;
        obj->targetZ = 22;
    }
    else if (type == SPRITE_MORTON)
    {
        obj->targetX = -3;
        obj->targetY = 1;
        obj->targetZ = 22;
    }
    else if (type == SPRITE_LUDWIG)
    {
        obj->targetX = -5;
        obj->targetY = 1;
        obj->targetZ = 21;
    }

    sprite_set_action(obj, KOOPALING_STANDS_STILL, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = koopaling_fireball_charge;
}

static void koopaling_fireball_charge(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        play_sound(SE_SPIN, -1);
        sprite_set_action(obj, KOOPALING_GATHERS_FIRE, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;

        if (obj->part->hp != 0)
        {
            obj->motionStart = DIV(PATH_END, 60);
            obj->progress = 0;
            obj->arrived = 0;
        }

        obj->work[FIREBALL_EFFECT_TIMER] = 0;
        obj->state = koopaling_fireball_charging;
    }
}

static void koopaling_fireball_charging(struct Actor *obj)
{
    path_advance_flagged(obj);
    obj->work[FIREBALL_EFFECT_TIMER] += 1;
    if (obj->work[FIREBALL_EFFECT_TIMER] > 12)
    {
        obj->work[FIREBALL_EFFECT_TIMER] = 0;
        effect_spawn_at(EFFECT_KOOPALING_GATHERS_FIRE, obj->pos.x / ONE_PIXEL + obj->targetX,
                        obj->pos.y / ONE_PIXEL + obj->targetY, obj->pos.z / ONE_PIXEL + obj->targetZ, obj);
    }

    if (obj->arrived)
    {
        play_sound(SE_ENEMY_SHOOT, -1);
        sprite_set_action(obj, KOOPALING_DRAWS_BREATH, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = koopaling_fireball_shoot;
    }
}

static void koopaling_fireball_shoot(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        struct Actor *shot;

        effect_spawn_at(EFFECT_KOOPALING_SPITS_FIRE, obj->pos.x / ONE_PIXEL + obj->targetX,
                        obj->pos.y / ONE_PIXEL + obj->targetY, obj->pos.z / ONE_PIXEL + obj->targetZ, obj);
        shot = actor_spawn_child(obj, SPRITE_KOOPALING_FIRE, NULL);
        shot->pos.x += obj->targetX * ONE_PIXEL;
        shot->pos.y += obj->targetY * ONE_PIXEL;
        shot->pos.z += obj->targetZ * ONE_PIXEL;
        shot->shadow = 2;
        shot->state = koopaling_fire_start;
        sprite_set_action(obj, KOOPALING_SPITS_FIRE, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = koopaling_fireball_end;
    }
}

static void koopaling_fire_start(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 hp = obj->part->hp;
    struct Actor *partner = obj->target;

    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = koopaling_fire_touch;
    obj->handlers[CONTACT_HAMMER] = koopaling_fire_hit_by_hammer;

    if (obj->part->hp != 0)
    {
        s32 height = obj->work[FIREBALL_HEIGHT];

        path_set_end(obj, partner->baseX / ONE_PIXEL, partner->baseY / ONE_PIXEL, height, -1);
        obj->arcHeight = obj->work[FIREBALL_ARC_HEIGHT];
        path_set_jump_speed(obj, obj->work[FIREBALL_SPEED] * ONE_PIXEL);
    }

    obj->state = koopaling_fire_fly;
}

static void koopaling_fire_fly_back(struct Actor *obj)
{
    struct Actor *koopaling = obj->target;

    path_step(obj);
    if (obj->arrived)
    {
        struct Actor *bro = obj->part->body.target;

        play_sound(SE_SHOT_BURST, -1);
        bro_attack_hit(bro, koopaling, 0, 0,
                       (bro->part->id != PART_ID_MARIO) ? HIT_LUIGI | HIT_HAMMER | HIT_COUNTER
                                                        : HIT_MARIO | HIT_HAMMER | HIT_COUNTER);
        koopaling->hitEffect = HIT_EFFECT_DEFAULT;
        effect_spawn_at(EFFECT_KOOPALING_BURNT, koopaling->pos.x / ONE_PIXEL, koopaling->pos.y / ONE_PIXEL,
                        koopaling->pos.z / ONE_PIXEL, koopaling);
        sprite_hide(obj->sprite);

        obj->state = koopaling_fire_wait;
    }
}

/* The arguments: height it goes for, speed and height of the arc. */
s32 koopaling_fireball(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = koopaling_fireball_get_ready;
    obj->motionSpeed = 0x100;

    return 1;
}

static void koopaling_fireball_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, KOOPALING_STANDS_AGAIN, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;

        obj->state = NULL;
    }
}

static s32 koopaling_fire_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 result = enemy_attack_hit(obj, partner, face);

    effect_spawn_at(EFFECT_KOOPALING_FIRE_HITS, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                    obj->pos.z / ONE_PIXEL, obj);
    actor_release(obj);
    return result;
}

static s32 koopaling_fire_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face)
{
    s32 contact = hammer_contact_check(obj, other, face);

    if (contact == CONTACT_PARRIED)
    {
        effect_spawn_at(EFFECT_SHOT_RETURNED, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL, obj);
        contact_list_remove(obj);
        obj->target = &obj->part->body;
        obj->state = koopaling_fire_turn_back;
    }

    return contact;
}

static void koopaling_fire_turn_back(struct Actor *obj)
{
    struct Actor *koopaling = obj->target;

    if (obj->part->hp != 0)
    {
        u16 height;

        path_set_end(obj, koopaling->baseX / ONE_PIXEL, koopaling->baseY / ONE_PIXEL, 16, -1);
        height = 16;
        obj->arcHeight = height;
        path_set_jump_speed(obj, 0x600);
    }

    obj->state = koopaling_fire_fly_back;
}

static void koopaling_fire_fly(struct Actor *obj)
{
    path_step(obj);
    if (obj->arrived)
        actor_release(obj);
}

static void koopaling_fire_wait(struct Actor *obj)
{
    if (obj->part->body.sprite->anim == KOOPALING_STANDS)
        actor_release(obj);
}
