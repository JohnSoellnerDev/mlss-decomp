/* Attacks of the two fish that hide in the sand ("????"): the Sand Cheep leaps, the Sharkbone bites. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/sand_cheep.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* work[PICK_VARIANT] */
enum SandFishKind
{
    SAND_FISH_CHEEP = 0,
    SAND_FISH_SHARKBONE = 1
};

/* Both of them show only a fin until they attack. */
enum SandFishAction
{
    SAND_FISH_SWIMS = 0,
    SAND_FISH_IS_HURT = 1,
    SAND_FISH_DIVES = 3, /* and comes up again */
    SAND_FISH_SWIMS_TO_HERO = 4,
    SAND_FISH_SINKS = 5,

    SAND_CHEEP_COMES_UP = 6,
    SAND_CHEEP_SWIMS_OFF = 7,

    SHARKBONE_COMES_OUT = 8, /* of the sand, and opens its jaws */
    SHARKBONE_HOLDS_JAWS_OPEN = 10,
    SHARKBONE_SNAPS = 11,
    SHARKBONE_HOLDS_JAWS_HALF_OPEN = 12,
    SHARKBONE_SINKS = 13 /* only the fin is left */
};

enum SandCheepLeapAction
{
    SAND_CHEEP_LEAPS = 0,
    SAND_CHEEP_LEAP_IS_HIT = 1
};

enum SandFishSprite
{
    SPRITE_SAND_CHEEP_LEAPS = 0x40F8 /* the whole fish */
};

enum SandFishEffect
{
    EFFECT_SAND_SPRAY = 0x1296,
    EFFECT_SHARKBONE_COMES_OUT = 0x129B /* the map shakes */
};

enum SandFishSound
{
    SE_SAND_CHEEP_DIVES_IN = 0x45 /* at the end of its leap */
};

enum SandFishHitbox
{
    HITBOX_SHARKBONE_SNAPS = 0x1471,
    HITBOX_SHARKBONE_JAWS = 0x1485
};

static void sand_cheep_leap_fly(struct Actor *obj);
static void sand_fish_start(struct Actor *obj);
static void sand_fish_arrive(struct Actor *obj);
static void sand_cheep_leap_land(struct Actor *obj);
static void sand_cheep_leap_sink(struct Actor *obj);
static void sand_cheep_leap_swim_off(struct Actor *obj);
static void sharkbone_bite_open(struct Actor *obj);
static void sharkbone_bite_snap(struct Actor *obj);
static void sharkbone_bite_hold(struct Actor *obj);
static void sharkbone_bite_close(struct Actor *obj);
static void sharkbone_bite_end(struct Actor *obj);
static s32 sharkbone_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
static void sharkbone_hit_wait(struct Actor *obj);
static s32 sand_cheep_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void sand_cheep_hit_wait(struct Actor *obj);

static void sand_fish_approach(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        struct Actor *target = obj->target;

        obj->targetX = target->part->homeX + 32 * ONE_PIXEL;
        obj->targetY = target->part->homeY + ONE_PIXEL;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, SAND_FISH_SWIMS_TO_HERO, SAME_SPRITE, 0);
        if (obj->work[PICK_VARIANT] == SAND_FISH_CHEEP)
            play_sound(SE_GROUND_WAVE, -1);
        else
            play_sound(SE_GROUND_WAVE, -1);

        obj->state = sand_fish_arrive;
    }
}

/* The leaping fish is an actor of its own; until it lands, the ripple waits off the screen. */
static void sand_fish_emerge(struct Actor *obj)
{
    struct Actor *child;
    s32 deltaX;
    s32 deltaY;
    s32 frames;
    s32 curve;

    if (obj->sprite->animDone)
    {
        if (obj->work[PICK_VARIANT] == SAND_FISH_CHEEP)
        {
            effect_spawn_at(EFFECT_SAND_SPRAY, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                            obj->baseZ / ONE_PIXEL, obj);

            child = actor_spawn(obj->part, SPRITE_SAND_CHEEP_LEAPS, obj->baseX / ONE_PIXEL,
                                obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
            obj->child = child;
            child->shadow = 1;

            child->hitOnce = obj->hitOnce;
            child->skipHurt = obj->skipHurt;
            child->onEnd = actor_end_attack;
            child->attack = obj->attack;
            child->target = obj->target;

            contact_list_add_enemy(child);

            child->handlers[CONTACT_HAMMER] = sand_cheep_hit_by_hammer;
            child->drawGroup = obj->drawGroup;
            child->pos.z = obj->pos.z + 8 * ONE_PIXEL;
            child->baseZ = child->pos.z;

            /* fly 64 px to the left, starting from its whole-pixel position */
            child->targetX = child->baseX - 64 * ONE_PIXEL;
            child->targetY = child->baseY;
            child->targetZ = child->baseZ;

            child->dx = child->baseX / ONE_PIXEL;
            child->dy = child->baseY / ONE_PIXEL;
            child->dh = child->baseZ / ONE_PIXEL;

            deltaX = child->targetX - child->dx * ONE_PIXEL;
            deltaY = child->targetY - child->dy * ONE_PIXEL;
            frames = gSqrt(deltaX * deltaX + deltaY * deltaY) / 307;

            /* height = 48 * ONE_PIXEL - curve * (t - frames / 2)^2 (sand_cheep_leap_fly) */
            curve = 48 * ONE_PIXEL / ((frames / 2) * (frames / 2));

            if (curve == 1)
                curve = 2;
            child->work[ARC_CURVE] = -curve;
            child->work[ARC_FRAMES] = frames;
            child->work[ARC_DX] = deltaX;
            child->work[ARC_DY] = deltaY;

            child->timer = 0;
            child->state = sand_cheep_leap_fly;

            /* spin speed: a quarter turn over the flight */
            child->targetZ = FULL_SPIN / 4 / frames;

            /* hide off the map until the child has landed */
            obj->targetX = obj->pos.x - 64 * ONE_PIXEL;
            obj->targetY = obj->pos.y;
            obj->pos.x = 256 * ONE_PIXEL;
            obj->baseX = 256 * ONE_PIXEL;
            obj->pos.y = 256 * ONE_PIXEL;
            obj->baseY = 256 * ONE_PIXEL;

            obj->state = sand_cheep_leap_land;
            play_sound(SE_ENEMY_SPIT, -1);
        }
        else
        {
            effect_spawn_at(EFFECT_SHARKBONE_COMES_OUT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                            obj->baseZ / ONE_PIXEL, obj);
            sprite_set_action(obj, SHARKBONE_COMES_OUT, SAME_SPRITE, 0);
            obj->state = sharkbone_bite_open;
            play_sound(SE_ENEMY_DIG, -1);
        }
    }
}

static void sand_cheep_leap_fly(struct Actor *obj)
{
    obj->sprite->rotation += obj->targetZ;

    s32 fromMiddle;

    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 48 * ONE_PIXEL + obj->dh * ONE_PIXEL;

    obj->timer++;

    if (obj->timer > obj->work[ARC_FRAMES])
    {
        play_sound(SE_SAND_CHEEP_DIVES_IN, -1);
        contact_list_remove(obj);
        actor_release(obj);
    }
}

u32 sand_cheep_leap(struct Actor *obj)
{
    obj->work[PICK_VARIANT] = SAND_FISH_CHEEP;
    obj->state = sand_fish_start;
    return 1;
}

u32 sharkbone_bite(struct Actor *obj)
{
    obj->work[PICK_VARIANT] = SAND_FISH_SHARKBONE;
    obj->state = sand_fish_start;
    return 1;
}

static void sand_fish_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, SAND_FISH_DIVES, SAME_SPRITE, 0);
        obj->state = sand_fish_approach;
    }
}

static void sand_fish_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, SAND_FISH_SINKS, SAME_SPRITE, 0);
        obj->state = sand_fish_emerge;
    }
}

static void sand_cheep_leap_land(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        obj->baseX = obj->pos.x = obj->targetX;
        obj->baseY = obj->pos.y = obj->targetY;
        effect_spawn_at(EFFECT_SAND_SPRAY, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL, obj);
        sprite_set_action(obj, SAND_CHEEP_COMES_UP, SAME_SPRITE, 0);

        obj->state = sand_cheep_leap_sink;
    }
}

static void sand_cheep_leap_sink(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SAND_CHEEP_SWIMS_OFF, SAME_SPRITE, 0);
        obj->state = sand_cheep_leap_swim_off;
    }
}

static void sand_cheep_leap_swim_off(struct Actor *obj)
{
    obj->pos.x -= 2 * ONE_PIXEL;
    if (obj->pos.x / ONE_PIXEL < -32)
    {
        obj->pos.x = 256 * ONE_PIXEL;
        obj->state = enemy_go_home_when_there;
    }
}

static void sharkbone_bite_open(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SHARKBONE_HOLDS_JAWS_OPEN, SAME_SPRITE, 0);
        obj->timer = 3;
        obj->state = sharkbone_bite_snap;
    }
}

static void sharkbone_bite_snap(struct Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, SHARKBONE_SNAPS, SAME_SPRITE, 0);
        actor_spawn_hitbox(obj, HITBOX_SHARKBONE_SNAPS);
        obj->handlers[CONTACT_JUMP] = sharkbone_hit_by_jump;
        play_sound(SE_ENEMY_STRIKE, -1);

        obj->state = sharkbone_bite_hold;
    }
}

static void sharkbone_bite_hold(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SHARKBONE_HOLDS_JAWS_HALF_OPEN, SAME_SPRITE, 0);
        actor_spawn_hitbox(obj, HITBOX_SHARKBONE_JAWS);
        obj->handlers[CONTACT_JUMP] = sharkbone_hit_by_jump;
        obj->timer = 3;

        obj->state = sharkbone_bite_close;
    }
}

static void sharkbone_bite_close(struct Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, SHARKBONE_SINKS, SAME_SPRITE, 0);
        obj->state = sharkbone_bite_end;
    }
}

static void sharkbone_bite_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SAND_FISH_SWIMS, SAME_SPRITE, 0);
        obj->state = enemy_go_home;
    }
}

static s32 sharkbone_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result = enemy_hit_by_jump(obj, partner, face);

    if (result == 0)
    {
        obj->state = sharkbone_hit_wait;
        obj->targetX = 16; /* frames */
    }

    return result;
}

static void sharkbone_hit_wait(struct Actor *obj)
{
    if (--obj->targetX <= 0)
    {
        sprite_set_action(obj, SAND_FISH_IS_HURT, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = sharkbone_bite_end;
    }
}

static s32 sand_cheep_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 status = hammer_contact_check(obj, partner, face);

    if (status != 0)
        return status;

    bro_attack_hit(partner, obj, obj->pos.x / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                   (partner->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, SAND_CHEEP_LEAP_IS_HIT, SAME_SPRITE, 0);
    obj->targetX = 30; /* frames */
    obj->state = sand_cheep_hit_wait;

    return CONTACT_PARRIED;
}

/* Defeated, or it falls on along its arc. */
static void sand_cheep_hit_wait(struct Actor *obj)
{
    if (--obj->targetX <= 0)
    {
        struct Actor *sub = &obj->part->body;

        sub->onEnd = actor_end_attack;
        sub->attack = obj->attack;
        obj->attack = NULL;

        if (sub->part->hp != 0)
        {
            sprite_set_action(obj, SAND_CHEEP_LEAPS, SAME_SPRITE, 0);
            obj->state = sand_cheep_leap_fly;
        }
        else
        {
            enemy_defeat(sub);
            actor_release(obj);
        }
    }
}
