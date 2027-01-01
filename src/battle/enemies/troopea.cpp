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

static void troopea_charge_start(Actor *obj);
static void paratroopea_dive_fly(Actor *obj);
static void troopea_charge_arrive(Actor *obj);
static void troopea_charge_missed(Actor *obj);
static void troopea_charge_end(Actor *obj);
static s32 troopea_touch(Actor *obj, Actor *partner, s32 face);
static s32 troopea_hit_by_jump(Actor *obj, Actor *partner, s32 face);

static void paratroopea_dive_start(Actor *obj);
static void paratroopea_dive_rise(Actor *obj);
static void paratroopea_dive_hover(Actor *obj);
static void paratroopea_dive_end(Actor *obj);
static s32 paratroopea_touch(Actor *obj, Actor *partner, s32 face);
static s32 paratroopea_hit_by_jump(Actor *obj, Actor *partner, s32 face);

static void troopea_charge_approach(Actor *obj)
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

static void troopea_charge_run(Actor *obj)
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
bool troopea_charge(Actor *obj)
{
    obj->state = troopea_charge_start;
    return true;
}

static void troopea_charge_start(Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, TROOPEA_STARTS, SAME_SPRITE, 0);
        obj->state = troopea_charge_approach;
    }
}

/* Paratroopea dives at the hero: when its timer runs out, it starts the flight to the hero's home place. */
static void paratroopea_dive_down(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        /* the dive starts: its picture changes to the dive */
        sprite_set_action(obj, PARATROOPEA_DIVES, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->dx = obj->baseX / ONE_PIXEL;
        obj->dy = obj->baseY / ONE_PIXEL;
        obj->dh = obj->baseZ / ONE_PIXEL;

        s32 spanX = obj->targetX - obj->dx * ONE_PIXEL;
        s32 spanY = obj->targetY - obj->dy * ONE_PIXEL;
        s32 duration = gSqrt(spanX * spanX + spanY * spanY) / obj->work[FALL_SPEED];
        s32 curve = obj->baseZ / (duration * duration);
        if (curve == 1)
            curve = 2;

        obj->work[ARC_CURVE] = curve;
        obj->work[ARC_FRAMES] = duration;
        obj->work[ARC_DX] = spanX;
        obj->work[ARC_DY] = spanY;
        obj->timer = 0;

        /* during the dive it hurts on touch, and it can be jumped on */
        obj->hitOnce = 1;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = paratroopea_touch;
        obj->handlers[CONTACT_JUMP] = paratroopea_hit_by_jump;
        obj->state = paratroopea_dive_fly;
        play_sound(SE_PARATROOPEA_DIVES, -1);
    }
}

/* Down to the hero, up again and off the screen, then home from the right. */
static void paratroopea_dive_fly(Actor *obj)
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

static void troopea_charge_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        sprite_set_action(obj, TROOPEA_RUNS_ON_THE_SPOT, SAME_SPRITE, 0);
        obj->timer = obj->work[AMBUSH_MIN_WAIT] + mt19937_next() % obj->work[AMBUSH_WAIT_RANGE];
        obj->state = troopea_charge_run;
    }
}

static void troopea_charge_missed(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        obj->timer = 255;
        obj->state = troopea_charge_end;
    }
}

static void troopea_charge_end(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, TROOPEA_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 troopea_touch(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    obj->state = enemy_go_home_when_there;
    return 0;
}

static s32 troopea_hit_by_jump(Actor *obj, Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_jump(obj, partner, face);
}

bool paratroopea_dive(Actor *obj)
{
    obj->state = paratroopea_dive_start;
    return true;
}

static void paratroopea_dive_start(Actor *obj)
{
    sprite_set_action(obj, PARATROOPEA_STARTS, SAME_SPRITE, 0);
    obj->state = paratroopea_dive_rise;
}

static void paratroopea_dive_rise(Actor *obj)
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

static void paratroopea_dive_hover(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 30;
        obj->state = paratroopea_dive_down;
    }
}

static void paratroopea_dive_end(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, PARATROOPEA_FLUTTERS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void paratroopea_dive_fall(Actor *obj)
{
    obj->pos.z -= 2 * ONE_PIXEL;

    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        obj->state = enemy_go_home_when_there;
    }
}

static s32 paratroopea_touch(Actor *obj, Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = paratroopea_dive_fly;
    return 0;
}

static s32 paratroopea_hit_by_jump(Actor *obj, Actor *partner, s32 face)
{
    u32 result;

    sound_stop_song(SE_PARATROOPEA_DIVES);
    result = enemy_hit_by_jump(obj, partner, face);
    if (result != 0)
        return result;

    obj->state = paratroopea_dive_fall;
    return CONTACT_PARRIED;
}
