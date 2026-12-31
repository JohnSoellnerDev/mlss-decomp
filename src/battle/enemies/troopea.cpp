/* Attacks of the Troopeas and Dry Bones (they run into the hero) and the Paratroopeas (they dive at it). */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/damage.h"
#include "battle/enemies/troopea.h"
#include "battle/enemies/unpacking.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum AmbushWork
{
    AMBUSH_MIN_WAIT, /* frames */
    AMBUSH_WAIT_RANGE,
    AMBUSH_DISTANCE /* how far from the hero it waits, in pixels */
};

/* Its wings beat in all of them. */
enum ParatroopeaAction
{
    PARATROOPEA_FLUTTERS = 0,
    PARATROOPEA_STARTS = 2,
    PARATROOPEA_RISES = 3,
    PARATROOPEA_DIVES = 4,
    PARATROOPEA_FLIES_HOME = 5
};

enum ParatroopeaSound
{
    SE_PARATROOPEA_DIVES = 0x111, /* until it is stopped */
    SE_PARATROOPEA_RISES = 0x112
};

static void troopea_charge_start(struct Actor *obj);
static void paratroopea_dive_fly(struct Actor *obj);
static void troopea_charge_arrive(struct Actor *obj);
static void troopea_charge_missed(struct Actor *obj);
static void troopea_charge_end(struct Actor *obj);
static s32 troopea_touch(struct Actor *obj, struct Actor *partner, s32 face);
static s32 troopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
static void paratroopea_dive_start(struct Actor *obj);
static void paratroopea_dive_rise(struct Actor *obj);
static void paratroopea_dive_hover(struct Actor *obj);
static void paratroopea_dive_end(struct Actor *obj);
static s32 paratroopea_touch(struct Actor *obj, struct Actor *partner, s32 face);
static s32 paratroopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);

static void troopea_charge_approach(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, TROOPEA_WALKS_UP, SAME_SPRITE, 0);

        obj->targetX = obj->target->part->homeX + obj->work[AMBUSH_DISTANCE] * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = troopea_charge_arrive;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

static void troopea_charge_run(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, TROOPEA_RUNS, SAME_SPRITE, 0);

        obj->targetX = obj->target->part->homeX + 8 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);

        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = troopea_touch;
        obj->handlers[CONTACT_JUMP] = troopea_hit_by_jump;
        obj->state = troopea_charge_missed;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

/* The arguments: shortest wait, how much longer it can be, and the distance from the hero in pixels. */
u32 troopea_charge(struct Actor *obj)
{
    obj->state = troopea_charge_start;
    return 1;
}

static void troopea_charge_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, TROOPEA_STARTS, SAME_SPRITE, 0);
        obj->state = troopea_charge_approach;
    }
}

static void paratroopea_dive_down(struct Actor *obj)
{
    s32 spanX;
    s32 spanY;
    s32 duration;
    s32 curve;

    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, PARATROOPEA_DIVES, SAME_SPRITE, 0);

        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;

        obj->dx = obj->baseX / ONE_PIXEL;
        obj->dy = obj->baseY / ONE_PIXEL;
        obj->dh = obj->baseZ / ONE_PIXEL;

        spanX = obj->targetX - obj->dx * ONE_PIXEL;
        spanY = obj->targetY - obj->dy * ONE_PIXEL;
        duration = gSqrt(spanX * spanX + spanY * spanY) / obj->work[FALL_SPEED];
        curve = obj->baseZ / (duration * duration);
        if (curve == 1)
            curve = 2;

        obj->work[ARC_CURVE] = curve;
        obj->work[ARC_FRAMES] = duration;
        obj->work[ARC_DX] = spanX;
        obj->work[ARC_DY] = spanY;
        obj->timer = 0;

        obj->hitOnce = 1;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = paratroopea_touch;
        obj->handlers[CONTACT_JUMP] = paratroopea_hit_by_jump;
        obj->state = paratroopea_dive_fly;
        play_sound(SE_PARATROOPEA_DIVES, -1);
    }
}

/* Down to the hero, up again and off the screen, then home from the right. */
static void paratroopea_dive_fly(struct Actor *obj)
{
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    obj->pos.z =
        ((obj->timer - obj->work[ARC_FRAMES]) * (obj->timer - obj->work[ARC_FRAMES])) * obj->work[ARC_CURVE];

    obj->timer++;
    if (obj->timer > obj->work[ARC_FRAMES] * 2)
    {
        contact_list_remove(obj);
        obj->pos.x = 256 * ONE_PIXEL;
        obj->pos.y = obj->part->homeY;
        obj->pos.z = obj->part->homeZ;

        sprite_set_action(obj, PARATROOPEA_FLIES_HOME, SAME_SPRITE, 0);

        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = paratroopea_dive_end;
        sound_stop_song(SE_PARATROOPEA_DIVES);
    }
}

u32 attack_skip(void)
{
    return 1;
}

static void troopea_charge_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        sprite_set_action(obj, TROOPEA_RUNS_ON_THE_SPOT, SAME_SPRITE, 0);
        obj->timer = obj->work[AMBUSH_MIN_WAIT] + mt19937_next() % obj->work[AMBUSH_WAIT_RANGE];
        obj->state = troopea_charge_run;
    }
}

static void troopea_charge_missed(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        obj->timer = 255;
        obj->state = troopea_charge_end;
    }
}

static void troopea_charge_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, TROOPEA_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 troopea_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    obj->state = enemy_go_home_when_there;

    return 0;
}

static s32 troopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_jump(obj, partner, face);
}

u32 paratroopea_dive(struct Actor *obj)
{
    obj->state = paratroopea_dive_start;
    return 1;
}

static void paratroopea_dive_start(struct Actor *obj)
{
    sprite_set_action(obj, PARATROOPEA_STARTS, SAME_SPRITE, 0);
    obj->state = paratroopea_dive_rise;
}

static void paratroopea_dive_rise(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PARATROOPEA_RISES, SAME_SPRITE, 0);

        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ + 128 * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = paratroopea_dive_hover;
        play_sound(SE_PARATROOPEA_RISES, -1);
    }
}

static void paratroopea_dive_hover(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 30;
        obj->state = paratroopea_dive_down;
    }
}

static void paratroopea_dive_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, PARATROOPEA_FLUTTERS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void paratroopea_dive_fall(struct Actor *obj)
{
    obj->pos.z -= 2 * ONE_PIXEL;
    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        obj->state = enemy_go_home_when_there;
    }
}

static s32 paratroopea_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = paratroopea_dive_fly;
    return 0;
}

static s32 paratroopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result;

    sound_stop_song(SE_PARATROOPEA_DIVES);
    result = enemy_hit_by_jump(obj, partner, face);
    if (result != 0)
        return result;

    obj->state = paratroopea_dive_fall;
    return CONTACT_PARRIED;
}
