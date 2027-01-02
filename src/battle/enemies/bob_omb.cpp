/* Attacks of the Bob-omb and the Time Bob-omb. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/bob_omb.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

enum DropWork
{
    DROP_DISTANCE, /* how far from the target it stops, in pixels */
    DROP_SPEED,
    DROP_FALL_SPEED,
    DROP_GRAVITY
};

/* Which of the two it is: kept in u.dx */
enum BobOmbKind
{
    BOB_OMB = 0,
    TIME_BOB_OMB = 1
};

/* Both have the same actions. */
enum BobOmbAction
{
    BOB_OMB_HOPS = 2,
    BOB_OMB_WALKS = 3,
    BOB_OMB_WAITS = 4,
    BOB_OMB_RUNS = 5,
    BOB_OMB_EXPLODES = 6,
    BOB_OMB_FALLS_OVER = 7,
    BOB_OMB_GETS_UP = 8,
    BOB_OMB_WALKS_HOME = 9
};

enum BobOmbEffect
{
    EFFECT_BOB_OMB_EXPLODES = 0x1C8A,
    EFFECT_BOB_OMB_DUST = 0x1C9F,
    EFFECT_BOB_OMB_FALLS_OVER = 0x1CA8,   /* two small clouds */
    EFFECT_TIME_BOB_OMB_EXPLODES = 0x1CB1 /* the same explosion twice */
};

static void bob_omb_run(Actor *obj);
static void bob_omb_explode(Actor *obj);
static void bob_omb_hop_up(Actor *obj);
static void bob_omb_arrive(Actor *obj);
static void bob_omb_gone(Actor *obj);
static s32 bob_omb_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void bob_omb_stumble(Actor *obj);
static void bob_omb_stumble_end(Actor *obj);

/* The Bob-omb drops to the ground and walks off. */
static void bob_omb_hop_down(Actor *obj)
{
    obj->pos.z += obj->work[DROP_FALL_SPEED];
    obj->work[DROP_FALL_SPEED] -= obj->work[DROP_GRAVITY];

    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        sprite_set_action(obj, BOB_OMB_WALKS, SAME_SPRITE, 0);

        /* to its distance from the target, or to the place picked for it */
        if (obj->dx == BOB_OMB)
        {
            obj->targetX = obj->target->part->homeX + obj->work[DROP_DISTANCE] * ONE_PIXEL;
            obj->targetY = obj->target->part->homeY;
            obj->motionSpeed = Q8(1.0);
        }
        else
        {
            obj->targetX = obj->work[PLACE_X];
            obj->targetY = obj->work[PLACE_Y];
            obj->motionSpeed = Q8(1.0);
        }

        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 20;
        obj->state = bob_omb_arrive;

        if (obj->dx == BOB_OMB)
            play_sound(SE_ENEMY_RUN, -1);
        else
            play_sound(SE_ENEMY_RUN, -1);
    }
}

/* The Time Bob-omb runs to the middle between the heroes and hits both; no hammer stops it. */
static void bob_omb_set_off(Actor *obj)
{
    /* the run starts when the animation is done and the timer has run out */
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, BOB_OMB_RUNS, SAME_SPRITE, 0);

        /* the run goes to the target's home, or else to the middle at x 48 */
        if (obj->dx == BOB_OMB)
        {
            obj->targetX = obj->target->part->homeX;
            obj->targetY = obj->target->part->homeY;
            obj->motionSpeed = obj->work[DROP_SPEED];
        }
        else
        {
            obj->targetX = 48 * ONE_PIXEL;
            obj->targetY = obj->baseY;
            obj->motionSpeed = Q8(2.0);
        }

        obj->motionStart = 0;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        start_motion(obj);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = NULL;
        obj->timer = 15;

        if (obj->dx == BOB_OMB)
            obj->handlers[CONTACT_HAMMER] = bob_omb_hit_by_hammer;

        obj->state = bob_omb_run;

        if (obj->dx == BOB_OMB)
            play_sound(SE_ENEMY_RUN, -1);
        else
            play_sound(SE_ENEMY_RUN, -1);
    }
}

/* If the hero is out of reach by then, the Bob-omb stumbles instead. */
static void bob_omb_run(Actor *obj)
{
    s16 kind = obj->dx;

    if (kind == BOB_OMB && obj->target->part->locked)
    {
        obj->state = bob_omb_stumble;
        obj->work[DROP_FALL_SPEED] = Q8(2.5);
        obj->work[DROP_GRAVITY] = Q8(0.4);
        obj->motionLeft = kind; /* 0 */
        sprite_set_action(obj, BOB_OMB_FALLS_OVER, SAME_SPRITE, 0);
        sound_stop_song(SE_ENEMY_RUN);
        return;
    }

    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_BOB_OMB_DUST, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 15;
    }

    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, BOB_OMB_EXPLODES, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_VANISH;
        obj->state = bob_omb_explode;

        if (obj->dx == BOB_OMB)
        {
            sound_stop_song(SE_ENEMY_RUN);
            play_sound(SE_BLAST, -1);
        }
        else
        {
            sound_stop_song(SE_ENEMY_RUN);
            play_sound(SE_FLY_BACK, -1);
        }
    }
}

/* When its animation ends, the Bob-omb explodes: a Bob-omb hurts its target, a timed one hurts both
 * heroes. */
static void bob_omb_explode(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->dx == BOB_OMB)
        {
            enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
        }
        else
        {
            Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
            Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

            /* a hero who is still up gets the hit */
            if (mario->part->hp != 0)
                enemy_attack_hit(obj, mario, FACE_UNKNOWN);
            if (luigi->part->hp != 0)
                enemy_attack_hit(obj, luigi, FACE_UNKNOWN);
        }

        /* the explosion effect of a timed Bob-omb is its own */
        if (obj->dx == BOB_OMB)
        {
            effect_spawn_at(EFFECT_BOB_OMB_EXPLODES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                            obj->baseZ / ONE_PIXEL, obj);
        }
        else
        {
            effect_spawn_at(EFFECT_TIME_BOB_OMB_EXPLODES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                            obj->baseZ / ONE_PIXEL, obj);
        }

        /* then the Bob-omb goes, after 20 frames */
        obj->timer = 20;
        obj->state = bob_omb_gone;
    }
}

bool bob_omb_run_and_explode(Actor *obj)
{
    if (obj->work[DROP_DISTANCE] == 0)
    {
        obj->work[DROP_DISTANCE] = 72;
        obj->work[DROP_SPEED] = Q8(2.0);
    }

    obj->dx = BOB_OMB;
    obj->state = bob_omb_hop_up;
    return true;
}

/* For the Time Bob-omb the arguments are the place it stops at first, for the Bob-omb the distance from the
 * hero and the speed. */
bool time_bob_omb_run_and_explode(Actor *obj)
{
    obj->dx = TIME_BOB_OMB;
    obj->state = bob_omb_hop_up;
    return true;
}

static void bob_omb_hop_up(Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, BOB_OMB_HOPS, SAME_SPRITE, 0);
        obj->work[DROP_FALL_SPEED] = Q8(3.0);
        obj->work[DROP_GRAVITY] = Q8(0.4);
        obj->state = bob_omb_hop_down;
    }
}

static void bob_omb_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->dx == BOB_OMB)
            sound_stop_song(SE_ENEMY_RUN);
        else
            sound_stop_song(SE_ENEMY_RUN);

        sprite_set_action(obj, BOB_OMB_WAITS, SAME_SPRITE, 0);

        if (obj->dx == BOB_OMB)
            obj->timer = 4;
        else
            obj->timer = 4;

        obj->state = bob_omb_set_off;
    }
}

static void bob_omb_gone(Actor *obj)
{
    if (--obj->timer > 0)
        return;

    part_release(obj->part);
    part_leave_ring(obj->part);
}

static s32 bob_omb_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    if (obj->dx == BOB_OMB)
        sound_stop_song(SE_ENEMY_RUN);
    else
        sound_stop_song(SE_ENEMY_RUN);

    obj->motionLeft = 0;
    obj->state = bob_omb_run;
    return CONTACT_PARRIED;
}

static void bob_omb_stumble(Actor *obj)
{
    obj->pos.x -= Q8(0.5);
    obj->pos.z += obj->work[DROP_FALL_SPEED];
    obj->work[DROP_FALL_SPEED] -= obj->work[DROP_GRAVITY];

    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        effect_spawn_at(EFFECT_BOB_OMB_FALLS_OVER, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL, obj);
        sprite_set_action(obj, BOB_OMB_GETS_UP, SAME_SPRITE, 0);
        obj->state = bob_omb_stumble_end;
    }
}

static void bob_omb_stumble_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOB_OMB_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}
