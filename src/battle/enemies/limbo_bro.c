/* Attacks of the Limbo Bro: he rams the hero, or lights a fire under him with his torch. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/limbo_bro.h"
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum LimboBroAction
{
    LIMBO_BRO_IS_HIT = 1,
    LIMBO_BRO_SWINGS_TORCH = 2,
    LIMBO_BRO_WALKS = 3,
    LIMBO_BRO_BENDS_BACK = 4,
    LIMBO_BRO_LIMBOS = 5,
    LIMBO_BRO_FALLS_ON_HIS_BACK = 6,
    LIMBO_BRO_GETS_UP = 7,
    LIMBO_BRO_STRAIGHTENS_UP = 8,
    LIMBO_BRO_LUNGES = 11,
    LIMBO_BRO_FLIES = 12, /* head first */
    LIMBO_BRO_LIES = 14,
    LIMBO_BRO_RAISES_TORCH = 15,
    LIMBO_BRO_HOLDS_TORCH = 16,
    LIMBO_BRO_LOWERS_TORCH = 17
};

enum LimboFireAction
{
    LIMBO_FIRE_BURNS = 0,
    LIMBO_FIRE_COMES_UP = 2
};

#define SE_LIMBO 0x112

enum LimboBroEffect
{
    EFFECT_LIMBO_BRO_FALL = 0x215C, /* smoke */
    EFFECT_LIMBO_FIRE_OUT = 0x2165, /* it flies up */
    EFFECT_LIMBO_PURPLE_FIRE_OUT = 0x216E
};

#define HITBOX_LIMBO_BRO_FLIES 0x1830 /* row for actor_spawn_hitbox */

#define ENEMY_LIMBO_BRO 0x3C /* ActorPart.id of the first kind; the fire of the other one is purple */

/* Where he falls over, his height is divided by 0x1000 instead of 0x100; it is 0 anyway. */
void limbo_bro_light_limbo(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *ownerPart = obj->target->part;

        obj->drawDepth = obj->target->drawDepth - 1;
        if (obj->work.limbo.falls != 0)
        {
            path_set_end(obj, TO_PIXELS(ownerPart->homeX) + 0x2A, TO_PIXELS(ownerPart->homeY),
                         ownerPart->homeZ / 0x1000, 0x100);
            obj->state = limbo_bro_light_fall;
        }
        else
        {
            path_set_end(obj, TO_PIXELS(ownerPart->homeX) + 0x22, TO_PIXELS(ownerPart->homeY),
                         TO_PIXELS(ownerPart->homeZ), 0x100);
            obj->state = limbo_bro_light_arrive;
        }
        path_set_speed(obj, obj->work.limbo.speed);
        sprite_set_action(obj, LIMBO_BRO_LIMBOS, 0, 0);
        obj->sprite->animSpeed = obj->work.limbo.animSpeed;
        play_sound(SE_LIMBO, -1);
    }
}

void limbo_bro_light_limbo_on(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *part = obj->target->part;

        path_set_end(obj, TO_PIXELS(part->homeX) + 0x22, TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ),
                     0x100);
        path_set_speed(obj, obj->work.limbo.speed);
        sprite_set_action(obj, LIMBO_BRO_LIMBOS, 0, 0);
        obj->sprite->animSpeed = obj->work.limbo.animSpeed;
        play_sound(SE_LIMBO, -1);
        obj->state = limbo_bro_light_arrive;
    }
}

/* The fire comes up under the bro before it can hurt him. */
void limbo_bro_light_appear(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct Actor *target;
        struct Actor *child;
        s32 partKind;
        u32 fireSprite;

        PLAY_ONCE(obj, LIMBO_BRO_LOWERS_TORCH);
        target = obj->target;
        partKind = obj->part->id;
        fireSprite = FX_SPRITE_PURPLE_FIREBALL;
        if (partKind == ENEMY_LIMBO_BRO)
            fireSprite -= FX_SPRITE_PURPLE_FIREBALL - FX_SPRITE_FIREBALL_2;
        child = actor_spawn(obj->part, fireSprite, TO_PIXELS(target->posX), TO_PIXELS(target->posY), 0,
                            obj->sprite->oam.flipX, 1);
        obj->child = child;
        sprite_set_action(child, LIMBO_FIRE_COMES_UP, 0, 0);
        child->sprite->flags.mode = ANIM_HOLD_LAST;
        child->flags.noShadow = 1;
        child->drawDepth = target->drawDepth - 1;
        obj->state = limbo_bro_light_ignite;
    }
}

/* While the fire burns it hurts the bro whenever he is on the ground. */
void limbo_bro_light_burn(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (!target->mode.hurt && target->posZ == 0)
        enemy_attack_hit(obj, target, FACE_UNKNOWN);
    if (!path_advance(obj))
    {
        struct Actor *child = obj->child;
        struct ActorPart *part;
        u32 effectId;
        s32 kind;

        kind = obj->part->id;
        effectId = EFFECT_LIMBO_PURPLE_FIRE_OUT;
        if (kind == ENEMY_LIMBO_BRO)
            effectId -= EFFECT_LIMBO_PURPLE_FIRE_OUT - EFFECT_LIMBO_FIRE_OUT;
        effect_spawn_at(effectId, BASE_PX(child), child);
        actor_release(child);
        sound_stop_song(SE_WHIRR);
        part = obj->part;
        path_set_end(obj, HOME_PX(part), 0x100);
        path_set_speed(obj, 0x300);
        play_sound(SE_ENEMY_WALK, -1);
        obj->state = limbo_bro_light_end;
    }
}

/* He stops for a fall 0x2A px before the bro, or right before him (0x22 px). */
void limbo_bro_ram_limbo(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *ownerPart = obj->target->part;

        obj->drawDepth = obj->target->drawDepth - 1;
        if (obj->work.limbo.falls != 0)
        {
            path_set_end(obj, TO_PIXELS(ownerPart->homeX) + 0x2A, TO_PIXELS(ownerPart->homeY),
                         TO_PIXELS(ownerPart->homeZ), 0x100);
            obj->state = limbo_bro_ram_fall;
        }
        else
        {
            path_set_end(obj, TO_PIXELS(ownerPart->homeX) + 0x22, TO_PIXELS(ownerPart->homeY),
                         TO_PIXELS(ownerPart->homeZ), 0x100);
            obj->state = limbo_bro_ram_arrive;
        }
        path_set_speed(obj, obj->work.limbo.speed);
        sprite_set_action(obj, LIMBO_BRO_LIMBOS, 0, 0);
        obj->sprite->animSpeed = obj->work.limbo.animSpeed;
        play_sound(SE_LIMBO, -1);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = limbo_bro_ram_on_hammer;
    }
}

void limbo_bro_ram_limbo_on(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *ownerPart = obj->target->part;

        path_set_end(obj, TO_PIXELS(ownerPart->homeX) + 0x22, TO_PIXELS(ownerPart->homeY),
                     TO_PIXELS(ownerPart->homeZ), 0x100);
        path_set_speed(obj, obj->work.limbo.speed);
        sprite_set_action(obj, LIMBO_BRO_LIMBOS, 0, 0);
        obj->sprite->animSpeed = obj->work.limbo.animSpeed;
        play_sound(SE_LIMBO, -1);
        obj->state = limbo_bro_ram_arrive;
    }
}

static inline void place_left_targets(struct Actor *obj, s32 y, s32 z)
{
    path_set_end(obj, -0x20, y, z, 0x100);
}

void limbo_bro_ram_dash(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *part = obj->target->part;

        place_left_targets(obj, TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ));
        path_set_speed(obj, 0x300);
        sprite_set_action(obj, LIMBO_BRO_FLIES, 0, 0);
        obj->drawDepth = obj->target->drawDepth - 1;
        actor_spawn_hitbox(obj, HITBOX_LIMBO_BRO_FLIES);
        obj->handlers[CONTACT_HAMMER] = contact_no_reaction;
        play_sound(SE_ENEMY_FIRE, -1);
        obj->state = limbo_bro_ram_come_back;
    }
}

/* He has left the screen on the left and comes back from the right. */
void limbo_bro_ram_come_back(struct Actor *obj)
{
    if (!path_step(obj))
    {
        struct ActorPart *part;
        s32 fixed;
        s32 x;
        s32 y;

        contact_list_remove(obj);
        sound_stop_song(SE_ENEMY_FIRE);
        part = obj->part;
        obj->posX = PIXELS(256);
        obj->baseX = PIXELS(256);
        fixed = part->homeY;
        obj->posY = fixed;
        obj->baseY = fixed;
        fixed = part->homeZ;
        obj->posZ = fixed;
        obj->baseZ = fixed;
        /* the part's target in pixels (8.8 fixed point, rounded toward zero) */
        fixed = part->homeX;
        if (fixed < 0)
            fixed += 0xFF;
        x = fixed >> 8;
        fixed = part->homeY;
        if (fixed < 0)
            fixed += 0xFF;
        y = fixed >> 8;
        fixed = part->homeZ;
        if (fixed < 0)
            fixed += 0xFF;
        path_set_end(obj, x, y, fixed >> 8, 0x100);
        path_set_speed(obj, 0x200);
        sprite_set_action(obj, LIMBO_BRO_LIMBOS, 0, 0);
        obj->sprite->animSpeed = obj->work.limbo.animSpeed;
        obj->state = limbo_bro_ram_straighten;
    }
}

/* A contact handler for attacks that a hammer can't stop. */
s32 contact_no_reaction(struct Actor *obj, struct Actor *partner, s32 face)
{
    return CONTACT_IGNORED;
}

/* A hammer hits him: he goes on in his hurt pose, faster. */
s32 limbo_bro_ram_on_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 missed = enemy_hit_by_hammer(obj, partner, face);

    if (missed != 0)
        return missed;
    path_set_speed(obj, 0x300);
    sprite_set_action(obj, LIMBO_BRO_IS_HIT, 0, 0);
    obj->motionLeft = missed;
    return CONTACT_PARRIED;
}

void limbo_bro_ram_straighten(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, LIMBO_BRO_STRAIGHTENS_UP);
        obj->state = limbo_bro_ram_end;
    }
}

void limbo_bro_ram_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        path_set_frames(obj, 0x28);
        sound_stop_song(SE_LIMBO);
        obj->state = limbo_bro_ram_wind_up;
    }
}

void limbo_bro_ram_fall(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, LIMBO_BRO_FALLS_ON_HIS_BACK);
        sound_stop_song(SE_LIMBO);
        effect_spawn_at(EFFECT_LIMBO_BRO_FALL, BASE_PX(obj), obj);
        obj->state = limbo_bro_ram_lie;
    }
}

void limbo_bro_light_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        sound_stop_song(SE_ENEMY_WALK);
        obj->state = NULL;
    }
}

void limbo_bro_light_ignite(struct Actor *obj)
{
    if (obj->child->sprite->flags.animDone)
    {
        sprite_set_action(obj->child, LIMBO_FIRE_BURNS, 0, 0);
        path_set_frames(obj, 0xC);
        play_sound(SE_WHIRR, -1);
        obj->state = limbo_bro_light_burn;
    }
}

void limbo_bro_light_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, LIMBO_BRO_RAISES_TORCH);
        sound_stop_song(SE_LIMBO);
        obj->state = limbo_bro_light_reach_up;
    }
}

void limbo_bro_light_fall(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, LIMBO_BRO_FALLS_ON_HIS_BACK);
        sound_stop_song(SE_LIMBO);
        effect_spawn_at(EFFECT_LIMBO_BRO_FALL, BASE_PX(obj), obj);
        obj->state = limbo_bro_light_lie;
    }
}

/* Limbo Bro limbos up to the bro and rams him: in his way to the left he can be hit with the hammer. With an
 * argument he falls over once on the way, which spoils the timing. */
u32 limbo_bro_ram_start(struct Actor *obj)
{
    obj->state = limbo_bro_ram_prepare;
    return 1;
}

/* Limbo Bro limbos up to the bro and lights a fire under him with the torch: the bro has to jump. The way
 * there is the one of limbo_bro_ram_*. */
u32 limbo_bro_light_start(struct Actor *obj)
{
    obj->state = limbo_bro_light_prepare;
    return 1;
}

void limbo_bro_ram_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}

void limbo_bro_ram_wind_up(struct Actor *obj)
{
    if (obj->sprite->frame == 1)
        obj->sprite->flags.hold = 1;
    if (!path_advance(obj))
    {
        PLAY_ONCE(obj, LIMBO_BRO_LUNGES);
        obj->state = limbo_bro_ram_dash;
    }
}

void limbo_bro_ram_lie(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, LIMBO_BRO_LIES, 0, 0);
        path_set_frames(obj, 0x1E);
        obj->state = limbo_bro_ram_get_up;
    }
}

void limbo_bro_ram_prepare(struct Actor *obj)
{
    PLAY_ONCE(obj, LIMBO_BRO_SWINGS_TORCH);
    obj->state = limbo_bro_ram_approach;
}

void limbo_bro_light_reach_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->timer = 0xC;
        obj->state = limbo_bro_light_pull;
    }
}

void limbo_bro_light_lie(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, LIMBO_BRO_LIES, 0, 0);
        path_set_frames(obj, 0x1E);
        obj->state = limbo_bro_light_get_up;
    }
}

void limbo_bro_light_prepare(struct Actor *obj)
{
    PLAY_ONCE(obj, LIMBO_BRO_SWINGS_TORCH);
    obj->state = limbo_bro_light_approach;
}

void limbo_bro_ram_get_up(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        PLAY_ONCE(obj, LIMBO_BRO_GETS_UP);
        obj->state = limbo_bro_ram_limbo_on;
    }
}

void limbo_bro_ram_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *part = obj->target->part;

        path_set_end(obj, TO_PIXELS(part->homeX) + 0x44, TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ),
                     0x100);
        path_set_speed(obj, 0x280);
        sprite_set_action(obj, LIMBO_BRO_WALKS, 0, 0);
        play_sound(SE_ENEMY_WALK, -1);
        obj->state = limbo_bro_ram_bend;
    }
}

void limbo_bro_light_pull(struct Actor *obj)
{
    if (obj->timer != 0)
    {
        obj->timer--;
    }
    else
    {
        PLAY_ONCE(obj, LIMBO_BRO_HOLDS_TORCH);
        obj->state = limbo_bro_light_appear;
    }
}

void limbo_bro_light_get_up(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        PLAY_ONCE(obj, LIMBO_BRO_GETS_UP);
        obj->state = limbo_bro_light_limbo_on;
    }
}

void limbo_bro_light_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *part = obj->target->part;

        path_set_end(obj, TO_PIXELS(part->homeX) + 0x44, TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ),
                     0x100);
        path_set_speed(obj, 0x280);
        sprite_set_action(obj, LIMBO_BRO_WALKS, 0, 0);
        play_sound(SE_ENEMY_WALK, -1);
        obj->state = limbo_bro_light_bend;
    }
}

void limbo_bro_ram_bend(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, LIMBO_BRO_BENDS_BACK);
        sound_stop_song(SE_ENEMY_WALK);
        obj->state = limbo_bro_ram_limbo;
    }
}

void limbo_bro_light_bend(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, LIMBO_BRO_BENDS_BACK);
        sound_stop_song(SE_ENEMY_WALK);
        obj->state = limbo_bro_light_limbo;
    }
}
