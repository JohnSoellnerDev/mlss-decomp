/* Attacks of the Limbo Bro: he rams the hero, or lights a fire under him with his torch. */

#include "global.h"
#include "battle/actor.h"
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
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* a Limbo Bro */
enum LimboWork
{
    LIMBO_FALLS, /* once on his way */
    LIMBO_SPEED, /* while he limbos */
    LIMBO_ANIM_SPEED
};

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
#define ENEMY_LIMBO_BRO        0x3C /* ActorPart.id of the first kind; the fire of the other one is purple */

static void limbo_bro_light_prepare(Actor *obj);
static void limbo_bro_light_approach(Actor *obj);
static void limbo_bro_light_bend(Actor *obj);
static void limbo_bro_ram_come_back(Actor *obj);
static void limbo_bro_light_fall(Actor *obj);
static void limbo_bro_light_lie(Actor *obj);
static void limbo_bro_light_get_up(Actor *obj);
static void limbo_bro_light_arrive(Actor *obj);

static void limbo_bro_light_reach_up(Actor *obj);
static void limbo_bro_light_pull(Actor *obj);
static void limbo_bro_ram_prepare(Actor *obj);
static void limbo_bro_ram_approach(Actor *obj);
static void limbo_bro_ram_bend(Actor *obj);
static void limbo_bro_light_ignite(Actor *obj);
static void limbo_bro_light_end(Actor *obj);
static void limbo_bro_ram_fall(Actor *obj);

static void limbo_bro_ram_lie(Actor *obj);
static void limbo_bro_ram_get_up(Actor *obj);
static void limbo_bro_ram_arrive(Actor *obj);
static void limbo_bro_ram_wind_up(Actor *obj);
static void limbo_bro_ram_straighten(Actor *obj);
static void limbo_bro_ram_end(Actor *obj);
static s32 limbo_bro_ram_on_hammer(Actor *obj, Actor *partner, s32 face);
static s32 contact_no_reaction(Actor *obj, Actor *partner, s32 face);

/* He limbos on to the end of the path. */
static void limbo_bro_start_limbo(Actor *obj)
{
    path_set_speed(obj, obj->work[LIMBO_SPEED]);
    sprite_set_action(obj, LIMBO_BRO_LIMBOS, SAME_SPRITE, 0);
    obj->sprite->animSpeed = obj->work[LIMBO_ANIM_SPEED];
    play_sound(SE_LIMBO, -1);
}

/* ==========================================================================
 * Limbo Bro's fire under the bro
 * ========================================================================== */

/* Where he falls over, his height is divided by 0x1000 instead of 0x100; it is 0 anyway. */
static void limbo_bro_light_limbo(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        ActorPart *ownerPart = obj->target->part;

        obj->drawDepth = obj->target->drawDepth - 1;

        if (obj->work[LIMBO_FALLS] != 0)
        {
            path_set_end(obj, ownerPart->homeX / ONE_PIXEL + 42, ownerPart->homeY / ONE_PIXEL,
                         ownerPart->homeZ / ONE_PIXEL / 16, 0x100);
            obj->state = limbo_bro_light_fall;
        }
        else
        {
            path_set_end(obj, ownerPart->homeX / ONE_PIXEL + 34, ownerPart->homeY / ONE_PIXEL,
                         ownerPart->homeZ / ONE_PIXEL, 0x100);
            obj->state = limbo_bro_light_arrive;
        }

        limbo_bro_start_limbo(obj);
    }
}

static void limbo_bro_light_limbo_on(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        ActorPart *part = obj->target->part;

        path_set_end(obj, part->homeX / ONE_PIXEL + 34, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL,
                     0x100);
        limbo_bro_start_limbo(obj);
        obj->state = limbo_bro_light_arrive;
    }
}

/* The fire comes up under the bro before it can hurt him. */
static void limbo_bro_light_appear(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LIMBO_BRO_LOWERS_TORCH, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        Actor *target = obj->target;
        s32 partKind = obj->part->id;
        u32 fireSprite = FX_SPRITE_PURPLE_FIREBALL;

        if (partKind == ENEMY_LIMBO_BRO)
            fireSprite -= FX_SPRITE_PURPLE_FIREBALL - FX_SPRITE_FIREBALL_2;

        Actor *child = actor_spawn(obj->part, fireSprite, target->pos.x / ONE_PIXEL,
                                   target->pos.y / ONE_PIXEL, 0, obj->sprite->flipX, 1);
        obj->child = child;

        sprite_set_action(child, LIMBO_FIRE_COMES_UP, SAME_SPRITE, 0);
        child->sprite->endMode = ANIM_HOLD_LAST;
        child->noShadow = 1;
        child->drawDepth = target->drawDepth - 1;
        obj->state = limbo_bro_light_ignite;
    }
}

/* While the fire burns it hurts the bro whenever he is on the ground. */
static void limbo_bro_light_burn(Actor *obj)
{
    Actor *target = obj->target;

    if (!target->hurt && target->pos.z == 0)
        enemy_attack_hit(obj, target, FACE_UNKNOWN);

    if (!path_advance(obj))
    {
        Actor *child = obj->child;
        s32 kind = obj->part->id;
        u32 effectId = EFFECT_LIMBO_PURPLE_FIRE_OUT;

        if (kind == ENEMY_LIMBO_BRO)
            effectId -= EFFECT_LIMBO_PURPLE_FIRE_OUT - EFFECT_LIMBO_FIRE_OUT;

        effect_spawn_at(effectId, child->baseX / ONE_PIXEL, child->baseY / ONE_PIXEL,
                        child->baseZ / ONE_PIXEL, child);
        actor_release(child);
        sound_stop_song(SE_WHIRR);

        ActorPart *part = obj->part;
        path_set_end(obj, part->homeX / ONE_PIXEL, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL, 0x100);
        path_set_speed(obj, 0x300);
        play_sound(SE_ENEMY_WALK, -1);
        obj->state = limbo_bro_light_end;
    }
}

/* Limbo Bro limbos up to the bro and lights a fire under him with the torch: the bro has to jump. The way
 * there is the one of limbo_bro_ram_*. */
bool limbo_bro_light_start(Actor *obj)
{
    obj->state = limbo_bro_light_prepare;
    return true;
}

static void limbo_bro_light_prepare(Actor *obj)
{
    sprite_set_action(obj, LIMBO_BRO_SWINGS_TORCH, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = limbo_bro_light_approach;
}

static void limbo_bro_light_approach(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        ActorPart *part = obj->target->part;

        path_set_end(obj, part->homeX / ONE_PIXEL + 68, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL,
                     0x100);
        path_set_speed(obj, 0x280);
        sprite_set_action(obj, LIMBO_BRO_WALKS, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_WALK, -1);
        obj->state = limbo_bro_light_bend;
    }
}

static void limbo_bro_light_bend(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_BENDS_BACK, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        sound_stop_song(SE_ENEMY_WALK);
        obj->state = limbo_bro_light_limbo;
    }
}

/* ==========================================================================
 * Limbo Bro's ram across the screen
 * ========================================================================== */

/* He stops for a fall 42 pixels before the bro, or right before him (34 pixels). */
static void limbo_bro_ram_limbo(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        ActorPart *ownerPart = obj->target->part;

        obj->drawDepth = obj->target->drawDepth - 1;

        if (obj->work[LIMBO_FALLS] != 0)
        {
            path_set_end(obj, ownerPart->homeX / ONE_PIXEL + 42, ownerPart->homeY / ONE_PIXEL,
                         ownerPart->homeZ / ONE_PIXEL, 0x100);
            obj->state = limbo_bro_ram_fall;
        }
        else
        {
            path_set_end(obj, ownerPart->homeX / ONE_PIXEL + 34, ownerPart->homeY / ONE_PIXEL,
                         ownerPart->homeZ / ONE_PIXEL, 0x100);
            obj->state = limbo_bro_ram_arrive;
        }

        limbo_bro_start_limbo(obj);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = limbo_bro_ram_on_hammer;
    }
}

static void limbo_bro_ram_limbo_on(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        ActorPart *ownerPart = obj->target->part;

        path_set_end(obj, ownerPart->homeX / ONE_PIXEL + 34, ownerPart->homeY / ONE_PIXEL,
                     ownerPart->homeZ / ONE_PIXEL, 0x100);
        limbo_bro_start_limbo(obj);
        obj->state = limbo_bro_ram_arrive;
    }
}

static void limbo_bro_ram_dash(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        ActorPart *part = obj->target->part;

        path_set_end(obj, -32, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL, 0x100);
        path_set_speed(obj, 0x300);
        sprite_set_action(obj, LIMBO_BRO_FLIES, SAME_SPRITE, 0);
        obj->drawDepth = obj->target->drawDepth - 1;
        actor_spawn_hitbox(obj, HITBOX_LIMBO_BRO_FLIES);
        obj->handlers[CONTACT_HAMMER] = contact_no_reaction;
        play_sound(SE_ENEMY_FIRE, -1);

        obj->state = limbo_bro_ram_come_back;
    }
}

/* He has left the screen on the left and comes back from the right. */
static void limbo_bro_ram_come_back(Actor *obj)
{
    if (!path_step(obj))
    {
        contact_list_remove(obj);
        sound_stop_song(SE_ENEMY_FIRE);
        ActorPart *part = obj->part;

        obj->baseX = obj->pos.x = 256 * ONE_PIXEL;
        obj->baseY = obj->pos.y = part->homeY;
        obj->baseZ = obj->pos.z = part->homeZ;
        path_set_end(obj, part->homeX / ONE_PIXEL, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL, 0x100);
        path_set_speed(obj, 0x200);
        sprite_set_action(obj, LIMBO_BRO_LIMBOS, SAME_SPRITE, 0);
        obj->sprite->animSpeed = obj->work[LIMBO_ANIM_SPEED];
        obj->state = limbo_bro_ram_straighten;
    }
}

/* Limbo Bro limbos up to the bro and rams him: in his way to the left he can be hit with the hammer. With an
 * argument he falls over once on the way, which spoils the timing. */
bool limbo_bro_ram_start(Actor *obj)
{
    obj->state = limbo_bro_ram_prepare;
    return true;
}

static void limbo_bro_light_fall(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_FALLS_ON_HIS_BACK, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        sound_stop_song(SE_LIMBO);
        effect_spawn_at(EFFECT_LIMBO_BRO_FALL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = limbo_bro_light_lie;
    }
}

static void limbo_bro_light_lie(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LIMBO_BRO_LIES, SAME_SPRITE, 0);
        path_set_frames(obj, 30);
        obj->state = limbo_bro_light_get_up;
    }
}

static void limbo_bro_light_get_up(Actor *obj)
{
    if (!path_advance(obj))
    {
        sprite_set_action(obj, LIMBO_BRO_GETS_UP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = limbo_bro_light_limbo_on;
    }
}

static void limbo_bro_light_arrive(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_RAISES_TORCH, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        sound_stop_song(SE_LIMBO);
        obj->state = limbo_bro_light_reach_up;
    }
}

static void limbo_bro_light_reach_up(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->timer = 12;
        obj->state = limbo_bro_light_pull;
    }
}

static void limbo_bro_light_pull(Actor *obj)
{
    if (obj->timer != 0)
    {
        obj->timer--;
    }
    else
    {
        sprite_set_action(obj, LIMBO_BRO_HOLDS_TORCH, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = limbo_bro_light_appear;
    }
}

static void limbo_bro_ram_prepare(Actor *obj)
{
    sprite_set_action(obj, LIMBO_BRO_SWINGS_TORCH, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = limbo_bro_ram_approach;
}

static void limbo_bro_ram_approach(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        ActorPart *part = obj->target->part;

        path_set_end(obj, part->homeX / ONE_PIXEL + 68, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL,
                     0x100);
        path_set_speed(obj, 0x280);
        sprite_set_action(obj, LIMBO_BRO_WALKS, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_WALK, -1);
        obj->state = limbo_bro_ram_bend;
    }
}

static void limbo_bro_ram_bend(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_BENDS_BACK, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        sound_stop_song(SE_ENEMY_WALK);
        obj->state = limbo_bro_ram_limbo;
    }
}

static void limbo_bro_light_ignite(Actor *obj)
{
    if (obj->child->sprite->animDone)
    {
        sprite_set_action(obj->child, LIMBO_FIRE_BURNS, SAME_SPRITE, 0);
        path_set_frames(obj, 12);
        play_sound(SE_WHIRR, -1);
        obj->state = limbo_bro_light_burn;
    }
}

static void limbo_bro_light_end(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        sound_stop_song(SE_ENEMY_WALK);
        obj->state = NULL;
    }
}

static void limbo_bro_ram_fall(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_FALLS_ON_HIS_BACK, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        sound_stop_song(SE_LIMBO);
        effect_spawn_at(EFFECT_LIMBO_BRO_FALL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = limbo_bro_ram_lie;
    }
}

static void limbo_bro_ram_lie(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LIMBO_BRO_LIES, SAME_SPRITE, 0);
        path_set_frames(obj, 30);
        obj->state = limbo_bro_ram_get_up;
    }
}

static void limbo_bro_ram_get_up(Actor *obj)
{
    if (!path_advance(obj))
    {
        sprite_set_action(obj, LIMBO_BRO_GETS_UP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = limbo_bro_ram_limbo_on;
    }
}

static void limbo_bro_ram_arrive(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        obj->sprite->endMode = ANIM_HOLD_LAST;
        path_set_frames(obj, 40);
        sound_stop_song(SE_LIMBO);
        obj->state = limbo_bro_ram_wind_up;
    }
}

static void limbo_bro_ram_wind_up(Actor *obj)
{
    if (obj->sprite->frame == 1)
        obj->sprite->hold = 1;

    if (!path_advance(obj))
    {
        sprite_set_action(obj, LIMBO_BRO_LUNGES, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = limbo_bro_ram_dash;
    }
}

static void limbo_bro_ram_straighten(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_STRAIGHTENS_UP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = limbo_bro_ram_end;
    }
}

static void limbo_bro_ram_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}

/* ==========================================================================
 * The ram and a hammer hit
 * ========================================================================== */

/* A hammer hits him: he goes on in his hurt pose, faster. */
static s32 limbo_bro_ram_on_hammer(Actor *obj, Actor *partner, s32 face)
{
    s32 contact = enemy_hit_by_hammer(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    path_set_speed(obj, 0x300);
    sprite_set_action(obj, LIMBO_BRO_IS_HIT, SAME_SPRITE, 0);
    obj->motionLeft = 0;
    return CONTACT_PARRIED;
}

/* A contact handler for attacks that a hammer can't stop. */
static s32 contact_no_reaction(Actor *obj, Actor *partner, s32 face)
{
    return CONTACT_IGNORED;
}
