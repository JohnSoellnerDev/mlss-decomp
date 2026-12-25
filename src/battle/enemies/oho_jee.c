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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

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

/* Lands, then walks in front of the heroes: to bothX, or to aloneX if one of them is not in the battle (then
 * u.dx is 1). targetX is the speed it rises with, targetZ how much of it is lost every frame. */
#define OHO_JEE_HOP_DOWN(obj, aloneX, bothX, nextState)                                \
    {                                                                                  \
        struct Actor *mario;                                                           \
                                                                                       \
        obj->posZ += obj->targetX;                                                     \
        obj->targetX -= obj->targetZ;                                                  \
                                                                                       \
        if (obj->posZ <= 0)                                                            \
        {                                                                              \
            obj->posZ = 0;                                                             \
            PLAY(obj, OHO_JEE_WALKS);                                                  \
                                                                                       \
            mario = &gWorld->slots[SLOT_MARIO]->body;                                  \
            if (gWorld->slots[SLOT_LUIGI]->body.part->id >= 0 || mario->part->id >= 0) \
            {                                                                          \
                obj->u.dx = 1;                                                         \
                WALK_TO(obj, aloneX, PIXELS(108), obj->baseZ, FIXED(2));               \
            }                                                                          \
            else                                                                       \
            {                                                                          \
                obj->u.dx = 0;                                                         \
                WALK_TO(obj, bothX, PIXELS(108), obj->baseZ, FIXED(2));                \
            }                                                                          \
                                                                                       \
            obj->state = nextState;                                                    \
            play_sound(SE_ENEMY_RUN, -1);                                              \
        }                                                                              \
    }

void oho_jee_circle_hop_down(struct Actor *obj)
{
    OHO_JEE_HOP_DOWN(obj, PIXELS(120), PIXELS(88), oho_jee_circle_arrive);
}

/* targetX and targetY are now the radii of the ellipse, targetZ the angle. For a single hero the ellipse lies
 * further to the right. */
void oho_jee_circle_set_off(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        PLAY(obj, OHO_JEE_SPINS);
        play_sound(SE_OHO_JEE_CIRCLES, -1);
        obj->onEnd = actor_end_attack;
        obj->touchFlags.hitOnce = 0;
        obj->touchFlags.skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = oho_jee_circle_touch;

        if (obj->u.dx != 0)
            obj->targetX = TO_PIXELS(obj->baseX - PIXELS(80));
        else
            obj->targetX = TO_PIXELS(obj->baseX - PIXELS(48));

        obj->targetY = 18;
        obj->targetZ = 0;
        obj->timer = 10;
        obj->state = oho_jee_circle_run;
    }
}

void oho_jee_circle_run(struct Actor *obj)
{
    s32 limit;

    if (--obj->timer <= 0)
    {
        if (obj->targetZ > FIXED(0.5))
            effect_spawn_at(EFFECT_OHO_JEE_CIRCLE_DUST_RIGHT, BASE_PX(obj), obj);
        else
            effect_spawn_at(EFFECT_OHO_JEE_CIRCLE_DUST_LEFT, BASE_PX(obj), obj);

        obj->timer = 10;
    }

    if (obj->u.dx != 0)
        obj->posX = COSINE((u8)obj->targetZ) * obj->targetX + PIXELS(80);
    else
        obj->posX = COSINE((u8)obj->targetZ) * obj->targetX + PIXELS(48);

    obj->posY = SINE((u8)obj->targetZ) * obj->targetY + PIXELS(108);

    obj->targetZ += obj->work.sway.speed;
    limit = PIXELS(obj->work.sway.count);
    if (obj->targetZ > limit || obj->targetZ < -limit)
    {
        if (obj->u.dx != 0)
            obj->posX = PIXELS(120);
        else
            obj->posX = PIXELS(88);

        obj->posY = PIXELS(108);
        obj->timer = 45;
        obj->state = oho_jee_circle_end;
    }
}

void oho_jee_round_hop_down(struct Actor *obj)
{
    OHO_JEE_HOP_DOWN(obj, PIXELS(128), PIXELS(104), oho_jee_round_arrive);
}

/* The next side of the way round the heroes; it lies further to the right for a single one (u.dx is 1). */
#define OHO_JEE_WALK_SIDE(obj, aloneX, bothX)        \
    {                                                \
        if ((obj)->u.dx != 0)                        \
            (obj)->targetX = aloneX;                 \
        else                                         \
            (obj)->targetX = bothX;                  \
                                                     \
        (obj)->targetZ = (obj)->baseZ;               \
        (obj)->motionSpeed = (obj)->work.sway.speed; \
        (obj)->flags.absTarget = 1;                  \
        (obj)->motionStart = 0;                      \
        start_motion(obj);                           \
    }

/* Runs along the sides of a diamond around the heroes; sway.step is the side. */
void oho_jee_round_begin(struct Actor *obj)
{
    obj->work.sway.step = 0;

    if (obj->work.sway.side != 0)
        obj->targetY = PIXELS(90);
    else
        obj->targetY = PIXELS(126);

    OHO_JEE_WALK_SIDE(obj, PIXELS(72), PIXELS(48));
    obj->timer = 10;
    obj->state = oho_jee_round_side_1;
}

void oho_jee_round_side_1(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_OHO_JEE_ROUND_DUST_LEFT, 10);
    if (obj->motionLeft == 0)
    {
        obj->work.sway.step = 1;
        obj->targetY = PIXELS(108);
        OHO_JEE_WALK_SIDE(obj, PIXELS(40), -PIXELS(8));
        obj->state = oho_jee_round_side_2;
    }
}

void oho_jee_round_side_2(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_OHO_JEE_ROUND_DUST_LEFT, 10);
    if (obj->motionLeft == 0)
    {
        obj->work.sway.step = 2;

        if (obj->work.sway.side != 0)
            obj->targetY = PIXELS(126);
        else
            obj->targetY = PIXELS(90);

        OHO_JEE_WALK_SIDE(obj, PIXELS(72), PIXELS(48));
        obj->state = oho_jee_round_side_3;
    }
}

void oho_jee_round_side_3(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_OHO_JEE_ROUND_DUST_RIGHT, 10);
    if (obj->motionLeft == 0)
    {
        obj->work.sway.step = 3;
        obj->targetY = PIXELS(108);
        OHO_JEE_WALK_SIDE(obj, PIXELS(128), PIXELS(104));
        obj->state = oho_jee_round_side_4;
    }
}

void oho_jee_round_side_4(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_OHO_JEE_ROUND_DUST_RIGHT, 10);
    if (obj->motionLeft == 0)
    {
        if (--obj->work.sway.count > 0)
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

void oho_jee_round_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        PLAY(obj, OHO_JEE_WINDS_UP);
        obj->timer = 4;
        obj->state = oho_jee_round_set_off;
    }
}

s32 oho_jee_circle_touch(struct Actor *obj, struct Actor *bro, s32 face)
{
    enemy_attack_hit(obj, bro, FACE_UNKNOWN);
    obj->state = oho_jee_circle_run;
    return 0;
}

void oho_jee_round_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sound_stop_song(SE_OHO_JEE_CIRCLES);
        PLAY(obj, OHO_JEE_WALKS_HOME);
        obj->state = enemy_go_home_when_there;
    }
}

void oho_jee_circle_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sound_stop_song(SE_OHO_JEE_CIRCLES);
        PLAY(obj, OHO_JEE_WALKS_HOME);
        obj->state = enemy_go_home_when_there;
    }
}

void oho_jee_circle_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        PLAY(obj, OHO_JEE_WINDS_UP);
        obj->timer = 4;
        obj->state = oho_jee_circle_set_off;
    }
}

/* The arguments: which way round, how many rounds (0: 2, and the way by chance) and the speed. */
u32 oho_jee_round(struct Actor *obj)
{
    if (obj->work.sway.count == 0)
    {
        obj->work.sway.side = mt19937_next() & 1;
        obj->work.sway.count = 2;
        obj->work.sway.speed = FIXED(2.5);
    }

    obj->state = oho_jee_round_hop_up;
    return 1;
}

/* The same arguments. */
u32 oho_jee_circle(struct Actor *obj)
{
    if (obj->work.sway.count == 0)
    {
        obj->work.sway.side = mt19937_next() & 1;
        obj->work.sway.count = 3;
        obj->work.sway.speed = 2;
    }

    if (obj->work.sway.side != 0)
        obj->work.sway.speed = -obj->work.sway.speed;
    obj->state = oho_jee_circle_hop_up;
    return 1;
}

void oho_jee_round_set_off(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        play_sound(SE_OHO_JEE_CIRCLES, -1);
        PLAY(obj, OHO_JEE_SPINS);
        obj->onEnd = actor_end_attack;
        obj->touchFlags.hitOnce = 0;
        obj->touchFlags.skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = oho_jee_round_touch;

        obj->state = oho_jee_round_begin;
    }
}

void oho_jee_round_hop_up(struct Actor *obj)
{
    PLAY(obj, OHO_JEE_HOPS);
    obj->targetX = PIXELS(3);
    obj->targetZ = FIXED(0.2);
    obj->state = oho_jee_round_hop_down;
}

void oho_jee_circle_hop_up(struct Actor *obj)
{
    PLAY(obj, OHO_JEE_HOPS);
    obj->targetX = PIXELS(3);
    obj->targetZ = FIXED(0.2);
    obj->state = oho_jee_circle_hop_down;
}

s32 oho_jee_round_touch(struct Actor *obj, struct Actor *bro, s32 face)
{
    enemy_attack_hit(obj, bro, FACE_UNKNOWN);

    switch (obj->work.sway.step)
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
