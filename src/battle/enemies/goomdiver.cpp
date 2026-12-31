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

        obj->dx = TO_PIXELS(obj->baseX);
        obj->dy = TO_PIXELS(obj->baseY);
        obj->dh = TO_PIXELS(obj->baseZ);

        distX = obj->targetX - obj->baseX;
        distY = obj->targetY - obj->baseY;
        frames = SQRT(distX * distX + distY * distY) / FIXED(2);
        curve = PIXELS(16) / ((frames / 2) * (frames / 2));

        if (curve == 1)
            curve = 2;
        obj->work[ARC_CURVE] = -curve;
        obj->work[ARC_FRAMES] = frames;
        obj->work[ARC_DX] = distX;
        obj->work[ARC_DY] = distY;

        obj->timer = 0;
        sprite_set_action(obj, GOOMDIVER_HOPS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_GOOMDIVER_HOP, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);

        obj->state = goomdiver_hop_fly;
    }
}

static void goomdiver_hop_fly(struct Actor *obj)
{
    s32 fromMiddle;

    obj->posX = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + PIXELS(obj->dx);
    obj->posY = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + PIXELS(obj->dy);

    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->posZ = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + PIXELS(16) + PIXELS(obj->dh);

    obj->timer++;

    if (obj->timer > obj->work[ARC_FRAMES])
    {
        play_sound(SE_GOOMDIVER_HOP, -1);
        obj->timer = 18;
        sprite_set_action(obj, GOOMDIVER_HAS_LANDED, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_GOOMDIVER_HOP, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);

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
        gGoomdiverPathPoints[0][0] = TO_PIXELS(obj->baseX);
        gGoomdiverPathPoints[0][1] = TO_PIXELS(obj->baseY);
        for (i = 1; i <= 4; i++)
        {
            gGoomdiverPathPoints[i][0] =
                TO_PIXELS(obj->target->part->homeX) + gGoomdiverPathOffsets[obj->work[CURVE_PATH]][i - 1][0];
            gGoomdiverPathPoints[i][1] =
                TO_PIXELS(obj->target->part->homeY) + gGoomdiverPathOffsets[obj->work[CURVE_PATH]][i - 1][1];
        }

        gActorSplinePath->start(gGoomdiverPathPoints, 5, FIXED(1));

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
        obj->targetZ = PIXELS(obj->dh - 16);
        obj->dh = TO_PIXELS(obj->posZ);

        obj->arrived = 1;
        obj->motionSpeed = FIXED(3);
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
        obj->dh = TO_PIXELS(obj->posZ);
        obj->dx = TO_PIXELS(obj->posX);
        obj->dy = TO_PIXELS(obj->posY);
        sprite_set_action(obj, GOOMDIVER_KICKS_OFF, SAME_SPRITE, 0);

        obj->state = goomdiver_swim_splash;
    }
}

static void goomdiver_swim_splash(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, GOOMDIVER_SPLASHES, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_GOOMDIVER_SPLASH, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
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
        obj->posX = gSplinePathX;
        obj->posY = gSplinePathY;
    }
    else
    {
        obj->posX = gSplinePathX;
        obj->posY = gSplinePathY;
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
        obj->targetZ = PIXELS(obj->dh);

        obj->arrived = 1;
        obj->motionSpeed = FIXED(1);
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

        obj->targetX = PIXELS(obj->dx);
        obj->targetY = PIXELS(obj->dy);
        obj->targetZ = PIXELS(obj->dh);

        obj->arrived = 1;
        obj->motionSpeed = FIXED(2);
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
    bro_attack_hit(target, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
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
