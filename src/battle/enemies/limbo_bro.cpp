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

static void limbo_bro_light_prepare(struct Actor *obj);
static void limbo_bro_light_approach(struct Actor *obj);
static void limbo_bro_light_bend(struct Actor *obj);
static void limbo_bro_ram_come_back(struct Actor *obj);
static void limbo_bro_light_fall(struct Actor *obj);
static void limbo_bro_light_lie(struct Actor *obj);
static void limbo_bro_light_get_up(struct Actor *obj);
static void limbo_bro_light_arrive(struct Actor *obj);
static void limbo_bro_light_reach_up(struct Actor *obj);
static void limbo_bro_light_pull(struct Actor *obj);
static void limbo_bro_ram_prepare(struct Actor *obj);
static void limbo_bro_ram_approach(struct Actor *obj);
static void limbo_bro_ram_bend(struct Actor *obj);
static void limbo_bro_light_ignite(struct Actor *obj);
static void limbo_bro_light_end(struct Actor *obj);
static void limbo_bro_ram_fall(struct Actor *obj);
static void limbo_bro_ram_lie(struct Actor *obj);
static void limbo_bro_ram_get_up(struct Actor *obj);
static void limbo_bro_ram_arrive(struct Actor *obj);
static void limbo_bro_ram_wind_up(struct Actor *obj);
static void limbo_bro_ram_straighten(struct Actor *obj);
static void limbo_bro_ram_end(struct Actor *obj);
static s32 limbo_bro_ram_on_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static s32 contact_no_reaction(struct Actor *obj, struct Actor *partner, s32 face);

/* He limbos on to the end of the path. */
static void limbo_bro_start_limbo(struct Actor *obj)
{
    path_set_speed(obj, obj->work[LIMBO_SPEED]);
    sprite_set_action(obj, LIMBO_BRO_LIMBOS, SAME_SPRITE, 0);
    obj->sprite->animSpeed = obj->work[LIMBO_ANIM_SPEED];
    play_sound(SE_LIMBO, -1);
}

/* Where he falls over, his height is divided by 0x1000 instead of 0x100; it is 0 anyway. */
static void limbo_bro_light_limbo(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        struct ActorPart *ownerPart = obj->target->part;

        obj->drawDepth = obj->target->drawDepth - 1;

        if (obj->work[LIMBO_FALLS] != 0)
        {
            path_set_end(obj, TO_PIXELS(ownerPart->homeX) + 42, TO_PIXELS(ownerPart->homeY),
                         TO_PIXELS(ownerPart->homeZ) / 16, FIXED(1));
            obj->state = limbo_bro_light_fall;
        }
        else
        {
            path_set_end(obj, TO_PIXELS(ownerPart->homeX) + 34, TO_PIXELS(ownerPart->homeY),
                         TO_PIXELS(ownerPart->homeZ), FIXED(1));
            obj->state = limbo_bro_light_arrive;
        }

        limbo_bro_start_limbo(obj);
    }
}

static void limbo_bro_light_limbo_on(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        struct ActorPart *part = obj->target->part;

        path_set_end(obj, TO_PIXELS(part->homeX) + 34, TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ),
                     FIXED(1));
        limbo_bro_start_limbo(obj);

        obj->state = limbo_bro_light_arrive;
    }
}

/* The fire comes up under the bro before it can hurt him. */
static void limbo_bro_light_appear(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        struct Actor *target;
        struct Actor *child;
        s32 partKind;
        u32 fireSprite;

        sprite_set_action(obj, LIMBO_BRO_LOWERS_TORCH, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        target = obj->target;
        partKind = obj->part->id;
        fireSprite = FX_SPRITE_PURPLE_FIREBALL;

        if (partKind == ENEMY_LIMBO_BRO)
            fireSprite -= FX_SPRITE_PURPLE_FIREBALL - FX_SPRITE_FIREBALL_2;
        child = actor_spawn(obj->part, fireSprite, TO_PIXELS(target->posX), TO_PIXELS(target->posY), 0,
                            obj->sprite->flipX, 1);
        obj->child = child;
        sprite_set_action(child, LIMBO_FIRE_COMES_UP, SAME_SPRITE, 0);
        child->sprite->endMode = ANIM_HOLD_LAST;

        child->noShadow = 1;
        child->drawDepth = target->drawDepth - 1;

        obj->state = limbo_bro_light_ignite;
    }
}

/* While the fire burns it hurts the bro whenever he is on the ground. */
static void limbo_bro_light_burn(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (!target->hurt && target->posZ == 0)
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

        effect_spawn_at(effectId, TO_PIXELS(child->baseX), TO_PIXELS(child->baseY), TO_PIXELS(child->baseZ),
                        child);
        actor_release(child);
        sound_stop_song(SE_WHIRR);

        part = obj->part;
        path_set_end(obj, TO_PIXELS(part->homeX), TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ), FIXED(1));
        path_set_speed(obj, FIXED(3));
        play_sound(SE_ENEMY_WALK, -1);

        obj->state = limbo_bro_light_end;
    }
}

/* Limbo Bro limbos up to the bro and lights a fire under him with the torch: the bro has to jump. The way
 * there is the one of limbo_bro_ram_*. */
u32 limbo_bro_light_start(struct Actor *obj)
{
    obj->state = limbo_bro_light_prepare;
    return 1;
}

static void limbo_bro_light_prepare(struct Actor *obj)
{
    sprite_set_action(obj, LIMBO_BRO_SWINGS_TORCH, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = limbo_bro_light_approach;
}

static void limbo_bro_light_approach(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        struct ActorPart *part = obj->target->part;

        path_set_end(obj, TO_PIXELS(part->homeX) + 68, TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ),
                     FIXED(1));
        path_set_speed(obj, FIXED(2.5));
        sprite_set_action(obj, LIMBO_BRO_WALKS, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_WALK, -1);

        obj->state = limbo_bro_light_bend;
    }
}

static void limbo_bro_light_bend(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_BENDS_BACK, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        sound_stop_song(SE_ENEMY_WALK);
        obj->state = limbo_bro_light_limbo;
    }
}

/* He stops for a fall 42 pixels before the bro, or right before him (34 pixels). */
static void limbo_bro_ram_limbo(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        struct ActorPart *ownerPart = obj->target->part;

        obj->drawDepth = obj->target->drawDepth - 1;

        if (obj->work[LIMBO_FALLS] != 0)
        {
            path_set_end(obj, TO_PIXELS(ownerPart->homeX) + 42, TO_PIXELS(ownerPart->homeY),
                         TO_PIXELS(ownerPart->homeZ), FIXED(1));
            obj->state = limbo_bro_ram_fall;
        }
        else
        {
            path_set_end(obj, TO_PIXELS(ownerPart->homeX) + 34, TO_PIXELS(ownerPart->homeY),
                         TO_PIXELS(ownerPart->homeZ), FIXED(1));
            obj->state = limbo_bro_ram_arrive;
        }

        limbo_bro_start_limbo(obj);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = limbo_bro_ram_on_hammer;
    }
}

static void limbo_bro_ram_limbo_on(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        struct ActorPart *ownerPart = obj->target->part;

        path_set_end(obj, TO_PIXELS(ownerPart->homeX) + 34, TO_PIXELS(ownerPart->homeY),
                     TO_PIXELS(ownerPart->homeZ), FIXED(1));
        limbo_bro_start_limbo(obj);

        obj->state = limbo_bro_ram_arrive;
    }
}

static void limbo_bro_ram_dash(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        struct ActorPart *part = obj->target->part;

        path_set_end(obj, -32, TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ), FIXED(1));

        path_set_speed(obj, FIXED(3));
        sprite_set_action(obj, LIMBO_BRO_FLIES, SAME_SPRITE, 0);
        obj->drawDepth = obj->target->drawDepth - 1;
        actor_spawn_hitbox(obj, HITBOX_LIMBO_BRO_FLIES);
        obj->handlers[CONTACT_HAMMER] = contact_no_reaction;
        play_sound(SE_ENEMY_FIRE, -1);

        obj->state = limbo_bro_ram_come_back;
    }
}

/* He has left the screen on the left and comes back from the right. */
static void limbo_bro_ram_come_back(struct Actor *obj)
{
    if (!path_step(obj))
    {
        struct ActorPart *part;

        contact_list_remove(obj);
        sound_stop_song(SE_ENEMY_FIRE);

        part = obj->part;
        obj->baseX = obj->posX = PIXELS(256);
        obj->baseY = obj->posY = part->homeY;
        obj->baseZ = obj->posZ = part->homeZ;

        path_set_end(obj, TO_PIXELS(part->homeX), TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ), FIXED(1));
        path_set_speed(obj, FIXED(2));
        sprite_set_action(obj, LIMBO_BRO_LIMBOS, SAME_SPRITE, 0);
        obj->sprite->animSpeed = obj->work[LIMBO_ANIM_SPEED];

        obj->state = limbo_bro_ram_straighten;
    }
}

/* Limbo Bro limbos up to the bro and rams him: in his way to the left he can be hit with the hammer. With an
 * argument he falls over once on the way, which spoils the timing. */
u32 limbo_bro_ram_start(struct Actor *obj)
{
    obj->state = limbo_bro_ram_prepare;
    return 1;
}

static void limbo_bro_light_fall(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_FALLS_ON_HIS_BACK, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        sound_stop_song(SE_LIMBO);
        effect_spawn_at(EFFECT_LIMBO_BRO_FALL, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
        obj->state = limbo_bro_light_lie;
    }
}

static void limbo_bro_light_lie(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LIMBO_BRO_LIES, SAME_SPRITE, 0);
        path_set_frames(obj, 30);
        obj->state = limbo_bro_light_get_up;
    }
}

static void limbo_bro_light_get_up(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        sprite_set_action(obj, LIMBO_BRO_GETS_UP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = limbo_bro_light_limbo_on;
    }
}

static void limbo_bro_light_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_RAISES_TORCH, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        sound_stop_song(SE_LIMBO);
        obj->state = limbo_bro_light_reach_up;
    }
}

static void limbo_bro_light_reach_up(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->timer = 12;
        obj->state = limbo_bro_light_pull;
    }
}

static void limbo_bro_light_pull(struct Actor *obj)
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

static void limbo_bro_ram_prepare(struct Actor *obj)
{
    sprite_set_action(obj, LIMBO_BRO_SWINGS_TORCH, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = limbo_bro_ram_approach;
}

static void limbo_bro_ram_approach(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        struct ActorPart *part = obj->target->part;

        path_set_end(obj, TO_PIXELS(part->homeX) + 68, TO_PIXELS(part->homeY), TO_PIXELS(part->homeZ),
                     FIXED(1));
        path_set_speed(obj, FIXED(2.5));
        sprite_set_action(obj, LIMBO_BRO_WALKS, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_WALK, -1);

        obj->state = limbo_bro_ram_bend;
    }
}

static void limbo_bro_ram_bend(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_BENDS_BACK, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        sound_stop_song(SE_ENEMY_WALK);
        obj->state = limbo_bro_ram_limbo;
    }
}

static void limbo_bro_light_ignite(struct Actor *obj)
{
    if (obj->child->sprite->animDone)
    {
        sprite_set_action(obj->child, LIMBO_FIRE_BURNS, SAME_SPRITE, 0);
        path_set_frames(obj, 12);
        play_sound(SE_WHIRR, -1);
        obj->state = limbo_bro_light_burn;
    }
}

static void limbo_bro_light_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        sound_stop_song(SE_ENEMY_WALK);
        obj->state = NULL;
    }
}

static void limbo_bro_ram_fall(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_FALLS_ON_HIS_BACK, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        sound_stop_song(SE_LIMBO);
        effect_spawn_at(EFFECT_LIMBO_BRO_FALL, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
        obj->state = limbo_bro_ram_lie;
    }
}

static void limbo_bro_ram_lie(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LIMBO_BRO_LIES, SAME_SPRITE, 0);
        path_set_frames(obj, 30);
        obj->state = limbo_bro_ram_get_up;
    }
}

static void limbo_bro_ram_get_up(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        sprite_set_action(obj, LIMBO_BRO_GETS_UP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = limbo_bro_ram_limbo_on;
    }
}

static void limbo_bro_ram_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        obj->sprite->endMode = ANIM_HOLD_LAST;
        path_set_frames(obj, 40);
        sound_stop_song(SE_LIMBO);
        obj->state = limbo_bro_ram_wind_up;
    }
}

static void limbo_bro_ram_wind_up(struct Actor *obj)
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

static void limbo_bro_ram_straighten(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, LIMBO_BRO_STRAIGHTENS_UP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = limbo_bro_ram_end;
    }
}

static void limbo_bro_ram_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}

/* A hammer hits him: he goes on in his hurt pose, faster. */
static s32 limbo_bro_ram_on_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 contact = enemy_hit_by_hammer(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    path_set_speed(obj, FIXED(3));
    sprite_set_action(obj, LIMBO_BRO_IS_HIT, SAME_SPRITE, 0);
    obj->motionLeft = 0;

    return CONTACT_PARRIED;
}

/* A contact handler for attacks that a hammer can't stop. */
static s32 contact_no_reaction(struct Actor *obj, struct Actor *partner, s32 face)
{
    return CONTACT_IGNORED;
}
