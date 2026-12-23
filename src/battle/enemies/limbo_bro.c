/* Attacks of the Limbo Bro: it rams the hero, or lights its limbo stick. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/limbo_bro.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

#define SE_LIMBO 0x112

#define EFFECT_LIMBO_BRO_FALL 0x215C

/* Where he falls over, his height is divided by 0x1000 instead of 0x100; it is 0 anyway. */
void limbo_bro_light_limbo(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *ownerPart = obj->target->part;

        obj->drawDepth = obj->target->drawDepth - 1;
        if (obj->work.vars[0] != 0)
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
        path_set_speed(obj, obj->work.entrance.start);
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->animSpeed = obj->work.entrance.animSpeed;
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
        path_set_speed(obj, obj->work.entrance.start);
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->animSpeed = obj->work.entrance.animSpeed;
        play_sound(SE_LIMBO, -1);
        obj->state = limbo_bro_light_arrive;
    }
}

/* The light shows on the ground under the bro before it burns. */
void limbo_bro_light_appear(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct Actor *target;
        struct Actor *child;
        s32 partKind;
        u32 childKind;

        PLAY_ONCE(obj, 0x11);
        target = obj->target;
        partKind = obj->part->id;
        childKind = 0x40E1;
        if (partKind == 0x3C)
            childKind--;
        /* the target's position in pixels (8.8 fixed point, rounded toward zero) */
        child = actor_spawn(obj->part, childKind, TO_PIXELS(target->posX), TO_PIXELS(target->posY), 0,
                            obj->sprite->oam.flipX, 1);
        obj->child = child;
        sprite_set_action(child, 2, 0, 0);
        child->sprite->flags.mode = ANIM_HOLD_LAST;
        child->flags.noShadow = 1;
        child->drawDepth = target->drawDepth - 1;
        obj->state = limbo_bro_light_ignite;
    }
}

/* While the light burns it hurts the bro whenever he is on the ground. */
void limbo_bro_light_burn(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (!target->mode.hurt && target->posZ == 0)
        enemy_attack_hit(obj, target, 0xFF);
    if (!path_advance(obj))
    {
        struct Actor *child = obj->child;
        struct ActorPart *part;
        u32 effectId;
        s32 kind;

        kind = obj->part->id;
        effectId = 0x216E;
        if (kind == 0x3C)
            effectId -= 9;
        /* child base in pixels (8.8 fixed point, rounded toward zero) */
        effect_spawn_at(effectId, TO_PIXELS(child->baseX), TO_PIXELS(child->baseY), TO_PIXELS(child->baseZ),
                        child);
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
        if (obj->work.vars[0] != 0)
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
        path_set_speed(obj, obj->work.entrance.start);
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->animSpeed = obj->work.entrance.animSpeed;
        play_sound(SE_LIMBO, -1);
        contact_list_add_enemy(obj);
        obj->handlers[2] = limbo_bro_ram_on_hammer;
    }
}

void limbo_bro_ram_limbo_on(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct ActorPart *ownerPart = obj->target->part;

        path_set_end(obj, TO_PIXELS(ownerPart->homeX) + 0x22, TO_PIXELS(ownerPart->homeY),
                     TO_PIXELS(ownerPart->homeZ), 0x100);
        path_set_speed(obj, obj->work.entrance.start);
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->animSpeed = obj->work.entrance.animSpeed;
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
        sprite_set_action(obj, 0xC, 0, 0);
        obj->drawDepth = obj->target->drawDepth - 1;
        actor_spawn_hitbox(obj, 0x1830);
        obj->handlers[2] = contact_no_reaction;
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
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->animSpeed = obj->work.entrance.animSpeed;
        obj->state = limbo_bro_ram_straighten;
    }
}

/* A contact handler for attacks that a hammer can't stop. */
s32 contact_no_reaction(struct Actor *obj, struct Actor *partner, s32 kind)
{
    return -1;
}

/* A hammer hits him: he goes on in his hurt pose, faster. */
s32 limbo_bro_ram_on_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 slot = enemy_hit_by_hammer(obj, partner, kind);

    if (slot != 0)
        return slot;
    path_set_speed(obj, 0x300);
    sprite_set_action(obj, 1, 0, 0);
    obj->motionLeft = slot;
    return 0;
}

void limbo_bro_ram_straighten(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 8);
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
        PLAY_ONCE(obj, 6);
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
        sprite_set_action(obj->child, 0, 0, 0);
        path_set_frames(obj, 0xC);
        play_sound(SE_WHIRR, -1);
        obj->state = limbo_bro_light_burn;
    }
}

void limbo_bro_light_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 0xF);
        sound_stop_song(SE_LIMBO);
        obj->state = limbo_bro_light_reach_up;
    }
}

void limbo_bro_light_fall(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 6);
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

/* Limbo Bro limbos up to the bro and pulls a spotlight on him, which hurts who stands in it: the bro has to
 * jump. The way there is the one of limbo_bro_ram_*. */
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
        PLAY_ONCE(obj, 0xB);
        obj->state = limbo_bro_ram_dash;
    }
}

void limbo_bro_ram_lie(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xE, 0, 0);
        path_set_frames(obj, 0x1E);
        obj->state = limbo_bro_ram_get_up;
    }
}

void limbo_bro_ram_prepare(struct Actor *obj)
{
    PLAY_ONCE(obj, 2);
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
        sprite_set_action(obj, 0xE, 0, 0);
        path_set_frames(obj, 0x1E);
        obj->state = limbo_bro_light_get_up;
    }
}

void limbo_bro_light_prepare(struct Actor *obj)
{
    PLAY_ONCE(obj, 2);
    obj->state = limbo_bro_light_approach;
}

void limbo_bro_ram_get_up(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        PLAY_ONCE(obj, 7);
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
        sprite_set_action(obj, 3, 0, 0);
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
        PLAY_ONCE(obj, 0x10);
        obj->state = limbo_bro_light_appear;
    }
}

void limbo_bro_light_get_up(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        PLAY_ONCE(obj, 7);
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
        sprite_set_action(obj, 3, 0, 0);
        play_sound(SE_ENEMY_WALK, -1);
        obj->state = limbo_bro_light_bend;
    }
}

void limbo_bro_ram_bend(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 4);
        sound_stop_song(SE_ENEMY_WALK);
        obj->state = limbo_bro_ram_limbo;
    }
}

void limbo_bro_light_bend(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 4);
        sound_stop_song(SE_ENEMY_WALK);
        obj->state = limbo_bro_light_limbo;
    }
}
