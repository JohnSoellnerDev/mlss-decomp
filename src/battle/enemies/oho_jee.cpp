/* Attacks of the Oho Jee: it spins around the heroes, on an ellipse or on a diamond. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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

static void oho_jee_circle_run(struct Actor *obj);
static void oho_jee_circle_hop_up(struct Actor *obj);
static void oho_jee_round_side_1(struct Actor *obj);
static void oho_jee_round_side_2(struct Actor *obj);
static void oho_jee_round_side_3(struct Actor *obj);
static void oho_jee_round_side_4(struct Actor *obj);
static void oho_jee_round_hop_up(struct Actor *obj);
static void oho_jee_circle_arrive(struct Actor *obj);
static void oho_jee_circle_end(struct Actor *obj);
static void oho_jee_round_end(struct Actor *obj);
static s32 oho_jee_circle_touch(struct Actor *obj, struct Actor *bro, s32 face);
static void oho_jee_round_arrive(struct Actor *obj);
static void oho_jee_round_set_off(struct Actor *obj);
static s32 oho_jee_round_touch(struct Actor *obj, struct Actor *bro, s32 face);

static void oho_jee_circle_hop_down(struct Actor *obj)
{
    struct Actor *mario;

    obj->posZ += obj->targetX;
    obj->targetX -= obj->targetZ;

    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action(obj, OHO_JEE_WALKS, SAME_SPRITE, 0);

        mario = &gWorld->slots[SLOT_MARIO]->body;
        if (gWorld->slots[SLOT_LUIGI]->body.part->id >= 0 || mario->part->id >= 0)
        {
            obj->dx = 1;

            obj->targetX = PIXELS(120);
            obj->targetY = PIXELS(108);
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = FIXED(2);
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
        }
        else
        {
            obj->dx = 0;

            obj->targetX = PIXELS(88);
            obj->targetY = PIXELS(108);
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = FIXED(2);
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
        }

        obj->state = oho_jee_circle_arrive;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

/* targetX and targetY are now the radii of the ellipse, targetZ the angle. For a single hero the ellipse lies
 * further to the right. */
static void oho_jee_circle_set_off(struct Actor *obj)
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
            obj->targetX = TO_PIXELS(obj->baseX - PIXELS(80));
        else
            obj->targetX = TO_PIXELS(obj->baseX - PIXELS(48));

        obj->targetY = 18;
        obj->targetZ = 0;
        obj->timer = 10;
        obj->state = oho_jee_circle_run;
    }
}

static void oho_jee_circle_run(struct Actor *obj)
{
    s32 limit;

    if (--obj->timer <= 0)
    {
        if (obj->targetZ > FIXED(0.5))
            effect_spawn_at(EFFECT_OHO_JEE_CIRCLE_DUST_RIGHT, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                            TO_PIXELS(obj->baseZ), obj);
        else
            effect_spawn_at(EFFECT_OHO_JEE_CIRCLE_DUST_LEFT, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                            TO_PIXELS(obj->baseZ), obj);

        obj->timer = 10;
    }

    if (obj->dx != 0)
        obj->posX = COSINE(obj->targetZ) * obj->targetX + PIXELS(80);
    else
        obj->posX = COSINE(obj->targetZ) * obj->targetX + PIXELS(48);

    obj->posY = SINE(obj->targetZ) * obj->targetY + PIXELS(108);

    obj->targetZ += obj->work[SWAY_SPEED];
    limit = PIXELS(obj->work[SWAY_COUNT]);
    if (obj->targetZ > limit || obj->targetZ < -limit)
    {
        if (obj->dx != 0)
            obj->posX = PIXELS(120);
        else
            obj->posX = PIXELS(88);

        obj->posY = PIXELS(108);
        obj->timer = 45;
        obj->state = oho_jee_circle_end;
    }
}

/* The same arguments. */
u32 oho_jee_circle(struct Actor *obj)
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
    return 1;
}

static void oho_jee_circle_hop_up(struct Actor *obj)
{
    sprite_set_action(obj, OHO_JEE_HOPS, SAME_SPRITE, 0);
    obj->targetX = PIXELS(3);
    obj->targetZ = FIXED(0.2);
    obj->state = oho_jee_circle_hop_down;
}

static void oho_jee_round_hop_down(struct Actor *obj)
{
    struct Actor *mario;

    obj->posZ += obj->targetX;
    obj->targetX -= obj->targetZ;

    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action(obj, OHO_JEE_WALKS, SAME_SPRITE, 0);

        mario = &gWorld->slots[SLOT_MARIO]->body;
        if (gWorld->slots[SLOT_LUIGI]->body.part->id >= 0 || mario->part->id >= 0)
        {
            obj->dx = 1;

            obj->targetX = PIXELS(128);
            obj->targetY = PIXELS(108);
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = FIXED(2);
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
        }
        else
        {
            obj->dx = 0;

            obj->targetX = PIXELS(104);
            obj->targetY = PIXELS(108);
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = FIXED(2);
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
        }

        obj->state = oho_jee_round_arrive;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

/* Sways to the side: to `x`, or to `aloneX` if no bro is there any more. */
static void oho_jee_round_sway(struct Actor *obj, s32 x, s32 aloneX)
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
static void oho_jee_round_begin(struct Actor *obj)
{
    obj->work[SWAY_STEP] = 0;

    if (obj->work[SWAY_SIDE] != 0)
        obj->targetY = PIXELS(90);
    else
        obj->targetY = PIXELS(126);

    oho_jee_round_sway(obj, PIXELS(72), PIXELS(48));

    obj->timer = 10;
    obj->state = oho_jee_round_side_1;
}

static void oho_jee_round_side_1(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_OHO_JEE_ROUND_DUST_LEFT, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        obj->work[SWAY_STEP] = 1;
        obj->targetY = PIXELS(108);

        if (obj->dx != 0)
            obj->targetX = PIXELS(40);
        else
            obj->targetX = -PIXELS(8);

        obj->targetZ = obj->baseZ;
        obj->motionSpeed = obj->work[SWAY_SPEED];
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = oho_jee_round_side_2;
    }
}

static void oho_jee_round_side_2(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_OHO_JEE_ROUND_DUST_LEFT, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        obj->work[SWAY_STEP] = 2;

        if (obj->work[SWAY_SIDE] != 0)
            obj->targetY = PIXELS(126);
        else
            obj->targetY = PIXELS(90);

        oho_jee_round_sway(obj, PIXELS(72), PIXELS(48));

        obj->state = oho_jee_round_side_3;
    }
}

static void oho_jee_round_side_3(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_OHO_JEE_ROUND_DUST_RIGHT, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
        obj->timer = 10;
    }

    if (obj->motionLeft == 0)
    {
        obj->work[SWAY_STEP] = 3;
        obj->targetY = PIXELS(108);

        oho_jee_round_sway(obj, PIXELS(128), PIXELS(104));

        obj->state = oho_jee_round_side_4;
    }
}

static void oho_jee_round_side_4(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_OHO_JEE_ROUND_DUST_RIGHT, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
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
u32 oho_jee_round(struct Actor *obj)
{
    if (obj->work[SWAY_COUNT] == 0)
    {
        obj->work[SWAY_SIDE] = mt19937_next() & 1;
        obj->work[SWAY_COUNT] = 2;
        obj->work[SWAY_SPEED] = FIXED(2.5);
    }

    obj->state = oho_jee_round_hop_up;
    return 1;
}

static void oho_jee_round_hop_up(struct Actor *obj)
{
    sprite_set_action(obj, OHO_JEE_HOPS, SAME_SPRITE, 0);
    obj->targetX = PIXELS(3);
    obj->targetZ = FIXED(0.2);
    obj->state = oho_jee_round_hop_down;
}

static void oho_jee_circle_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        sprite_set_action(obj, OHO_JEE_WINDS_UP, SAME_SPRITE, 0);
        obj->timer = 4;
        obj->state = oho_jee_circle_set_off;
    }
}

static void oho_jee_circle_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sound_stop_song(SE_OHO_JEE_CIRCLES);
        sprite_set_action(obj, OHO_JEE_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void oho_jee_round_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sound_stop_song(SE_OHO_JEE_CIRCLES);
        sprite_set_action(obj, OHO_JEE_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 oho_jee_circle_touch(struct Actor *obj, struct Actor *bro, s32 face)
{
    enemy_attack_hit(obj, bro, FACE_UNKNOWN);
    obj->state = oho_jee_circle_run;
    return 0;
}

static void oho_jee_round_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        sprite_set_action(obj, OHO_JEE_WINDS_UP, SAME_SPRITE, 0);
        obj->timer = 4;
        obj->state = oho_jee_round_set_off;
    }
}

static void oho_jee_round_set_off(struct Actor *obj)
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

static s32 oho_jee_round_touch(struct Actor *obj, struct Actor *bro, s32 face)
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
