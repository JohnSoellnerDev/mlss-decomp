/* Attacks of the Oho Jee: it spins around the heroes, on an ellipse or on a diamond. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/damage.h"
#include "battle/enemies/oho_jee.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum SwayWork
{
    SWAY_SIDE,
    SWAY_COUNT,
    SWAY_SPEED,
    SWAY_STEP
};

enum OhoJeeAction
{
    OHO_JEE_HOPS = 2,
    OHO_JEE_WALKS = 3,
    OHO_JEE_WINDS_UP = 4,
    OHO_JEE_SPINS = 5,
    OHO_JEE_WALKS_HOME = 6
};

enum OhoJeeEffect
{
    EFFECT_OHO_JEE_CIRCLE_DUST_LEFT = 0x20EC, /* while it moves to the left */
    EFFECT_OHO_JEE_CIRCLE_DUST_RIGHT = 0x20F5,
    EFFECT_OHO_JEE_ROUND_DUST_LEFT = 0x2122,
    EFFECT_OHO_JEE_ROUND_DUST_RIGHT = 0x212B
};

#define SE_OHO_JEE_CIRCLES 0xD2

static void oho_jee_circle_run(Actor *obj);
static void oho_jee_circle_hop_up(Actor *obj);
static void oho_jee_round_side_1(Actor *obj);
static void oho_jee_round_side_2(Actor *obj);
static void oho_jee_round_side_3(Actor *obj);
static void oho_jee_round_side_4(Actor *obj);
static void oho_jee_round_hop_up(Actor *obj);

static void oho_jee_circle_arrive(Actor *obj);
static void oho_jee_circle_end(Actor *obj);
static void oho_jee_round_end(Actor *obj);
static s32 oho_jee_circle_touch(Actor *obj, Actor *bro, s32 face);
static void oho_jee_round_arrive(Actor *obj);
static void oho_jee_round_set_off(Actor *obj);
static s32 oho_jee_round_touch(Actor *obj, Actor *bro, s32 face);

/* He falls, lands and runs to where the circling starts. */
static void oho_jee_circle_hop_down(Actor *obj)
{
    obj->pos.z += obj->targetX;
    obj->targetX -= obj->targetZ;

    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        sprite_set_action(obj, OHO_JEE_WALKS, SAME_SPRITE, 0);

        Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
        /* in front of the heroes; further to the right if one of the two is not a bro */
        if (gWorld->slots[SLOT_LUIGI]->body.part->id >= 0 || mario->part->id >= 0)
        {
            obj->dx = 1;
            obj->targetX = 120 * ONE_PIXEL;
            obj->targetY = 108 * ONE_PIXEL;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = 0x200;
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
        }
        else
        {
            obj->dx = 0;
            obj->targetX = 88 * ONE_PIXEL;
            obj->targetY = 108 * ONE_PIXEL;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = 0x200;
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
        }

        obj->state = oho_jee_circle_arrive;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

/* ==========================================================================
 * Circling the heroes: the sway
 * ========================================================================== */

/* targetX and targetY are now the radii of the ellipse, targetZ the angle. For a single hero the ellipse lies
 * further to the right. */
static void oho_jee_circle_set_off(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, OHO_JEE_SPINS, SAME_SPRITE, 0);
        play_sound(SE_OHO_JEE_CIRCLES, -1);

        obj->onEnd = actor_end_attack;
        obj->hitOnce = 0;
        obj->skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = oho_jee_circle_touch;

        if (obj->dx != 0)
            obj->targetX = (obj->baseX - 80 * ONE_PIXEL) / ONE_PIXEL;
        else
            obj->targetX = (obj->baseX - 48 * ONE_PIXEL) / ONE_PIXEL;

        obj->targetY = 18;
        obj->targetZ = 0;
        obj->timer = 10;
        obj->state = oho_jee_circle_run;
    }
}

/* Oho Jee sways to and fro in a circle; when the sway has gone far enough, it stops for a moment. */
static void oho_jee_circle_run(Actor *obj)
{
    /* a puff of dust every 10 frames */
    if (--obj->timer <= 0)
    {
        if (obj->targetZ > 0x80)
            effect_spawn_at(EFFECT_OHO_JEE_CIRCLE_DUST_RIGHT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
        else
            effect_spawn_at(EFFECT_OHO_JEE_CIRCLE_DUST_LEFT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);

        obj->timer = 10;
    }

    /* the centre of the circle depends on the side */
    if (obj->dx != 0)
        obj->pos.x = gCosineTable[obj->targetZ & 0xFF] / 64 * obj->targetX + 80 * ONE_PIXEL;
    else
        obj->pos.x = gCosineTable[obj->targetZ & 0xFF] / 64 * obj->targetX + 48 * ONE_PIXEL;

    obj->pos.y = gSineTable[obj->targetZ & 0xFF] / 64 * obj->targetY + 108 * ONE_PIXEL;
    obj->targetZ += obj->work[SWAY_SPEED];

    /* the sway goes to its limit and then ends */
    s32 limit = obj->work[SWAY_COUNT] * ONE_PIXEL;
    if (obj->targetZ > limit || obj->targetZ < -limit)
    {
        if (obj->dx != 0)
            obj->pos.x = 120 * ONE_PIXEL;
        else
            obj->pos.x = 88 * ONE_PIXEL;

        obj->pos.y = 108 * ONE_PIXEL;
        obj->timer = 45;
        obj->state = oho_jee_circle_end;
    }
}

/* The same arguments. */
bool oho_jee_circle(Actor *obj)
{
    if (obj->work[SWAY_COUNT] == 0)
    {
        obj->work[SWAY_SIDE] = mt19937_next() & 1;
        obj->work[SWAY_COUNT] = 3;
        obj->work[SWAY_SPEED] = 2;
    }

    if (obj->work[SWAY_SIDE] != 0)
        obj->work[SWAY_SPEED] = -obj->work[SWAY_SPEED];

    obj->state = oho_jee_circle_hop_up;
    return true;
}

static void oho_jee_circle_hop_up(Actor *obj)
{
    sprite_set_action(obj, OHO_JEE_HOPS, SAME_SPRITE, 0);
    obj->targetX = 3 * ONE_PIXEL;
    obj->targetZ = 0x33;
    obj->state = oho_jee_circle_hop_down;
}

/* ==========================================================================
 * Walking the round: hops and sides
 * ========================================================================== */

/* Oho Jee hops down from the air to the ground and then runs to a place beside the heroes. */
static void oho_jee_round_hop_down(Actor *obj)
{
    obj->pos.z += obj->targetX;
    obj->targetX -= obj->targetZ;

    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        sprite_set_action(obj, OHO_JEE_WALKS, SAME_SPRITE, 0);

        Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

        /* the spot depends on whether a hero is still there */
        if (gWorld->slots[SLOT_LUIGI]->body.part->id >= 0 || mario->part->id >= 0)
        {
            obj->dx = 1;
            obj->targetX = 128 * ONE_PIXEL;
            obj->targetY = 108 * ONE_PIXEL;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = 0x200;
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
        }
        else
        {
            obj->dx = 0;
            obj->targetX = 104 * ONE_PIXEL;
            obj->targetY = 108 * ONE_PIXEL;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = 0x200;
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
        }

        /* Oho Jee runs on with the round */
        obj->state = oho_jee_round_arrive;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

/* Sways to the side: to `x`, or to `aloneX` if no bro is there any more. */
static void oho_jee_round_sway(Actor *obj, s32 x, s32 aloneX)
{
    if (obj->dx != 0)
        obj->targetX = x;
    else
        obj->targetX = aloneX;

    obj->targetZ = obj->baseZ;
    obj->motionSpeed = obj->work[SWAY_SPEED];
    obj->arrived = 1;
    obj->motionStart = 0;
    start_motion(obj);
}

/* Runs along the sides of a diamond around the heroes; sway.step is the side. */
static void oho_jee_round_begin(Actor *obj)
{
    obj->work[SWAY_STEP] = 0;

    if (obj->work[SWAY_SIDE] != 0)
        obj->targetY = 90 * ONE_PIXEL;
    else
        obj->targetY = 126 * ONE_PIXEL;

    oho_jee_round_sway(obj, 72 * ONE_PIXEL, 48 * ONE_PIXEL);
    obj->timer = 10;
    obj->state = oho_jee_round_side_1;
}

/* Oho Jee walks along the first side of the round; when it has arrived, it is set to the next side. */
static void oho_jee_round_side_1(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_OHO_JEE_ROUND_DUST_LEFT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 10;
    }

    /* the side is done: the next side begins */
    if (obj->motionLeft == 0)
    {
        obj->work[SWAY_STEP] = 1;
        obj->targetY = 108 * ONE_PIXEL;

        /* the end of the side depends on dx */
        if (obj->dx != 0)
            obj->targetX = 40 * ONE_PIXEL;
        else
            obj->targetX = -8 * ONE_PIXEL;

        obj->targetZ = obj->baseZ;
        obj->motionSpeed = obj->work[SWAY_SPEED];
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = oho_jee_round_side_2;
    }
}

static void oho_jee_round_side_2(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_OHO_JEE_ROUND_DUST_LEFT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        obj->work[SWAY_STEP] = 2;

        if (obj->work[SWAY_SIDE] != 0)
            obj->targetY = 126 * ONE_PIXEL;
        else
            obj->targetY = 90 * ONE_PIXEL;

        oho_jee_round_sway(obj, 72 * ONE_PIXEL, 48 * ONE_PIXEL);
        obj->state = oho_jee_round_side_3;
    }
}

static void oho_jee_round_side_3(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_OHO_JEE_ROUND_DUST_RIGHT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        obj->work[SWAY_STEP] = 3;
        obj->targetY = 108 * ONE_PIXEL;
        oho_jee_round_sway(obj, 128 * ONE_PIXEL, 104 * ONE_PIXEL);
        obj->state = oho_jee_round_side_4;
    }
}

static void oho_jee_round_side_4(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_OHO_JEE_ROUND_DUST_RIGHT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        if (--obj->work[SWAY_COUNT] > 0)
        {
            oho_jee_round_begin(obj);
        }
        else
        {
            obj->timer = 45;
            obj->state = oho_jee_round_end;
        }
    }
}

/* The arguments: which way round, how many rounds (0: 2, and the way by chance) and the speed. */
bool oho_jee_round(Actor *obj)
{
    if (obj->work[SWAY_COUNT] == 0)
    {
        obj->work[SWAY_SIDE] = mt19937_next() & 1;
        obj->work[SWAY_COUNT] = 2;
        obj->work[SWAY_SPEED] = 0x280;
    }

    obj->state = oho_jee_round_hop_up;
    return true;
}

static void oho_jee_round_hop_up(Actor *obj)
{
    sprite_set_action(obj, OHO_JEE_HOPS, SAME_SPRITE, 0);
    obj->targetX = 3 * ONE_PIXEL;
    obj->targetZ = 0x33;
    obj->state = oho_jee_round_hop_down;
}

static void oho_jee_circle_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        sprite_set_action(obj, OHO_JEE_WINDS_UP, SAME_SPRITE, 0);
        obj->timer = 4;
        obj->state = oho_jee_circle_set_off;
    }
}

static void oho_jee_circle_end(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sound_stop_song(SE_OHO_JEE_CIRCLES);
        sprite_set_action(obj, OHO_JEE_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void oho_jee_round_end(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sound_stop_song(SE_OHO_JEE_CIRCLES);
        sprite_set_action(obj, OHO_JEE_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 oho_jee_circle_touch(Actor *obj, Actor *bro, s32 face)
{
    enemy_attack_hit(obj, bro, FACE_UNKNOWN);
    obj->state = oho_jee_circle_run;
    return 0;
}

static void oho_jee_round_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        sprite_set_action(obj, OHO_JEE_WINDS_UP, SAME_SPRITE, 0);
        obj->timer = 4;
        obj->state = oho_jee_round_set_off;
    }
}

static void oho_jee_round_set_off(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        play_sound(SE_OHO_JEE_CIRCLES, -1);
        sprite_set_action(obj, OHO_JEE_SPINS, SAME_SPRITE, 0);
        obj->onEnd = actor_end_attack;
        obj->hitOnce = 0;
        obj->skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = oho_jee_round_touch;
        obj->state = oho_jee_round_begin;
    }
}

static s32 oho_jee_round_touch(Actor *obj, Actor *bro, s32 face)
{
    enemy_attack_hit(obj, bro, FACE_UNKNOWN);

    switch (obj->work[SWAY_STEP])
    {
    case 0:
        obj->state = oho_jee_round_side_1;
        break;
    case 1:
        obj->state = oho_jee_round_side_2;
        break;
    case 2:
        obj->state = oho_jee_round_side_3;
        break;
    default:
        obj->state = oho_jee_round_side_4;
        break;
    }

    return 0;
}
