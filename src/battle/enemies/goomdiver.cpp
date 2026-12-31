/* Attacks of the Goomdiver: a hop, and a swim along a curved path. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/damage.h"
#include "battle/enemies/goomdiver.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "math/spline_path.h"
#include "struct/actor.h"
#include "struct/map_units.h"
#include "struct/spline_path.h"
#include "struct/sprite.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* The Goomdiver that hops (sprite 0x40C9) */
enum GoomdiverHopAction
{
    GOOMDIVER_HOPS = 5,
    GOOMDIVER_HAS_LANDED = 6,
    GOOMDIVER_FLOATS_HOME = 7
};

/* The one that swims (sprite 0x40CA). It always looks the same and only moves its feet, now fast, now
 * slow. */
enum GoomdiverSwimAction
{
    GOOMDIVER_IS_HIT = 1,
    GOOMDIVER_KICKS_OFF = 2,
    GOOMDIVER_SPLASHES = 3,
    GOOMDIVER_SWIMS = 4,
    GOOMDIVER_AIMS = 5,
    GOOMDIVER_STRIKES = 6,
    GOOMDIVER_PASSES = 7,
    GOOMDIVER_SWIMS_HOME = 8,
    GOOMDIVER_IS_HOME = 9
};

enum GoomdiverEffect
{
    EFFECT_GOOMDIVER_HOP = 0x120A,   /* two small clouds */
    EFFECT_GOOMDIVER_SPLASH = 0x124C /* a few particles */
};

enum GoomdiverSound
{
    SE_GOOMDIVER_HOP = 0xD8,
    SE_GOOMDIVER_STRIKE = 0x11D
};

extern s16 gGoomdiverPathPoints[][2]; /* 5 points in pixels */

/* four points from the hero, in pixels */
extern const s16 gGoomdiverPathOffsets[][4][2];

extern s32 gSplinePathX;
extern s32 gSplinePathY;

static void goomdiver_hop_fly(struct Actor *obj);
static void goomdiver_swim_start(struct Actor *obj);
static void goomdiver_swim_splash(struct Actor *obj);
static void goomdiver_swim_ready(struct Actor *obj);
static void goomdiver_hop_land(struct Actor *obj);
static void goomdiver_swim_follow_path(struct Actor *obj);
static void goomdiver_swim_aim(struct Actor *obj);
static void goomdiver_swim_pass(struct Actor *obj);
static void goomdiver_swim_go_home(struct Actor *obj);
static void goomdiver_swim_end(struct Actor *obj);
static s32 goomdiver_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void goomdiver_hit_wait(struct Actor *obj);

/* The arc is a parabola: the peak lies 16 pixels above the start, at half of the frames. */
static void goomdiver_hop_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        s32 distX;
        s32 distY;
        s32 frames;
        s32 curve;
        struct Actor *target;

        contact_list_add_enemy(obj);
        play_sound(SE_GOOMDIVER_HOP, -1);

        target = obj->target;
        obj->targetX = target->part->homeX;
        obj->targetY = target->part->homeY;
        obj->targetZ = obj->part->homeZ;

        obj->dx = obj->baseX / ONE_PIXEL;
        obj->dy = obj->baseY / ONE_PIXEL;
        obj->dh = obj->baseZ / ONE_PIXEL;

        distX = obj->targetX - obj->baseX;
        distY = obj->targetY - obj->baseY;
        frames = gSqrt(distX * distX + distY * distY) / 0x200;
        curve = 16 * ONE_PIXEL / ((frames / 2) * (frames / 2));

        if (curve == 1)
            curve = 2;
        obj->work[ARC_CURVE] = -curve;
        obj->work[ARC_FRAMES] = frames;
        obj->work[ARC_DX] = distX;
        obj->work[ARC_DY] = distY;

        obj->timer = 0;
        sprite_set_action(obj, GOOMDIVER_HOPS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_GOOMDIVER_HOP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        obj->state = goomdiver_hop_fly;
    }
}

static void goomdiver_hop_fly(struct Actor *obj)
{
    s32 fromMiddle;

    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 16 * ONE_PIXEL + obj->dh * ONE_PIXEL;

    obj->timer++;

    if (obj->timer > obj->work[ARC_FRAMES])
    {
        play_sound(SE_GOOMDIVER_HOP, -1);
        obj->timer = 18;
        sprite_set_action(obj, GOOMDIVER_HAS_LANDED, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_GOOMDIVER_HOP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        obj->state = goomdiver_hop_land;
    }
}

s32 goomdiver_hop(struct Actor *obj)
{
    obj->state = goomdiver_hop_start;
    return 1;
}

/* The path: from the diver through four points around the hero. */
static void goomdiver_swim_set_off(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, GOOMDIVER_SWIMS, SAME_SPRITE, 0);
        obj->work[CURVE_FRAMES] = 0;
        play_sound(SE_GOOMDIVER_HOP, -1);

        s32 i;

        gActorSplinePath = new (0, "BTSL", 0) SplinePath();
        gGoomdiverPathPoints[0][0] = obj->baseX / ONE_PIXEL;
        gGoomdiverPathPoints[0][1] = obj->baseY / ONE_PIXEL;
        for (i = 1; i <= 4; i++)
        {
            gGoomdiverPathPoints[i][0] =
                obj->target->part->homeX / ONE_PIXEL + gGoomdiverPathOffsets[obj->work[CURVE_PATH]][i - 1][0];
            gGoomdiverPathPoints[i][1] =
                obj->target->part->homeY / ONE_PIXEL + gGoomdiverPathOffsets[obj->work[CURVE_PATH]][i - 1][1];
        }

        gActorSplinePath->start(gGoomdiverPathPoints, 5, 0x100);

        obj->state = goomdiver_swim_follow_path;
    }
}

static void goomdiver_swim_strike(struct Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, GOOMDIVER_STRIKES, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = (obj->dh - 16) * ONE_PIXEL;
        obj->dh = obj->pos.z / ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x300;
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = goomdiver_swim_pass;
        play_sound(SE_GOOMDIVER_STRIKE, -1);
    }
}

s32 goomdiver_swim(struct Actor *obj)
{
    obj->work[CURVE_PATH] = rand_below(3, mt19937_next());
    obj->state = goomdiver_swim_start;
    return 1;
}

/* The routines for a fixed path are left over; the Goomdiver picks one by chance. */
s32 goomdiver_swim_path_1(struct Actor *obj)
{
    obj->work[CURVE_PATH] = 1;
    obj->state = goomdiver_swim_start;
    return 1;
}

s32 goomdiver_swim_path_2(struct Actor *obj)
{
    obj->work[CURVE_PATH] = 2;
    obj->state = goomdiver_swim_start;
    return 1;
}

static void goomdiver_swim_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = goomdiver_hit_by_hammer;
        obj->dh = obj->pos.z / ONE_PIXEL;
        obj->dx = obj->pos.x / ONE_PIXEL;
        obj->dy = obj->pos.y / ONE_PIXEL;
        sprite_set_action(obj, GOOMDIVER_KICKS_OFF, SAME_SPRITE, 0);

        obj->state = goomdiver_swim_splash;
    }
}

static void goomdiver_swim_splash(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, GOOMDIVER_SPLASHES, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_GOOMDIVER_SPLASH, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->targetZ = obj->baseZ;
        obj->state = goomdiver_swim_ready;
    }
}

static void goomdiver_swim_ready(struct Actor *obj)
{
    obj->timer = 0;
    obj->state = goomdiver_swim_set_off;
}

static void goomdiver_hop_land(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, GOOMDIVER_FLOATS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void goomdiver_swim_follow_path(struct Actor *obj)
{
    u8 running = gActorSplinePath->step(&gSplinePathX, &gSplinePathY);

    if (running == 1)
    {
        obj->pos.x = gSplinePathX;
        obj->pos.y = gSplinePathY;
    }
    else
    {
        obj->pos.x = gSplinePathX;
        obj->pos.y = gSplinePathY;
        delete gActorSplinePath;
        obj->state = goomdiver_swim_aim;
    }
}

static void goomdiver_swim_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, GOOMDIVER_AIMS, SAME_SPRITE, 0);
        obj->timer = 2;
        obj->state = goomdiver_swim_strike;
    }
}

static void goomdiver_swim_pass(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, GOOMDIVER_PASSES, SAME_SPRITE, 0);

        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->dh * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = goomdiver_swim_go_home;
    }
}

static void goomdiver_swim_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, GOOMDIVER_SWIMS_HOME, SAME_SPRITE, 0);

        obj->targetX = obj->dx * ONE_PIXEL;
        obj->targetY = obj->dy * ONE_PIXEL;
        obj->targetZ = obj->dh * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = goomdiver_swim_end;
    }
}

static void goomdiver_swim_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, GOOMDIVER_IS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 goomdiver_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);
    struct Actor *target;

    if (contact != CONTACT_PARRIED)
        return contact;

    delete gActorSplinePath;
    target = obj->target;
    bro_attack_hit(target, obj, obj->pos.x / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                   (target->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, GOOMDIVER_IS_HIT, SAME_SPRITE, 0);
    obj->timer = 32;

    obj->state = goomdiver_hit_wait;
    return CONTACT_PARRIED;
}

static void goomdiver_hit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, GOOMDIVER_SWIMS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}
