/* Attacks of the Chuck Guy: it rams the hero or stabs it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/damage.h"
#include "battle/enemies/chuck_guy.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum ChuckGuyAction
{
    CHUCK_GUY_STANDS = 0,
    CHUCK_GUY_HOPS = 2,
    CHUCK_GUY_WALKS = 3, /* up to the hero */
    CHUCK_GUY_TWIRLS_SPEAR = 4,
    CHUCK_GUY_LOWERS_HEAD = 5,
    CHUCK_GUY_RAMS = 6,

    CHUCK_GUY_TWIRLS_SPEAR_TO_STAB = 7, /* the same pictures as CHUCK_GUY_TWIRLS_SPEAR */
    CHUCK_GUY_READY_TO_STAB = 8,
    CHUCK_GUY_RUNS_TO_STAB = 9,
    CHUCK_GUY_STABS = 10,
    CHUCK_GUY_WALKS_HOME = 11,
    CHUCK_GUY_RAISES_HEAD = 12
};

/* work[CHARGE_VARIANT] */
enum ChuckGuyAttack
{
    CHUCK_GUY_ATTACK_RAM = 0,
    CHUCK_GUY_ATTACK_STAB = 1
};

/* Dust behind it */
#define EFFECT_CHUCK_GUY_RUN 0x1C81

/* Row of gLightShapePoints (actor_spawn_hitbox): the spear in CHUCK_GUY_STABS */
#define HITBOX_CHUCK_GUY_SPEAR 0x1608

static void chuck_guy_ram_return(struct Actor *obj);
static void chuck_guy_attack_start(struct Actor *obj);
static void chuck_guy_arrive(struct Actor *obj);
static void chuck_guy_wait(struct Actor *obj);
static void chuck_guy_set_off(struct Actor *obj);
static void chuck_guy_stab_run(struct Actor *obj);
static void chuck_guy_stab_end(struct Actor *obj);
static s32 chuck_guy_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
static void chuck_guy_ram_stop(struct Actor *obj);
static s32 chuck_guy_touch(struct Actor *obj, struct Actor *partner, s32 face);
static void chuck_guy_ram_end(struct Actor *obj);

/* Only the Chuck Guy that will ram hops (targetZ is its speed upwards); the other one waits for the end of
 * its picture. */
static void chuck_guy_hop_down(struct Actor *obj)
{
    if (obj->work[CHARGE_VARIANT] != CHUCK_GUY_ATTACK_RAM)
    {
        if (!obj->sprite->animDone)
            return;
    }
    else
    {
        obj->pos.z += obj->targetZ;
        obj->targetZ -= 0x80;
        if (obj->pos.z > 0)
            return;
        obj->pos.z = 0;
    }

    sprite_set_action(obj, CHUCK_GUY_WALKS, SAME_SPRITE, 0);

    obj->targetX = obj->target->part->homeX + 64 * ONE_PIXEL;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->pos.z;

    obj->arrived = 1;
    obj->motionSpeed = 0x199;
    obj->motionStart = 0;
    start_motion(obj);

    obj->timer = 0;
    obj->state = chuck_guy_arrive;

    if (obj->work[CHARGE_VARIANT] == CHUCK_GUY_ATTACK_RAM)
        play_sound(SE_ENEMY_RUN, -1);
    else
        play_sound(SE_ENEMY_RUN, -1);
}

static void chuck_guy_ram_run(struct Actor *obj)
{
    if ((++obj->timer) > 16)
    {
        effect_spawn_at(EFFECT_CHUCK_GUY_RUN, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 0;
    }

    obj->pos.x -= obj->work[CHARGE_SPEED];
    if (obj->pos.x / ONE_PIXEL <= -48)
    {
        contact_list_remove(obj);
        obj->pos.x = 256 * ONE_PIXEL;
        obj->pos.y = obj->part->homeY;
        obj->state = chuck_guy_ram_return;
    }
}

/* In again from the right. */
static void chuck_guy_ram_return(struct Actor *obj)
{
    if ((++obj->timer) > 16)
    {
        effect_spawn_at(EFFECT_CHUCK_GUY_RUN, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 0;
    }

    obj->pos.x -= obj->work[CHARGE_SPEED];
    if (obj->pos.x <= obj->part->homeX)
    {
        sound_stop_song(SE_ENEMY_ROLL);
        sprite_set_action(obj, CHUCK_GUY_RAISES_HEAD, SAME_SPRITE, 0);
        obj->state = chuck_guy_ram_end;
    }
}

u32 chuck_guy_ram(struct Actor *obj)
{
    obj->work[CHARGE_VARIANT] = CHUCK_GUY_ATTACK_RAM;
    if (obj->work[CHARGE_DELAY] == 0)
        obj->work[CHARGE_DELAY] = mt19937_next() % 30 + 48;

    obj->state = chuck_guy_attack_start;
    return 1;
}

/* The arguments: frames until it attacks (0: 48 to 77 by chance) and the speed. */
u32 chuck_guy_stab(struct Actor *obj)
{
    obj->work[CHARGE_VARIANT] = CHUCK_GUY_ATTACK_STAB;
    if (obj->work[CHARGE_DELAY] == 0)
        obj->work[CHARGE_DELAY] = mt19937_next() % 30 + 48;

    obj->state = chuck_guy_attack_start;
    return 1;
}

static void chuck_guy_attack_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, CHUCK_GUY_HOPS, SAME_SPRITE, 0);
        obj->targetZ = 3 * ONE_PIXEL;
        obj->state = chuck_guy_hop_down;
    }
}

static void chuck_guy_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work[CHARGE_VARIANT] == CHUCK_GUY_ATTACK_RAM)
        {
            sound_stop_song(SE_ENEMY_RUN);
            sprite_set_action(obj, CHUCK_GUY_TWIRLS_SPEAR, SAME_SPRITE, 0);
            obj->timer = obj->work[CHARGE_DELAY];
            play_sound(SE_WIND_UP, -1);
        }
        else
        {
            sound_stop_song(SE_ENEMY_RUN);
            sprite_set_action(obj, CHUCK_GUY_TWIRLS_SPEAR_TO_STAB, SAME_SPRITE, 0);
            obj->timer = obj->work[CHARGE_DELAY];
            play_sound(SE_WIND_UP, -1);
        }

        obj->state = chuck_guy_wait;
    }
}

static void chuck_guy_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        if (obj->work[CHARGE_VARIANT] == CHUCK_GUY_ATTACK_RAM)
            sprite_set_action(obj, CHUCK_GUY_LOWERS_HEAD, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, CHUCK_GUY_READY_TO_STAB, SAME_SPRITE, 0);

        obj->state = chuck_guy_set_off;
    }
}

static void chuck_guy_set_off(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[CHARGE_VARIANT] == CHUCK_GUY_ATTACK_RAM)
        {
            obj->timer = 0;
            sprite_set_action(obj, CHUCK_GUY_RAMS, SAME_SPRITE, 0);
            obj->state = chuck_guy_ram_run;
            contact_list_add_enemy(obj);
            obj->handlers[CONTACT_BODY] = chuck_guy_touch;
            obj->handlers[CONTACT_JUMP] = chuck_guy_hit_by_jump;
            play_sound(SE_ENEMY_ROLL, -1);
        }
        else
        {
            sprite_set_action(obj, CHUCK_GUY_RUNS_TO_STAB, SAME_SPRITE, 0);
            obj->state = chuck_guy_stab_run;
        }
    }
}

static void chuck_guy_stab_run(struct Actor *obj)
{
    s32 stopX;

    obj->pos.x -= obj->work[CHARGE_SPEED];
    stopX = obj->target->part->homeX + 22 * ONE_PIXEL;
    if (stopX >= obj->pos.x)
    {
        obj->pos.x = stopX;
        sprite_set_action(obj, CHUCK_GUY_STABS, SAME_SPRITE, 0);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_CHUCK_GUY_SPEAR);
        play_sound(SE_SWING, -1);

        obj->state = chuck_guy_stab_end;
    }
}

static void chuck_guy_stab_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CHUCK_GUY_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 chuck_guy_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = enemy_hit_by_jump(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    obj->state = chuck_guy_ram_stop;
    return CONTACT_PARRIED;
}

static void chuck_guy_ram_stop(struct Actor *obj)
{
    sound_stop_song(SE_ENEMY_ROLL);
    obj->state = enemy_go_home_when_there;
}

static s32 chuck_guy_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = chuck_guy_ram_run;
    return 0;
}

static void chuck_guy_ram_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CHUCK_GUY_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}
