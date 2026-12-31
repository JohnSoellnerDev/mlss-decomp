/* Attacks of the Tanoomba: it runs up and strikes, or jumps at the hero disguised as a bro. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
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

static void tanoomba_strike_hop_up(struct Actor *obj);
static void tanoomba_mimic_ready(struct Actor *obj);
static void tanoomba_mimic_next_hop(struct Actor *obj);
static void tanoomba_mimic_hop_closer(struct Actor *obj);
static void tanoomba_mimic_hop_in_front(struct Actor *obj);
static void tanoomba_mimic_hop_fly(struct Actor *obj);
static void tanoomba_mimic_stomp(struct Actor *obj);
static void tanoomba_mimic_jump_home(struct Actor *obj);
static void tanoomba_mimic_fly_home(struct Actor *obj);
static void tanoomba_mimic_fall(struct Actor *obj);
static void tanoomba_strike_choose_wait(struct Actor *obj);
static void tanoomba_strike_run(struct Actor *obj);
static void tanoomba_strike_arrive(struct Actor *obj);
static void tanoomba_strike_hit(struct Actor *obj);
static void tanoomba_strike_end(struct Actor *obj);
static s32 tanoomba_strike_touch(struct Actor *obj, struct Actor *partner, s32 face);
static s32 tanoomba_strike_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face);
static void tanoomba_mimic_end(struct Actor *obj);
static s32 tanoomba_tail_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void tanoomba_mimic_unmasked(struct Actor *obj);

static void tanoomba_strike_hop_down(struct Actor *obj)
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
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion(obj);

        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = tanoomba_strike_touch;
        obj->handlers[CONTACT_JUMP] = tanoomba_strike_hit_by_jump;
        obj->state = tanoomba_strike_choose_wait;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

static void tanoomba_strike_step_back(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        s32 movesLeft;

        sprite_set_action(obj, TANOOMBA_RUNS, SAME_SPRITE, 0);

        obj->targetX = obj->target->part->homeX + 48 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion(obj);

        movesLeft = obj->work[STRIKE_COUNT] - 1;
        obj->work[STRIKE_COUNT] = movesLeft;

        obj->state = movesLeft > 0 ? tanoomba_strike_choose_wait : tanoomba_strike_end;
    }
}

/* The arguments: how many strikes (0: 1 to 4) and the shortest and longest wait before each. */
u32 tanoomba_strike(struct Actor *obj)
{
    if (obj->work[STRIKE_COUNT] == 0)
    {
        obj->work[STRIKE_COUNT] = (mt19937_next() & 3) + 1;
        obj->work[STRIKE_MIN_WAIT] = 20;
        obj->work[STRIKE_MAX_WAIT] = 60;
    }

    obj->state = tanoomba_strike_hop_up;
    return 1;
}

static void tanoomba_strike_hop_up(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, TANOOMBA_HOPS, SAME_SPRITE, 0);
        obj->targetZ = 3 * ONE_PIXEL;
        obj->work[STRIKE_TIMER] = 102;
        obj->state = tanoomba_strike_hop_down;
    }
}

static void tanoomba_mimic_start(struct Actor *obj)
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
static void tanoomba_mimic_ready(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->animDone)
    {
        if (obj->work[AIM_HERO] == PARTY_LUIGI)
            sprite_set_action(obj, HERO_WIND_UP, SPRITE_MARIO, 0);
        else
            sprite_set_action(obj, HERO_WIND_UP, SPRITE_LUIGI, 0);

        child = actor_spawn(obj->part, SPRITE_TANOOMBA_TAIL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
        obj->child = child;
        child->noShadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = 0;
        child->onEnd = actor_end_attack;

        child->attack = obj->attack;
        child->target = obj->target;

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
static void mimic_hop_start(struct Actor *obj, s32 distX, s32 distY, s32 peak)
{
    s32 curve;

    gSqrt(distX * distX + distY * distY);
    curve = peak * ONE_PIXEL / (20 * 20);
    if (curve == 1)
        curve = 2;
    obj->work[ARC_CURVE] = -curve;
    obj->work[ARC_FRAMES] = 40;
    obj->work[ARC_DX] = distX;
    obj->work[ARC_DY] = distY;
    obj->timer = 0;
}

/* He is hit and falls down. */
static void mimic_start_fall(struct Actor *obj, struct Actor *shadow)
{
    obj->work[FALL_SPEED] = 0x300;
    obj->work[FALL_GRAVITY] = 0x66;
    obj->state = tanoomba_mimic_fall;
    actor_release(shadow);
}

static void tanoomba_mimic_next_hop(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->work[TAIL_WAS_HIT] != 0)
    {
        mimic_start_fall(obj, child);

        return;
    }

    if (obj->sprite->animDone)
    {
        s32 peak;
        s32 goalX;
        s32 goalY;

        /* The disguised Tanoomba uses the pictures of the hero it looks like, the one it does not attack. */
        if (obj->targetY == PARTY_LUIGI)
            sprite_set_action(obj, HERO_JUMP, SPRITE_MARIO, 0);
        else
            sprite_set_action(obj, HERO_JUMP, SPRITE_LUIGI, 0);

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
            play_sound(SE_HOP, -1);

            peak = (mt19937_next() & 0xF) + 48;
            obj->targetZ = peak;
            goalX = obj->target->part->homeX;
            goalY = obj->target->part->homeY;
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
static void tanoomba_mimic_hop_closer(struct Actor *obj)
{
    struct Actor *child = obj->child;
    s32 landY;

    if (child->work[TAIL_WAS_HIT] != 0)
    {
        mimic_start_fall(obj, child);
    }
    else
    {
        s32 hopX;
        s32 peak;
        s32 distX;
        s32 distY;
        s32 goalX;

        play_sound(SE_HOP, -1);

        goalX = obj->target->part->homeX + 16 * ONE_PIXEL;
        hopX = (obj->baseX - goalX) / (obj->targetX + 1);
        mt19937_next();
        peak = (mt19937_next() & 0xF) + 48;
        obj->targetZ = peak;
        distX = obj->baseX - hopX;
        landY = ((mt19937_next() & 0x3F) + 80) * ONE_PIXEL;

        obj->dx = obj->baseX / ONE_PIXEL;
        obj->dy = obj->baseY / ONE_PIXEL;
        obj->dh = obj->baseZ / ONE_PIXEL;

        distX -= obj->dx * ONE_PIXEL;
        distY = landY - obj->dy * ONE_PIXEL;
        mimic_hop_start(obj, distX, distY, peak);

        obj->state = tanoomba_mimic_hop_fly;
    }
}

static void tanoomba_mimic_hop_in_front(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->work[TAIL_WAS_HIT] != 0)
    {
        mimic_start_fall(obj, child);
    }
    else
    {
        s32 peak;
        s32 goalX;
        s32 goalY;

        play_sound(SE_HOP, -1);
        peak = (mt19937_next() & 0xF) + 48;
        obj->targetZ = peak;
        goalX = obj->target->part->homeX + 28 * ONE_PIXEL;
        goalY = obj->target->part->homeY;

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

static void tanoomba_mimic_hop_fly(struct Actor *obj)
{
    struct Actor *child = obj->child;
    s32 fromPeak;

    if (child->work[TAIL_WAS_HIT] != 0)
    {
        mimic_start_fall(obj, child);
    }
    else
    {
        obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
        obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

        fromPeak = obj->timer - obj->work[ARC_FRAMES] / 2;

        obj->pos.z =
            (fromPeak * fromPeak) * obj->work[ARC_CURVE] + obj->targetZ * ONE_PIXEL + obj->dh * ONE_PIXEL;
        child->pos.x = obj->pos.x;
        child->pos.y = obj->pos.y;
        child->pos.z = obj->pos.z;

        obj->timer++;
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

        if (obj->timer > obj->work[ARC_FRAMES])
        {
            /* The disguised Tanoomba uses the pictures of the hero it looks like, the one it does not attack. */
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

static void tanoomba_mimic_stomp(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->work[TAIL_WAS_HIT] != 0)
    {
        mimic_start_fall(obj, child);
    }
    else
    {
        obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
        obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

        obj->pos.z = (obj->timer - obj->work[ARC_FRAMES] / 2) * (obj->timer - obj->work[ARC_FRAMES] / 2) *
                         obj->work[ARC_CURVE] +
                     obj->targetZ * ONE_PIXEL + obj->dh * ONE_PIXEL;

        child->pos.x = obj->pos.x;
        child->pos.y = obj->pos.y;
        child->pos.z = obj->pos.z;

        obj->timer++;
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

static void tanoomba_mimic_jump_home(struct Actor *obj)
{
    s32 targetX;
    s32 targetY;
    s32 spanX;
    s32 spanY;
    s32 dist;
    s32 duration;
    s32 half;
    s32 curve;
    s32 apex;

    if (--obj->timer <= 0)
    {
        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);

        /* The disguised Tanoomba uses the pictures of the hero it looks like, the one it does not attack. */
        if (obj->targetY == PARTY_LUIGI)
            sprite_set_action(obj, HERO_JUMP, SPRITE_MARIO, 0);
        else
            sprite_set_action(obj, HERO_JUMP, SPRITE_LUIGI, 0);

        apex = 64;
        obj->targetZ = apex;

        targetX = obj->part->homeX;
        targetY = obj->part->homeY;
        obj->dx = obj->baseX / ONE_PIXEL;
        obj->dy = obj->baseY / ONE_PIXEL;

        spanX = targetX - obj->dx * ONE_PIXEL;
        spanY = targetY - obj->dy * ONE_PIXEL;
        dist = gSqrt(spanX * spanX + spanY * spanY);
        duration = dist / 0x400;
        half = duration / 2;
        curve = apex * ONE_PIXEL / (half * half);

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

static void tanoomba_mimic_fly_home(struct Actor *obj)
{
    struct Actor *child;

    s32 fromMiddle;

    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z =
        fromMiddle * fromMiddle * obj->work[ARC_CURVE] + obj->targetZ * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    child = obj->child;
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

static void tanoomba_mimic_fall(struct Actor *obj)
{
    if (obj->pos.z > 0)
    {
        obj->pos.x += 0x133;
        obj->pos.z += obj->work[FALL_SPEED];
        obj->work[FALL_SPEED] -= obj->work[FALL_GRAVITY];
    }
    else
    {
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

u32 tanoomba_mimic(struct Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = tanoomba_mimic_start;
    return 1;
}

static void tanoomba_strike_choose_wait(struct Actor *obj)
{
    s32 range;

    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        range = obj->work[STRIKE_MAX_WAIT] - obj->work[STRIKE_MIN_WAIT];
        obj->work[STRIKE_TIMER] = obj->work[STRIKE_MIN_WAIT] + mt19937_next() % range;
        obj->state = tanoomba_strike_run;
    }
}

static void tanoomba_strike_run(struct Actor *obj)
{
    if (--obj->work[STRIKE_TIMER] <= 0)
    {
        sprite_set_action(obj, TANOOMBA_RUNS, SAME_SPRITE, 0);

        obj->targetX = obj->target->part->homeX + 22 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x199;
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = tanoomba_strike_arrive;
    }
}

static void tanoomba_strike_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 12;
        obj->state = tanoomba_strike_hit;
    }
}

static void tanoomba_strike_hit(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, TANOOMBA_SPINS_TAIL, SAME_SPRITE, 0);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_TANOOMBA_TAIL);
        obj->state = tanoomba_strike_step_back;
        play_sound(SE_SWING, -1);
    }
}

static void tanoomba_strike_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, TANOOMBA_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 tanoomba_strike_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = tanoomba_strike_arrive;
    return 0;
}

static s32 tanoomba_strike_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face)
{
    u32 result = jump_contact_check(obj, other, face);

    if (result != CONTACT_PARRIED)
        return result;

    obj->state = enemy_go_home_when_there;
    return CONTACT_PARRIED;
}

static void tanoomba_mimic_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, TANOOMBA_STANDS, SPRITE_TANOOMBA, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 tanoomba_tail_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    obj->work[TAIL_WAS_HIT] = 1;
    return CONTACT_PARRIED;
}

static void tanoomba_mimic_unmasked(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        struct Actor *target = obj->target;

        bro_attack_hit(target, obj, obj->pos.x / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                       (target->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER |
                           HIT_COUNTER);
        sprite_set_action(obj, TANOOMBA_WALKS_HOME, SPRITE_TANOOMBA, 0);
        obj->state = enemy_go_home_when_there;
    }
}
