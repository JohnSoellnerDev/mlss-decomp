/* Attacks of the Cheep Cheep and the Puffer-Cheep: they leap out of the water. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/enemies/cheep_cheep.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

#define SE_CHEEP_DASH 0xD8

/* The numbers of the leap: [0] Cheep Cheep, [1] Puffer-Cheep */
struct CheepLeapParams
{
    s32 dx; /* where it swims to, in pixels from the hero */
    s32 dy;
    s32 dh;
    s32 speed;
    s32 windUp; /* frames below the hero */
    s32 jumpHeight; /* in pixels above the hero's feet */
    s32 jumpSpeed;
    s32 topWait; /* frames at the top */
    s32 trailWait; /* frames between two pictures of its trail */
};

extern struct CheepLeapParams gCheepLeapParams[];

/* Every pick.duration frames, where it swims. */
void cheep_spawn_trail(struct Actor *obj)
{
    if (++obj->work.pick.frame >= obj->work.pick.duration)
    {
        obj->work.pick.frame = 0;
        if (obj->work.pick.variant == 0)
            effect_spawn_at(0x125C, BASE_PX(obj), obj);
        else
            effect_spawn_at(0x1274, BASE_PX(obj), obj);
    }
}

void cheep_leap_dive(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        if (obj->work.pick.variant == 0)
        {
            effect_spawn_at(0x1254, BASE_PX(obj), obj);
            play_sound(SE_WIND_UP, -1);
        }
        else
        {
            effect_spawn_at(0x126C, BASE_PX(obj), obj);
            play_sound(SE_WIND_UP, -1);
        }
        obj->state = cheep_leap_swim;
    }
}

void cheep_leap_swim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        s32 variant = obj->work.pick.variant;

        MOVE_TO(obj, obj->target->part->homeX + PIXELS(gCheepLeapParams[variant].dx),
                obj->target->part->homeY + PIXELS(gCheepLeapParams[variant].dy),
                obj->target->part->homeZ + PIXELS(gCheepLeapParams[variant].dh),
                gCheepLeapParams[variant].speed);
        sprite_set_action(obj, 3, 0, 0);
        obj->work.pick.frame = 0;
        obj->work.pick.duration = gCheepLeapParams[variant].trailWait;
        if (obj->work.pick.variant == 0)
            play_sound(SE_CHEEP_DASH, -1);
        else
            play_sound(SE_ENEMY_SWIM, -1);
        obj->state = cheep_leap_arrive;
    }
}

void cheep_leap_jump(struct Actor *obj)
{
    cheep_spawn_trail(obj);

    if (obj->sprite->flags.animDone)
    {
        s32 variant = obj->work.pick.variant;

        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ + PIXELS(gCheepLeapParams[variant].jumpHeight);
        obj->flags.absTarget = 1;
        obj->motionSpeed = gCheepLeapParams[variant].jumpSpeed;
        obj->motionStart = 0;
        start_motion(obj);
        contact_list_add_enemy(obj);
        sprite_set_action(obj, 6, 0, 0);
        obj->state = cheep_leap_top;
    }
}

void cheep_leap_top(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (obj->motionLeft == 0)
    {
        s32 variant = obj->work.pick.variant;

        obj->timer = gCheepLeapParams[variant].topWait;
        obj->state = cheep_leap_fall_back;
    }
}

void cheep_leap_arrive(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (obj->motionLeft == 0)
    {
        s32 paramIdx;

        sprite_set_action(obj, 4, 0, 0);
        paramIdx = obj->work.pick.variant;
        obj->timer = gCheepLeapParams[paramIdx].windUp;
        if (obj->work.pick.variant == 0)
        {
            sound_stop_song(SE_CHEEP_DASH);
            play_sound(SE_WIND_UP, -1);
        }
        else
        {
            sound_stop_song(SE_ENEMY_SWIM);
            play_sound(SE_WIND_UP, -1);
        }
        obj->state = cheep_leap_wind_up;
    }
}

/* The Puffer-Cheep does the same with its own numbers. */
s32 puffer_cheep_leap(struct Actor *obj)
{
    obj->work.pick.variant = 1;
    obj->state = cheep_leap_dive;
    return 1;
}

/* The Cheep Cheep's attack: dives, swims to the hero and leaps up from below. */
s32 cheep_cheep_leap(struct Actor *obj)
{
    obj->work.pick.variant = 0;
    obj->state = cheep_leap_dive;
    return 1;
}

void cheep_leap_fall_back(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void cheep_leap_wind_up(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = cheep_leap_jump;
    }
}
