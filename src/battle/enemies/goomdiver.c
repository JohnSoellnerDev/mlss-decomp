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
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "math/spline_path.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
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

/* The one that swims (sprite 0x40CA). It always looks the same and only moves its feet, now fast, now slow. */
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
    EFFECT_GOOMDIVER_HOP = 0x120A, /* two small clouds */
    EFFECT_GOOMDIVER_SPLASH = 0x124C /* a few particles */
};

enum GoomdiverSound
{
    SE_GOOMDIVER_HOP = 0xD8,
    SE_GOOMDIVER_STRIKE = 0x11D
};

/* The arc is a parabola: the peak lies 16 pixels above the start, at half of the frames. */
void goomdiver_hop_start(struct Actor *obj)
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
        ARC_FROM_BASE(obj);
        distX = obj->targetX - obj->baseX;
        distY = obj->targetY - obj->baseY;
        frames = SQRT(distX * distX + distY * distY) / 0x200;
        curve = PIXELS(16) / ((frames / 2) * (frames / 2));
        SET_ARC(obj, curve, frames, distX, distY);
        obj->timer = 0;
        sprite_set_action(obj, GOOMDIVER_HOPS, 0, 0);
        effect_spawn_at(EFFECT_GOOMDIVER_HOP, BASE_PX(obj), obj);
        obj->state = goomdiver_hop_fly;
    }
}

void goomdiver_hop_fly(struct Actor *obj)
{
    FLY_ARC(obj, PIXELS(16));
    if (obj->timer > obj->work.arc.frames)
    {
        play_sound(SE_GOOMDIVER_HOP, -1);
        obj->timer = 18;
        sprite_set_action(obj, GOOMDIVER_HAS_LANDED, 0, 0);
        effect_spawn_at(EFFECT_GOOMDIVER_HOP, BASE_PX(obj), obj);
        obj->state = goomdiver_hop_land;
    }
}

extern s16 gGoomdiverPathPoints[][2]; /* 5 points in pixels */
/* four points from the hero, in pixels */
extern const s16 gGoomdiverPathOffsets[][4][2];
extern const u8 gHeapTagGoomdiverPath[];

/* The path: from the diver through four points around the hero. */
void goomdiver_swim_set_off(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, GOOMDIVER_SWIMS, 0, 0);
        obj->work.curve.frames = 0;
        play_sound(SE_GOOMDIVER_HOP, -1);
        START_CURVE(obj, gGoomdiverPathPoints, gGoomdiverPathOffsets, gHeapTagGoomdiverPath, 0x100);
        obj->state = goomdiver_swim_follow_path;
    }
}

extern s32 gSplinePathX;
extern s32 gSplinePathY;

void goomdiver_swim_strike(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, GOOMDIVER_STRIKES, 0, 0);
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = PIXELS(obj->dh - 16);
        obj->dh = TO_PIXELS(obj->posZ);
        START_MOVE(obj, 0x300);
        obj->state = goomdiver_swim_pass;
        play_sound(SE_GOOMDIVER_STRIKE, -1);
    }
}

void goomdiver_swim_pass(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, GOOMDIVER_PASSES, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, PIXELS(obj->dh), 0x100);
        obj->state = goomdiver_swim_go_home;
    }
}

void goomdiver_swim_follow_path(struct Actor *obj)
{
    u8 running = spline_path_step(gActorSplinePath, &gSplinePathX, &gSplinePathY);

    if (running == 1)
    {
        obj->posX = gSplinePathX;
        obj->posY = gSplinePathY;
    }
    else
    {
        obj->posX = gSplinePathX;
        obj->posY = gSplinePathY;
        heap_delete(gActorSplinePath);
        obj->state = goomdiver_swim_aim;
    }
}

void goomdiver_hop_land(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, GOOMDIVER_FLOATS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 goomdiver_swim_path_2(struct Actor *obj)
{
    obj->work.curve.path = 2;
    obj->state = goomdiver_swim_start;
    return 1;
}

/* The routines for a fixed path are left over; the Goomdiver picks one by chance. */
s32 goomdiver_swim_path_1(struct Actor *obj)
{
    obj->work.curve.path = 1;
    obj->state = goomdiver_swim_start;
    return 1;
}

s32 goomdiver_swim(struct Actor *obj)
{
    obj->work.curve.path = RANDOM(3);
    obj->state = goomdiver_swim_start;
    return 1;
}

s32 goomdiver_hop(struct Actor *obj)
{
    obj->state = goomdiver_hop_start;
    return 1;
}

void goomdiver_swim_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, GOOMDIVER_SWIMS_HOME, 0, 0);
        MOVE_TO(obj, PIXELS(obj->u.dx), PIXELS(obj->dy), PIXELS(obj->dh), 0x200);
        obj->state = goomdiver_swim_end;
    }
}

void goomdiver_swim_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, GOOMDIVER_AIMS, 0, 0);
        obj->timer = 2;
        obj->state = goomdiver_swim_strike;
    }
}

void goomdiver_swim_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = goomdiver_hit_by_hammer;
        obj->dh = TO_PIXELS(obj->posZ);
        obj->u.dx = TO_PIXELS(obj->posX);
        obj->dy = TO_PIXELS(obj->posY);
        sprite_set_action(obj, GOOMDIVER_KICKS_OFF, 0, 0);
        obj->state = goomdiver_swim_splash;
    }
}

s32 goomdiver_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = hammer_contact_check(obj, partner, face);
    struct Actor *target;

    if (missed != CONTACT_PARRIED)
        return missed;
    heap_delete(gActorSplinePath);
    target = obj->target;
    bro_attack_hit(target, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
                   HIT_BY(target) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, GOOMDIVER_IS_HIT, 0, 0);
    obj->timer = 32;
    obj->state = goomdiver_hit_wait;
    return CONTACT_PARRIED;
}

void goomdiver_swim_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, GOOMDIVER_IS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void goomdiver_swim_splash(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, GOOMDIVER_SPLASHES, 0, 0);
        effect_spawn_at(EFFECT_GOOMDIVER_SPLASH, BASE_PX(obj), obj);
        obj->targetZ = obj->baseZ;
        obj->state = goomdiver_swim_ready;
    }
}

void goomdiver_hit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, GOOMDIVER_SWIMS, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void goomdiver_swim_ready(struct Actor *obj)
{
    obj->timer = 0;
    obj->state = goomdiver_swim_set_off;
}
