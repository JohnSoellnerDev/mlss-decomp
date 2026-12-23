/* Attacks of the Troopeas and Dry Bones (they run into the hero) and the Paratroopeas (they dive at it). */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/damage.h"
#include "battle/enemies/troopea.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* The Dry Bones has the same ones. They only differ in the speed of the steps. */
enum TroopeaAction
{
    TROOPEA_STARTS = 2,
    TROOPEA_WALKS_UP = 3,
    TROOPEA_RUNS_ON_THE_SPOT = 4,
    TROOPEA_RUNS = 5,
    TROOPEA_WALKS_HOME = 6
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

void troopea_charge_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, TROOPEA_WALKS_UP, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(obj->work.ambush.distance), obj->target->part->homeY,
                obj->baseZ, 0x200);
        obj->state = troopea_charge_arrive;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

void troopea_charge_run(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, TROOPEA_RUNS, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(8), obj->target->part->homeY, obj->baseZ, 0x200);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = troopea_touch;
        obj->handlers[CONTACT_JUMP] = troopea_hit_by_jump;
        obj->state = troopea_charge_missed;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

void paratroopea_dive_down(struct Actor *obj)
{
    s32 spanX;
    s32 spanY;
    s32 duration;
    s32 curve;

    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, PARATROOPEA_DIVES, 0, 0);
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        ARC_FROM_BASE(obj);
        spanX = obj->targetX - PIXELS(obj->u.dx);
        spanY = obj->targetY - PIXELS(obj->dy);
        duration = SQRT(spanX * spanX + spanY * spanY) / obj->work.fall.speed;
        curve = obj->baseZ / (duration * duration);
        if (curve == 1)
            curve = 2;
        obj->work.arc.curve = curve;
        obj->work.arc.frames = duration;
        obj->work.arc.dx = spanX;
        obj->work.arc.dy = spanY;
        obj->timer = 0;
        obj->touchFlags.hitOnce = 1;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = paratroopea_touch;
        obj->handlers[CONTACT_JUMP] = paratroopea_hit_by_jump;
        obj->state = paratroopea_dive_fly;
        play_sound(SE_PARATROOPEA_DIVES, -1);
    }
}

/* Down to the hero, up again and off the screen, then home from the right. */
void paratroopea_dive_fly(struct Actor *obj)
{
    ARC_MOVE(obj, obj);
    obj->posZ =
        ((obj->timer - obj->work.arc.frames) * (obj->timer - obj->work.arc.frames)) * obj->work.arc.curve;
    obj->timer++;
    if (obj->timer > obj->work.arc.frames * 2)
    {
        contact_list_remove(obj);
        obj->posX = PIXELS(256);
        obj->posY = obj->part->homeY;
        obj->posZ = obj->part->homeZ;
        sprite_set_action(obj, PARATROOPEA_FLIES_HOME, 0, 0);
        MOVE_HOME(obj, 0x180);
        obj->state = paratroopea_dive_end;
        sound_stop_song(SE_PARATROOPEA_DIVES);
    }
}

s32 paratroopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result;

    sound_stop_song(SE_PARATROOPEA_DIVES);
    result = enemy_hit_by_jump(obj, partner, face);
    if (result != 0)
        return result;
    obj->state = paratroopea_dive_fall;
    return CONTACT_PARRIED;
}

s32 paratroopea_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = paratroopea_dive_fly;
    return 0;
}

void paratroopea_dive_fall(struct Actor *obj)
{
    obj->posZ -= PIXELS(2);
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        obj->state = enemy_go_home_when_there;
    }
}

void paratroopea_dive_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, PARATROOPEA_FLUTTERS, 0, 0);
        obj->state = NULL;
    }
}

u32 paratroopea_dive(struct Actor *obj)
{
    obj->state = paratroopea_dive_start;
    return 1;
}

s32 troopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_jump(obj, partner, face);
}

s32 troopea_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    obj->state = enemy_go_home_when_there;
    return 0;
}

void troopea_charge_missed(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        obj->timer = 0xFF;
        obj->state = troopea_charge_end;
    }
}

void troopea_charge_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        sprite_set_action(obj, TROOPEA_RUNS_ON_THE_SPOT, 0, 0);
        obj->timer = obj->work.ambush.minWait + mt19937_next() % obj->work.ambush.waitRange;
        obj->state = troopea_charge_run;
    }
}

u32 attack_skip(void)
{
    return 1;
}

/* The arguments: shortest wait, how much longer it can be, and the distance from the hero in pixels. */
u32 troopea_charge(struct Actor *obj)
{
    obj->state = troopea_charge_start;
    return 1;
}

void paratroopea_dive_start(struct Actor *obj)
{
    sprite_set_action(obj, PARATROOPEA_STARTS, 0, 0);
    obj->state = paratroopea_dive_rise;
}

void troopea_charge_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, TROOPEA_WALKS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void troopea_charge_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, TROOPEA_STARTS, 0, 0);
        obj->state = troopea_charge_approach;
    }
}

void paratroopea_dive_rise(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, PARATROOPEA_RISES, 0, 0);
        MOVE_TO(obj, obj->baseX, obj->baseY, obj->baseZ + PIXELS(128), 0x180);
        obj->state = paratroopea_dive_hover;
        play_sound(SE_PARATROOPEA_RISES, -1);
    }
}

void paratroopea_dive_hover(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 30;
        obj->state = paratroopea_dive_down;
    }
}
