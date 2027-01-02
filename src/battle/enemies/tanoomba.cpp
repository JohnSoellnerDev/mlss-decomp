/* Attacks of the Tanoomba: it runs up and strikes, or jumps at the hero disguised as a bro. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/tanoomba.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* waits for a while that chance picks, then attacks */
enum StrikeWork
{
    STRIKE_COUNT,
    STRIKE_MIN_WAIT, /* frames */
    STRIKE_MAX_WAIT,
    STRIKE_TIMER /* before that: the gravity of its hop */
};

/* the tail of a Tanoomba that looks like a bro */
enum TailWork
{
    TAIL_WAS_HIT /* by a hammer */
};

enum TanoombaAction
{
    TANOOMBA_STANDS = 0,
    TANOOMBA_HOPS = 2, /* one picture */
    TANOOMBA_WALKS_UP = 3,
    TANOOMBA_RUNS = 4,       /* to the hero and back */
    TANOOMBA_SPINS_TAIL = 5, /* turns once around */
    TANOOMBA_WALKS_HOME = 6,
    TANOOMBA_BECOMES_MARIO = 7, /* head over heels */
    TANOOMBA_WAS_MARIO = 8,
    TANOOMBA_BECOMES_LUIGI = 9,
    TANOOMBA_WAS_LUIGI = 10
};

enum TanoombaSprite
{
    SPRITE_TANOOMBA = 0x4071, /* its own one, after it has looked like a bro */
    SPRITE_TANOOMBA_TAIL = 0x4072
};

enum TanoombaEffect
{
    EFFECT_TANOOMBA_BECOMES_MARIO = 0x1D5A, /* circles of smoke, and its leaf flies off */
    EFFECT_TANOOMBA_BECOMES_LUIGI = 0x1D6E,
    EFFECT_TANOOMBA_WAS_MARIO = 0x1D82, /* circles of smoke */
    EFFECT_TANOOMBA_WAS_LUIGI = 0x1D90
};

enum TanoombaHitbox
{
    HITBOX_TANOOMBA_TAIL = 0x1810
};

static void tanoomba_strike_hop_up(Actor *obj);
static void tanoomba_mimic_ready(Actor *obj);
static void tanoomba_mimic_next_hop(Actor *obj);
static void tanoomba_mimic_hop_closer(Actor *obj);
static void tanoomba_mimic_hop_in_front(Actor *obj);
static void tanoomba_mimic_hop_fly(Actor *obj);
static void tanoomba_mimic_stomp(Actor *obj);
static void tanoomba_mimic_jump_home(Actor *obj);
static void tanoomba_mimic_fly_home(Actor *obj);
static void tanoomba_mimic_fall(Actor *obj);

static void tanoomba_strike_choose_wait(Actor *obj);
static void tanoomba_strike_run(Actor *obj);
static void tanoomba_strike_arrive(Actor *obj);
static void tanoomba_strike_hit(Actor *obj);
static void tanoomba_strike_end(Actor *obj);
static s32 tanoomba_strike_touch(Actor *obj, Actor *partner, s32 face);
static s32 tanoomba_strike_hit_by_jump(Actor *obj, Actor *other, s32 face);
static void tanoomba_mimic_end(Actor *obj);
static s32 tanoomba_tail_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void tanoomba_mimic_unmasked(Actor *obj);

static void tanoomba_strike_hop_down(Actor *obj)
{
    obj->pos.z += obj->targetZ;
    obj->targetZ -= obj->work[STRIKE_TIMER];

    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        sprite_set_action(obj, TANOOMBA_WALKS_UP, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX + 48 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(1.5);
        obj->motionStart = 0;
        start_motion(obj);

        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = tanoomba_strike_touch;
        obj->handlers[CONTACT_JUMP] = tanoomba_strike_hit_by_jump;
        obj->state = tanoomba_strike_choose_wait;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

/* ==========================================================================
 * Tanoomba's strike: the step back and the hop
 * ========================================================================== */

static void tanoomba_strike_step_back(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, TANOOMBA_RUNS, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX + 48 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(1.5);
        obj->motionStart = 0;
        start_motion(obj);

        s32 movesLeft = obj->work[STRIKE_COUNT] - 1;
        obj->work[STRIKE_COUNT] = movesLeft;
        obj->state = movesLeft > 0 ? tanoomba_strike_choose_wait : tanoomba_strike_end;
    }
}

/* The arguments: how many strikes (0: 1 to 4) and the shortest and longest wait before each. */
bool tanoomba_strike(Actor *obj)
{
    if (obj->work[STRIKE_COUNT] == 0)
    {
        obj->work[STRIKE_COUNT] = (mt19937_next() & 3) + 1;
        obj->work[STRIKE_MIN_WAIT] = 20;
        obj->work[STRIKE_MAX_WAIT] = 60;
    }

    obj->state = tanoomba_strike_hop_up;
    return true;
}

static void tanoomba_strike_hop_up(Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, TANOOMBA_HOPS, SAME_SPRITE, 0);
        obj->targetZ = 3 * ONE_PIXEL;
        obj->work[STRIKE_TIMER] = 102;
        obj->state = tanoomba_strike_hop_down;
    }
}

/* ==========================================================================
 * Tanoomba disguised as a bro
 * ========================================================================== */

static void tanoomba_mimic_start(Actor *obj)
{
    if (is_unpacking() == 0)
    {
        play_sound(SE_BUMP, -1);

        if (obj->work[AIM_HERO] == PARTY_LUIGI)
        {
            sprite_set_action(obj, TANOOMBA_BECOMES_MARIO, SAME_SPRITE, 0);
            effect_spawn_at(EFFECT_TANOOMBA_BECOMES_MARIO, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
        }
        else
        {
            sprite_set_action(obj, TANOOMBA_BECOMES_LUIGI, SAME_SPRITE, 0);
            effect_spawn_at(EFFECT_TANOOMBA_BECOMES_LUIGI, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
        }

        obj->state = tanoomba_mimic_ready;
    }
}

/* Its tail is an actor of its own: the hammer has to hit it. targetX counts the hops left, targetY is the
 * hero it attacks (PARTY_*); it looks like the other one. */
static void tanoomba_mimic_ready(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        /* it looks like the other bro: Mario if it aims at Luigi, else Luigi */
        if (obj->work[AIM_HERO] == PARTY_LUIGI)
            sprite_set_action(obj, HERO_WIND_UP, SPRITE_MARIO, 0);
        else
            sprite_set_action(obj, HERO_WIND_UP, SPRITE_LUIGI, 0);

        Actor *child = actor_spawn(obj->part, SPRITE_TANOOMBA_TAIL, obj->baseX / ONE_PIXEL,
                                   obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
        obj->child = child;

        child->noShadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = 0;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;

        /* the tail can only be hit with a hammer, not by touching */
        child->drawGroup = obj->drawGroup;
        child->attached = 0;
        contact_list_add_enemy(child);
        child->handlers[CONTACT_BODY] = NULL;
        child->handlers[CONTACT_HAMMER] = tanoomba_tail_hit_by_hammer;
        child->state = NULL;
        child->work[TAIL_WAS_HIT] = 0;

        obj->targetX = 3;
        obj->targetY = obj->work[AIM_HERO];
        obj->state = tanoomba_mimic_next_hop;
    }
}

/* A hop of 40 frames. */
static void mimic_hop_start(Actor *obj, s32 distX, s32 distY, s32 peak)
{
    gSqrt(distX * distX + distY * distY);
    s32 curve = peak * ONE_PIXEL / (20 * 20);
    if (curve == 1)
        curve = 2;

    obj->work[ARC_CURVE] = -curve;
    obj->work[ARC_FRAMES] = 40;
    obj->work[ARC_DX] = distX;
    obj->work[ARC_DY] = distY;
    obj->timer = 0;
}

/* He is hit and falls down. */
static void mimic_start_fall(Actor *obj, Actor *shadow)
{
    obj->work[FALL_SPEED] = Q8(3.0);
    obj->work[FALL_GRAVITY] = Q8(0.4);
    obj->state = tanoomba_mimic_fall;
    actor_release(shadow);
}

/* The disguised Tanoomba picks its next hop, and a hit on its tail makes it fall. The last hop is the big
 * one, which ends in a stomp on the hero. */
static void tanoomba_mimic_next_hop(Actor *obj)
{
    Actor *child = obj->child;

    /* the tail was hit: the disguise falls */
    if (child->work[TAIL_WAS_HIT] != 0)
    {
        mimic_start_fall(obj, child);
        return;
    }

    if (obj->sprite->animDone)
    {
        /* The disguised Tanoomba uses the pictures of the hero it looks like, the one it does not attack. */
        if (obj->targetY == PARTY_LUIGI)
            sprite_set_action(obj, HERO_JUMP, SPRITE_MARIO, 0);
        else
            sprite_set_action(obj, HERO_JUMP, SPRITE_LUIGI, 0);

        /* a hop part of the way to the hero */
        if (obj->targetX > 1)
        {
            obj->state = tanoomba_mimic_hop_closer;
        }
        else if (obj->targetX == 1)
        {
            obj->state = tanoomba_mimic_hop_in_front;
        }
        else
        {
            /* the big hop: it comes down on the hero */
            play_sound(SE_HOP, -1);
            s32 peak = (mt19937_next() & 0xF) + 48;
            obj->targetZ = peak;

            s32 goalX = obj->target->part->homeX;
            s32 goalY = obj->target->part->homeY;
            obj->dx = obj->baseX / ONE_PIXEL;
            obj->dy = obj->baseY / ONE_PIXEL;

            /* 40 frames from (u.dx, dy) to the goal, peak pixels high */
            s32 distX = goalX - obj->dx * ONE_PIXEL;
            s32 distY = goalY - obj->dy * ONE_PIXEL;
            mimic_hop_start(obj, distX, distY, peak);
            obj->state = tanoomba_mimic_stomp;
        }
    }
}

/* A part of the way, into a row that chance picks. */
static void tanoomba_mimic_hop_closer(Actor *obj)
{
    Actor *child = obj->child;

    if (child->work[TAIL_WAS_HIT] != 0)
    {
        mimic_start_fall(obj, child);
    }
    else
    {
        play_sound(SE_HOP, -1);
        s32 goalX = obj->target->part->homeX + 16 * ONE_PIXEL;
        s32 hopX = (obj->baseX - goalX) / (obj->targetX + 1);
        mt19937_next();
        s32 peak = (mt19937_next() & 0xF) + 48;
        obj->targetZ = peak;

        s32 distX = obj->baseX - hopX;
        s32 landY = ((mt19937_next() & 0x3F) + 80) * ONE_PIXEL;
        obj->dx = obj->baseX / ONE_PIXEL;
        obj->dy = obj->baseY / ONE_PIXEL;
        obj->dh = obj->baseZ / ONE_PIXEL;

        distX -= obj->dx * ONE_PIXEL;
        s32 distY = landY - obj->dy * ONE_PIXEL;
        mimic_hop_start(obj, distX, distY, peak);
        obj->state = tanoomba_mimic_hop_fly;
    }
}

/* The disguised Tanoomba hops to the place in front of the hero. A hit on its tail makes it fall instead. */
static void tanoomba_mimic_hop_in_front(Actor *obj)
{
    Actor *child = obj->child;

    if (child->work[TAIL_WAS_HIT] != 0)
    {
        mimic_start_fall(obj, child);
    }
    else
    {
        /* the hop: its goal is just in front of the hero */
        play_sound(SE_HOP, -1);
        s32 peak = (mt19937_next() & 0xF) + 48;
        obj->targetZ = peak;
        s32 goalX = obj->target->part->homeX + 28 * ONE_PIXEL;
        s32 goalY = obj->target->part->homeY;

        obj->dx = obj->baseX / ONE_PIXEL;
        obj->dy = obj->baseY / ONE_PIXEL;
        obj->dh = obj->baseZ / ONE_PIXEL;

        /* 40 frames from (u.dx, dy) to the goal, peak pixels high */
        s32 distX = goalX - obj->dx * ONE_PIXEL;
        s32 distY = goalY - obj->dy * ONE_PIXEL;
        mimic_hop_start(obj, distX, distY, peak);
        obj->state = tanoomba_mimic_hop_fly;
    }
}

/* The disguised Tanoomba flies along its hop, and its tail goes with it. A hit on the tail makes it fall. */
static void tanoomba_mimic_hop_fly(Actor *obj)
{
    Actor *child = obj->child;

    if (child->work[TAIL_WAS_HIT] != 0)
    {
        mimic_start_fall(obj, child);
    }
    else
    {
        /* the arc: the disguise and its tail move together */
        obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
        obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;
        s32 fromPeak = obj->timer - obj->work[ARC_FRAMES] / 2;

        obj->pos.z =
            (fromPeak * fromPeak) * obj->work[ARC_CURVE] + obj->targetZ * ONE_PIXEL + obj->dh * ONE_PIXEL;
        child->pos.x = obj->pos.x;
        child->pos.y = obj->pos.y;
        child->pos.z = obj->pos.z;
        obj->timer++;

        /* the top of the arc: the hero picture starts to fall */
        if (obj->timer == obj->work[ARC_FRAMES] / 2)
        {
            if (obj->targetY == PARTY_LUIGI)
            {
                sprite_set_action(obj, HERO_FALL, SPRITE_MARIO, 0);
                obj->sprite->endMode = ANIM_HOLD_LAST;
            }
            else
            {
                sprite_set_action(obj, HERO_FALL, SPRITE_LUIGI, 0);
                obj->sprite->endMode = ANIM_HOLD_LAST;
            }
        }

        /* the hop is over: the picture winds up again */
        if (obj->timer > obj->work[ARC_FRAMES])
        {
            /* The disguised Tanoomba uses the pictures of the hero it looks like, the one it does not
             * attack. */
            if (obj->targetY == PARTY_LUIGI)
                sprite_set_action(obj, HERO_WIND_UP, SPRITE_MARIO, 0);
            else
                sprite_set_action(obj, HERO_WIND_UP, SPRITE_LUIGI, 0);

            obj->targetX--;
            obj->pos.z = 0;
            obj->state = tanoomba_mimic_next_hop;
        }
    }
}

/* The disguised Tanoomba hops and comes down on the hero's place in a stomp. Its tail is let go then. */
static void tanoomba_mimic_stomp(Actor *obj)
{
    if (obj->child->work[TAIL_WAS_HIT] != 0)
    {
        mimic_start_fall(obj, obj->child);
    }
    else
    {
        /* the arc: the disguise comes down toward the hero */
        obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
        obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;
        obj->pos.z = (obj->timer - obj->work[ARC_FRAMES] / 2) * (obj->timer - obj->work[ARC_FRAMES] / 2) *
                         obj->work[ARC_CURVE] +
                     obj->targetZ * ONE_PIXEL + obj->dh * ONE_PIXEL;
        obj->child->pos.x = obj->pos.x;
        obj->child->pos.y = obj->pos.y;
        obj->child->pos.z = obj->pos.z;
        obj->timer++;

        /* the top of the arc: the hero picture falls */
        if (obj->timer == obj->work[ARC_FRAMES] / 2)
        {
            if (obj->targetY == PARTY_LUIGI)
            {
                sprite_set_action(obj, HERO_FALL, SPRITE_MARIO, 0);
                obj->sprite->endMode = ANIM_HOLD_LAST;
            }
            else
            {
                sprite_set_action(obj, HERO_FALL, SPRITE_LUIGI, 0);
                obj->sprite->endMode = ANIM_HOLD_LAST;
            }
        }

        /* low enough above the hero: the tail is let go, and the stomp begins */
        if (obj->timer > obj->work[ARC_FRAMES] / 2 && obj->pos.z < obj->target->part->homeZ + 24 * ONE_PIXEL)
        {
            actor_release(obj->child);
            obj->timer = 10;
            obj->pos.y = obj->target->part->homeY;
            obj->pos.x = obj->target->part->homeX;

            if (obj->targetY == PARTY_LUIGI)
            {
                sprite_set_action(obj, HERO_STOMP, SPRITE_MARIO, 0);
                obj->sprite->endMode = ANIM_HOLD_LAST;
            }
            else
            {
                sprite_set_action(obj, HERO_STOMP, SPRITE_LUIGI, 0);
                obj->sprite->endMode = ANIM_HOLD_LAST;
            }

            obj->state = tanoomba_mimic_jump_home;
        }
    }
}

/* After a short wait, Tanoomba hits the hero and jumps back to its place. */
static void tanoomba_mimic_jump_home(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        /* the stomp hits the hero */
        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);

        /* The disguised Tanoomba uses the pictures of the hero it looks like, the one it does not attack. */
        if (obj->targetY == PARTY_LUIGI)
            sprite_set_action(obj, HERO_JUMP, SPRITE_MARIO, 0);
        else
            sprite_set_action(obj, HERO_JUMP, SPRITE_LUIGI, 0);

        /* the jump back peaks 64 pixels high */
        s32 apex = 64;
        obj->targetZ = apex;
        s32 targetX = obj->part->homeX;
        s32 targetY = obj->part->homeY;
        obj->dx = obj->baseX / ONE_PIXEL;
        obj->dy = obj->baseY / ONE_PIXEL;

        s32 spanX = targetX - obj->dx * ONE_PIXEL;
        s32 spanY = targetY - obj->dy * ONE_PIXEL;

        /* the length of the jump depends on the distance home */
        s32 dist = gSqrt(spanX * spanX + spanY * spanY);
        s32 duration = dist / 0x400;
        s32 half = duration / 2;
        s32 curve = apex * ONE_PIXEL / (half * half);
        if (curve == 1)
            curve = 2;

        obj->work[ARC_CURVE] = -curve;
        obj->work[ARC_FRAMES] = duration;
        obj->work[ARC_DX] = spanX;
        obj->work[ARC_DY] = spanY;
        obj->timer = 0;
        obj->state = tanoomba_mimic_fly_home;
    }
}

/* Tanoomba flies on an arc back to its place and is seen as a Tanoomba again. */
static void tanoomba_mimic_fly_home(Actor *obj)
{
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;
    s32 fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z =
        fromMiddle * fromMiddle * obj->work[ARC_CURVE] + obj->targetZ * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    Actor *child = obj->child;
    child->pos.x = obj->pos.x;
    child->pos.y = obj->pos.y;
    child->pos.z = obj->pos.z;

    if (obj->timer == obj->work[ARC_FRAMES] / 2)
    {
        if (obj->targetY == PARTY_LUIGI)
        {
            sprite_set_action(obj, HERO_FALL, SPRITE_MARIO, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
        }
        else
        {
            sprite_set_action(obj, HERO_FALL, SPRITE_LUIGI, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
        }
    }

    /* at home it turns back into a Tanoomba */
    if (obj->timer > obj->work[ARC_FRAMES])
    {
        if (obj->targetY == PARTY_LUIGI)
        {
            sprite_set_action(obj, TANOOMBA_WAS_MARIO, SPRITE_TANOOMBA, 0);
            effect_spawn_at(EFFECT_TANOOMBA_WAS_MARIO, obj->part->homeX / ONE_PIXEL,
                            obj->part->homeY / ONE_PIXEL, obj->part->homeZ / ONE_PIXEL, obj);
        }
        else
        {
            sprite_set_action(obj, TANOOMBA_WAS_LUIGI, SPRITE_TANOOMBA, 0);
            effect_spawn_at(EFFECT_TANOOMBA_WAS_LUIGI, obj->part->homeX / ONE_PIXEL,
                            obj->part->homeY / ONE_PIXEL, obj->part->homeZ / ONE_PIXEL, obj);
        }

        obj->state = tanoomba_mimic_end;
    }
}

/* A hit on the disguise makes the fake Tanoomba fall down. On the ground it is seen as a Tanoomba. */
static void tanoomba_mimic_fall(Actor *obj)
{
    if (obj->pos.z > 0)
    {
        /* it falls and drifts to the side */
        obj->pos.x += Q8(1.2);
        obj->pos.z += obj->work[FALL_SPEED];
        obj->work[FALL_SPEED] -= obj->work[FALL_GRAVITY];
    }
    else
    {
        /* it lands at its own place */
        obj->pos.z = 0;

        if (obj->targetY == PARTY_LUIGI)
        {
            sprite_set_action(obj, TANOOMBA_WAS_MARIO, SAME_SPRITE, 0);
            effect_spawn_at(EFFECT_TANOOMBA_WAS_MARIO, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
        }
        else
        {
            sprite_set_action(obj, TANOOMBA_WAS_LUIGI, SAME_SPRITE, 0);
            effect_spawn_at(EFFECT_TANOOMBA_WAS_LUIGI, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
        }

        obj->state = tanoomba_mimic_unmasked;
    }
}

/* ==========================================================================
 * Tanoomba's strike: waiting, running and hitting
 * ========================================================================== */

bool tanoomba_mimic(Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = tanoomba_mimic_start;
    return true;
}

static void tanoomba_strike_choose_wait(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        s32 range = obj->work[STRIKE_MAX_WAIT] - obj->work[STRIKE_MIN_WAIT];
        obj->work[STRIKE_TIMER] = obj->work[STRIKE_MIN_WAIT] + mt19937_next() % range;
        obj->state = tanoomba_strike_run;
    }
}

static void tanoomba_strike_run(Actor *obj)
{
    if (--obj->work[STRIKE_TIMER] <= 0)
    {
        sprite_set_action(obj, TANOOMBA_RUNS, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX + 22 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = Q8(1.6);
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = tanoomba_strike_arrive;
    }
}

static void tanoomba_strike_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 12;
        obj->state = tanoomba_strike_hit;
    }
}

static void tanoomba_strike_hit(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, TANOOMBA_SPINS_TAIL, SAME_SPRITE, 0);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_TANOOMBA_TAIL);
        obj->state = tanoomba_strike_step_back;
        play_sound(SE_SWING, -1);
    }
}

static void tanoomba_strike_end(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, TANOOMBA_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 tanoomba_strike_touch(Actor *obj, Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = tanoomba_strike_arrive;
    return 0;
}

static s32 tanoomba_strike_hit_by_jump(Actor *obj, Actor *other, s32 face)
{
    u32 result = jump_contact_check(obj, other, face);

    if (result != CONTACT_PARRIED)
        return result;

    obj->state = enemy_go_home_when_there;
    return CONTACT_PARRIED;
}

static void tanoomba_mimic_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, TANOOMBA_STANDS, SPRITE_TANOOMBA, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 tanoomba_tail_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    obj->work[TAIL_WAS_HIT] = 1;
    return CONTACT_PARRIED;
}

static void tanoomba_mimic_unmasked(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        Actor *target = obj->target;

        bro_attack_hit(target, obj, obj->pos.x / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                       (target->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER |
                           HIT_COUNTER);
        sprite_set_action(obj, TANOOMBA_WALKS_HOME, SPRITE_TANOOMBA, 0);
        obj->state = enemy_go_home_when_there;
    }
}
