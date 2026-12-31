/* Attacks of the Cheep Cheep and the Puffer-Cheep: they leap out of the water. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/enemies/cheep_cheep.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

#define SE_CHEEP_DASH 0xD8

/* work[PICK_VARIANT] */
enum CheepKind
{
    CHEEP_CHEEP = 0,
    PUFFER_CHEEP = 1
};

/* Actions of both: the same strokes of the fins at different speeds */
enum CheepAction
{
    CHEEP_DIVES = 2,
    CHEEP_SWIMS = 3,
    CHEEP_WINDS_UP = 4,
    CHEEP_TAKES_OFF = 5,
    CHEEP_LEAPS = 6,
    CHEEP_FALLS_BACK = 7
};

enum CheepEffect
{
    EFFECT_CHEEP_CHEEP_DIVES = 0x1254, /* bubbles */
    EFFECT_CHEEP_CHEEP_TRAIL = 0x125C, /* one bubble */
    EFFECT_PUFFER_CHEEP_DIVES = 0x126C,
    EFFECT_PUFFER_CHEEP_TRAIL = 0x1274
};

/* The numbers of the leap by enum CheepKind */
struct CheepLeapParams
{
    s32 dx; /* where it swims to, in pixels from the hero */
    s32 dy;
    s32 dh;
    s32 speed;
    s32 windUp;     /* frames below the hero */
    s32 jumpHeight; /* in pixels above the hero's feet */
    s32 jumpSpeed;
    s32 topWait;   /* frames at the top */
    s32 trailWait; /* frames between two pictures of its trail */
};

extern struct CheepLeapParams gCheepLeapParams[];

static void cheep_leap_swim(struct Actor *obj);
static void cheep_leap_arrive(struct Actor *obj);
static void cheep_leap_wind_up(struct Actor *obj);
static void cheep_leap_top(struct Actor *obj);
static void cheep_leap_fall_back(struct Actor *obj);

/* Every pick.duration frames, where it swims. */
static void cheep_spawn_trail(struct Actor *obj)
{
    if (++obj->work[PICK_FRAME] >= obj->work[PICK_DURATION])
    {
        obj->work[PICK_FRAME] = 0;
        if (obj->work[PICK_VARIANT] == CHEEP_CHEEP)
            effect_spawn_at(EFFECT_CHEEP_CHEEP_TRAIL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
        else
            effect_spawn_at(EFFECT_PUFFER_CHEEP_TRAIL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
    }
}

static void cheep_leap_dive(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, CHEEP_DIVES, SAME_SPRITE, 0);
        if (obj->work[PICK_VARIANT] == CHEEP_CHEEP)
        {
            effect_spawn_at(EFFECT_CHEEP_CHEEP_DIVES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
            play_sound(SE_WIND_UP, -1);
        }
        else
        {
            effect_spawn_at(EFFECT_PUFFER_CHEEP_DIVES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
            play_sound(SE_WIND_UP, -1);
        }

        obj->state = cheep_leap_swim;
    }
}

static void cheep_leap_swim(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        s32 variant = obj->work[PICK_VARIANT];

        obj->targetX = obj->target->part->homeX + gCheepLeapParams[variant].dx * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY + gCheepLeapParams[variant].dy * ONE_PIXEL;
        obj->targetZ = obj->target->part->homeZ + gCheepLeapParams[variant].dh * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = gCheepLeapParams[variant].speed;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, CHEEP_SWIMS, SAME_SPRITE, 0);
        obj->work[PICK_FRAME] = 0;
        obj->work[PICK_DURATION] = gCheepLeapParams[variant].trailWait;

        if (obj->work[PICK_VARIANT] == CHEEP_CHEEP)
            play_sound(SE_CHEEP_DASH, -1);
        else
            play_sound(SE_ENEMY_SWIM, -1);

        obj->state = cheep_leap_arrive;
    }
}

static void cheep_leap_jump(struct Actor *obj)
{
    cheep_spawn_trail(obj);

    if (obj->sprite->animDone)
    {
        s32 variant = obj->work[PICK_VARIANT];

        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ + gCheepLeapParams[variant].jumpHeight * ONE_PIXEL;
        obj->arrived = 1;
        obj->motionSpeed = gCheepLeapParams[variant].jumpSpeed;
        obj->motionStart = 0;
        start_motion(obj);
        contact_list_add_enemy(obj);
        sprite_set_action(obj, CHEEP_LEAPS, SAME_SPRITE, 0);

        obj->state = cheep_leap_top;
    }
}

/* The Cheep Cheep's attack: dives, swims to the hero and leaps up from below. */
s32 cheep_cheep_leap(struct Actor *obj)
{
    obj->work[PICK_VARIANT] = CHEEP_CHEEP;
    obj->state = cheep_leap_dive;
    return 1;
}

/* The Puffer-Cheep does the same with its own numbers. */
s32 puffer_cheep_leap(struct Actor *obj)
{
    obj->work[PICK_VARIANT] = PUFFER_CHEEP;
    obj->state = cheep_leap_dive;
    return 1;
}

static void cheep_leap_arrive(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (obj->motionLeft == 0)
    {
        s32 variant;

        sprite_set_action(obj, CHEEP_WINDS_UP, SAME_SPRITE, 0);
        variant = obj->work[PICK_VARIANT];
        obj->timer = gCheepLeapParams[variant].windUp;

        if (obj->work[PICK_VARIANT] == CHEEP_CHEEP)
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

static void cheep_leap_wind_up(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, CHEEP_TAKES_OFF, SAME_SPRITE, 0);
        obj->state = cheep_leap_jump;
    }
}

static void cheep_leap_top(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (obj->motionLeft == 0)
    {
        s32 variant = obj->work[PICK_VARIANT];

        obj->timer = gCheepLeapParams[variant].topWait;
        obj->state = cheep_leap_fall_back;
    }
}

static void cheep_leap_fall_back(struct Actor *obj)
{
    cheep_spawn_trail(obj);
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, CHEEP_FALLS_BACK, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}
