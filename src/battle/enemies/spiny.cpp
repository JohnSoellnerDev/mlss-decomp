/* Attacks of the Spiny: it rolls at the hero or charges. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/spiny.h"
#include "battle/enemies/unpacking.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum SpinyAction
{
    SPINY_WALKS = 2,
    SPINY_CURLS_UP = 3,
    SPINY_SPINS = 4, /* on the spot */
    SPINY_ROLLS = 5,
    SPINY_UNCURLS = 6, /* and stands again */
    SPINY_RUNS_ON_THE_SPOT = 7,
    SPINY_GETS_SET = 8,
    SPINY_CHARGES = 9
};

static void spiny_roll_running(struct Actor *obj);
static void spiny_charge_back_off(struct Actor *obj);
static void spiny_roll_start(struct Actor *obj);
static void spiny_roll_approach(struct Actor *obj);
static void spiny_roll_stop(struct Actor *obj);
static void spiny_roll_curl_up(struct Actor *obj);
static void spiny_roll_bounce_back(struct Actor *obj);
static void spiny_roll_go_home(struct Actor *obj);
static void spiny_roll_end(struct Actor *obj);
static void spiny_charge_start(struct Actor *obj);
static void spiny_charge_approach(struct Actor *obj);
static void spiny_charge_aim(struct Actor *obj);
static void spiny_charge_get_set(struct Actor *obj);
static s32 spiny_charge_touch(struct Actor *obj, struct Actor *partner, s32 face);
static void spiny_charge_end(struct Actor *obj);

/* It is thrown like a ball that comes to a halt and rolls back: the speed falls from 0x200 to -0x200, just so
 * that the distance is a little more than that to the hero. */
static void spiny_roll_run(struct Actor *obj)
{
    struct ActorPart *ownerData;
    s32 quarterX;
    s32 quarterY;
    s32 quarterH;
    s32 quarterDist;
    s32 span;

    if (--obj->timer < 0)
    {
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;

        ownerData = obj->target->part;
        quarterX = (ownerData->homeX - obj->baseX) / 4;
        quarterY = (ownerData->homeY - obj->baseY) / 4;
        quarterH = (ownerData->homeZ - obj->baseZ) / 4;
        quarterDist = SQRT(quarterX * quarterX + quarterY * quarterY + quarterH * quarterH);
        span = quarterDist * 8 + (obj->dx = FIXED(2));

        obj->dy = DIV((span >> 1) - 4 * 256 * 256, span);
        obj->onHit = spiny_roll_bounce_back;
        sprite_set_action(obj, SPINY_ROLLS, SAME_SPRITE, 0);

        obj->state = spiny_roll_running;
    }
}

static void spiny_roll_running(struct Actor *obj)
{
    s16 x;
    s16 y;
    s16 h;

    obj->dx += obj->dy;
    set_velocity_3d(&x, &y, &h, obj->target->part->homeX - obj->targetX,
                    obj->target->part->homeY - obj->targetY, obj->target->part->homeZ - obj->targetZ,
                    obj->dx);
    obj->posX = obj->baseX + x;
    obj->posY = obj->baseY + y;
    obj->posZ = obj->baseZ + h;

    if (obj->dx <= -FIXED(2))
    {
        sprite_set_action(obj, SPINY_UNCURLS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = spiny_roll_go_home;
    }
}

static void spiny_charge_run(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = spiny_charge_touch;

        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(2);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, SPINY_CHARGES, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_RUN, -1);
        obj->timer = 2;

        obj->state = spiny_charge_back_off;
    }
}

static void spiny_charge_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer < 0)
    {
        contact_list_remove(obj);
        sound_stop_song(SE_ENEMY_RUN);

        obj->targetX = obj->target->part->homeX + PIXELS(52);
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(6);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, SPINY_WALKS, SAME_SPRITE, 0);

        obj->state = spiny_charge_end;
    }
}

u32 spiny_random(struct Actor *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
        obj->state = spiny_roll_start;
    else
        obj->state = spiny_charge_start;

    return 1;
}

u32 spiny_roll(struct Actor *obj)
{
    obj->state = spiny_roll_start;
    return 1;
}

static void spiny_roll_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = spiny_roll_approach;
}

static void spiny_roll_approach(struct Actor *obj)
{
    obj->targetX = obj->target->part->homeX + PIXELS(32);
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->target->part->homeZ;

    obj->arrived = 1;
    obj->motionSpeed = FIXED(4);
    obj->motionStart = 0;
    start_motion(obj);

    play_sound(SE_ENEMY_RUN, -1);
    sprite_set_action(obj, SPINY_WALKS, SAME_SPRITE, 0);
    obj->state = spiny_roll_stop;
}

static void spiny_roll_stop(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, SPINY_CURLS_UP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        contact_list_add_enemy(obj);
        obj->state = spiny_roll_curl_up;
    }
}

static void spiny_roll_curl_up(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SPINY_SPINS, SAME_SPRITE, 0);
        play_sound(SE_LIFT_OFF, -1);
        obj->timer = 32;
        obj->state = spiny_roll_run;
    }
}

u32 spiny_charge(struct Actor *obj)
{
    obj->state = spiny_charge_start;
    return 1;
}

static void spiny_roll_bounce_back(struct Actor *obj)
{
    obj->dx = -100;
    obj->state = spiny_roll_running;
}

static void spiny_roll_go_home(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        contact_list_remove(obj);

        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(6);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, SPINY_WALKS, SAME_SPRITE, 0);
        obj->state = spiny_roll_end;
    }
}

static void spiny_roll_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_end_attack(obj);
}

static void spiny_charge_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = spiny_charge_approach;
}

static void spiny_charge_approach(struct Actor *obj)
{
    obj->targetX = obj->target->part->homeX + PIXELS(52);
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->target->part->homeZ;

    obj->arrived = 1;
    obj->motionSpeed = FIXED(4);
    obj->motionStart = 0;
    start_motion(obj);

    obj->state = spiny_charge_aim;
}

static void spiny_charge_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, SPINY_RUNS_ON_THE_SPOT, SAME_SPRITE, 0);
        obj->timer = 32;
        obj->state = spiny_charge_get_set;
    }
}

static void spiny_charge_get_set(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, SPINY_GETS_SET, SAME_SPRITE, 0);
        obj->state = spiny_charge_run;
    }
}

static s32 spiny_charge_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result = enemy_attack_hit(obj, partner, face);

    sound_stop_song(SE_ENEMY_RUN);
    return result;
}

static void spiny_charge_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        obj->state = enemy_go_home_when_there;
}
