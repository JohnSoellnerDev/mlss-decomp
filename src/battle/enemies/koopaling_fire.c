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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* All of them sparks */
enum KoopalingFireEffect
{
    EFFECT_KOOPALING_GATHERS_FIRE = 0x2622,
    EFFECT_KOOPALING_SPITS_FIRE = 0x263A,
    EFFECT_KOOPALING_FIRE_HITS = 0x2651,
    EFFECT_KOOPALING_BURNT = 0x2659 /* by his own fire */
};

/* Where the mouth is, in pixels from the Koopaling */
#define MOUTH_AT(obj, x, z) \
    {                       \
        (obj)->targetX = x; \
        (obj)->targetY = 1; \
        (obj)->targetZ = z; \
    }

/* The target is used for the mouth here, in pixels from the actor. */
void koopaling_fireball_get_ready(struct Actor *obj)
{
    u32 type = SPRITE_ID(obj->sprite);

    if (type == SPRITE_IGGY)
    {
        MOUTH_AT(obj, -1, 0x18);
    }
    else if (type == SPRITE_LEMMY)
    {
        MOUTH_AT(obj, -1, 0x13);
    }
    else if (type == SPRITE_LARRY)
    {
        MOUTH_AT(obj, -3, 0x13);
    }
    else if (type == SPRITE_WENDY)
    {
        MOUTH_AT(obj, -2, 0x1A);
    }
    else if (type == SPRITE_ROY)
    {
        MOUTH_AT(obj, -4, 0x16);
    }
    else if (type == SPRITE_MORTON)
    {
        MOUTH_AT(obj, -3, 0x16);
    }
    else if (type == SPRITE_LUDWIG)
    {
        MOUTH_AT(obj, -5, 0x15);
    }
    sprite_set_action(obj, KOOPALING_STANDS_STILL, 0, 0);

    obj->sprite->flags.mode = ANIM_HOLD_LAST;
    obj->state = koopaling_fireball_charge;
}

void koopaling_fireball_charge(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        play_sound(SE_SPIN, -1);
        PLAY_LOOP(obj, KOOPALING_GATHERS_FIRE);
        if (obj->part->hp != 0)
        {
            obj->motionStart = UDIV(PATH_END, 0x3C);
            obj->progress = 0;
            obj->flags.absTarget = 0;
        }
        obj->work.fireball.effectTimer = 0;
        obj->state = koopaling_fireball_charging;
    }
}

void koopaling_fireball_charging(struct Actor *obj)
{
    path_advance_flagged(obj);
    obj->work.fireball.effectTimer += 1;
    if (obj->work.fireball.effectTimer > 12)
    {
        obj->work.fireball.effectTimer = 0;
        effect_spawn_at(EFFECT_KOOPALING_GATHERS_FIRE, TO_PIXELS(obj->posX) + obj->targetX,
                        TO_PIXELS(obj->posY) + obj->targetY, TO_PIXELS(obj->posZ) + obj->targetZ, obj);
    }
    if (obj->flags.arrived)
    {
        play_sound(SE_ENEMY_SHOOT, -1);
        sprite_set_action(obj, KOOPALING_DRAWS_BREATH, 0, 0);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->state = koopaling_fireball_shoot;
    }
}

void koopaling_fireball_shoot(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct Actor *shot;

        effect_spawn_at(EFFECT_KOOPALING_SPITS_FIRE, TO_PIXELS(obj->posX) + obj->targetX,
                        TO_PIXELS(obj->posY) + obj->targetY, TO_PIXELS(obj->posZ) + obj->targetZ, obj);
        shot = actor_spawn_child(obj, SPRITE_KOOPALING_FIRE, NULL);
        shot->posX += PIXELS(obj->targetX);
        shot->posY += PIXELS(obj->targetY);
        shot->posZ += PIXELS(obj->targetZ);
        shot->showFlags.shadow = 2;
        shot->state = koopaling_fire_start;
        sprite_set_action(obj, KOOPALING_SPITS_FIRE, 0, 0);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        obj->state = koopaling_fireball_end;
    }
}

void koopaling_fire_start(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_BODY] = koopaling_fire_touch;
    obj->handlers[CONTACT_HAMMER] = koopaling_fire_hit_by_hammer;
    if (obj->part->hp != 0)
    {
        s32 height = obj->work.fireball.height;

        path_set_end(obj, TO_PIXELS(partner->baseX), TO_PIXELS(partner->baseY), height, -1);
        obj->arcHeight = obj->work.fireball.arcHeight;
        path_set_jump_speed(obj, PIXELS(obj->work.fireball.speed));
    }
    obj->state = koopaling_fire_fly;
}

void koopaling_fire_fly_back(struct Actor *obj)
{
    struct Actor *koopaling = obj->target;

    path_step(obj);
    if (obj->flags.arrived)
    {
        struct Actor *bro = obj->part->body.target;

        play_sound(SE_SHOT_BURST, -1);
        bro_attack_hit(bro, koopaling, 0, 0,
                       (bro->part->id != PART_ID_MARIO) ? HIT_LUIGI | HIT_HAMMER | HIT_COUNTER
                                                        : HIT_MARIO | HIT_HAMMER | HIT_COUNTER);
        koopaling->hitEffect = HIT_EFFECT_DEFAULT;
        effect_spawn_at(EFFECT_KOOPALING_BURNT, POS_PX(koopaling), koopaling);
        sprite_hide(obj->sprite);
        obj->state = koopaling_fire_wait;
    }
}

void koopaling_fire_wait(struct Actor *obj)
{
    if (obj->part->body.sprite->anim == KOOPALING_STANDS)
        actor_release(obj);
}

void koopaling_fire_fly(struct Actor *obj)
{
    path_step(obj);
    if (obj->flags.arrived)
        actor_release(obj);
}

s32 koopaling_fire_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face)
{
    s32 missed = hammer_contact_check(obj, other, face);

    if (missed == CONTACT_PARRIED)
    {
        effect_spawn_at(EFFECT_SHOT_RETURNED, POS_PX(obj), obj);
        contact_list_remove(obj);
        obj->target = &obj->part->body;
        obj->state = koopaling_fire_turn_back;
    }
    return missed;
}

s32 koopaling_fire_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 result = enemy_attack_hit(obj, partner, face);

    effect_spawn_at(EFFECT_KOOPALING_FIRE_HITS, POS_PX(obj), obj);
    actor_release(obj);
    return result;
}

void koopaling_fireball_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_LOOP(obj, KOOPALING_STANDS_AGAIN);
        obj->state = NULL;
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

void koopaling_fire_turn_back(struct Actor *obj)
{
    struct Actor *koopaling = obj->target;

    if (obj->part->hp != 0)
    {
        u16 height;

        path_set_end(obj, TO_PIXELS(koopaling->baseX), TO_PIXELS(koopaling->baseY), 0x10, -1);
        height = 0x10;
        obj->arcHeight = height;
        path_set_jump_speed(obj, 0x600);
    }
    obj->state = koopaling_fire_fly_back;
}
