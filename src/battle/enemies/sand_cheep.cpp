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

        obj->targetX = target->part->homeX + PIXELS(32);
        obj->targetY = target->part->homeY + ONE_PIXEL;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(1);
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
            effect_spawn_at(EFFECT_SAND_SPRAY, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ), obj);

            child = actor_spawn(obj->part, SPRITE_SAND_CHEEP_LEAPS, TO_PIXELS(obj->baseX),
                                TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ), obj->sprite->flipX, 1);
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
            child->posZ = obj->posZ + PIXELS(8);
            child->baseZ = child->posZ;

            /* fly 64 px to the left, starting from its whole-pixel position */
            child->targetX = child->baseX - PIXELS(64);
            child->targetY = child->baseY;
            child->targetZ = child->baseZ;

            child->dx = TO_PIXELS(child->baseX);
            child->dy = TO_PIXELS(child->baseY);
            child->dh = TO_PIXELS(child->baseZ);

            deltaX = child->targetX - PIXELS(child->dx);
            deltaY = child->targetY - PIXELS(child->dy);
            frames = SQRT(deltaX * deltaX + deltaY * deltaY) / 307;

            /* height = PIXELS(48) - curve * (t - frames / 2)^2 (sand_cheep_leap_fly) */
            curve = PIXELS(48) / ((frames / 2) * (frames / 2));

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
            obj->targetX = obj->posX - PIXELS(64);
            obj->targetY = obj->posY;
            obj->posX = PIXELS(256);
            obj->baseX = PIXELS(256);
            obj->posY = PIXELS(256);
            obj->baseY = PIXELS(256);

            obj->state = sand_cheep_leap_land;
            play_sound(SE_ENEMY_SPIT, -1);
        }
        else
        {
            effect_spawn_at(EFFECT_SHARKBONE_COMES_OUT, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ), obj);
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

    obj->posX = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + PIXELS(obj->dx);
    obj->posY = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + PIXELS(obj->dy);

    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->posZ = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + PIXELS(48) + PIXELS(obj->dh);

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
        obj->baseX = obj->posX = obj->targetX;
        obj->baseY = obj->posY = obj->targetY;
        effect_spawn_at(EFFECT_SAND_SPRAY, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ), obj);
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
    obj->posX -= PIXELS(2);
    if (TO_PIXELS(obj->posX) < -32)
    {
        obj->posX = PIXELS(256);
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

    bro_attack_hit(partner, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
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
