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
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum TanoombaAction
{
    TANOOMBA_STANDS = 0,
    TANOOMBA_HOPS = 2, /* one picture */
    TANOOMBA_WALKS_UP = 3,
    TANOOMBA_RUNS = 4, /* to the hero and back */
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

/* The tail was hit: the disguised Tanoomba falls down. */
static inline void tanoomba_unmask(struct Actor *obj, struct Actor *tail)
{
    obj->work.fall.speed = 0x300;
    obj->work.fall.gravity = 0x66;
    obj->state = tanoomba_mimic_fall;
    actor_release(tail);
}

/* The disguised Tanoomba uses the pictures of the hero it looks like, the one it does not attack. */
#define MIMIC_ACTION(obj, action)                            \
    {                                                        \
        if ((obj)->targetY == PARTY_LUIGI)                   \
            sprite_set_action(obj, action, SPRITE_MARIO, 0); \
        else                                                 \
            sprite_set_action(obj, action, SPRITE_LUIGI, 0); \
    }

/* The same; the last picture stays. */
#define MIMIC_ONCE(obj, action)                              \
    {                                                        \
        if ((obj)->targetY == PARTY_LUIGI)                   \
        {                                                    \
            sprite_set_action(obj, action, SPRITE_MARIO, 0); \
            (obj)->sprite->flags.mode = ANIM_HOLD_LAST;      \
        }                                                    \
        else                                                 \
        {                                                    \
            sprite_set_action(obj, action, SPRITE_LUIGI, 0); \
            (obj)->sprite->flags.mode = ANIM_HOLD_LAST;      \
        }                                                    \
    }

/* 40 frames from (u.dx, dy) to the goal, peak pixels high */
#define START_HOP(obj, goalX, goalY, peak)         \
    {                                              \
        s32 distX = (goalX) - PIXELS((obj)->u.dx); \
        s32 distY = (goalY) - PIXELS((obj)->dy);   \
        s32 curve;                                 \
                                                   \
        SQRT(distX * distX + distY * distY);       \
        curve = PIXELS(peak) / (20 * 20);          \
        if (curve == 1)                            \
            curve = 2;                             \
        (obj)->work.arc.curve = -curve;            \
        (obj)->work.arc.frames = 40;               \
        (obj)->work.arc.dx = distX;                \
        (obj)->work.arc.dy = distY;                \
    }

void tanoomba_strike_hop_down(struct Actor *obj)
{
    obj->posZ += obj->targetZ;
    obj->targetZ -= obj->work.strike.timer;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action(obj, TANOOMBA_WALKS_UP, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(48), obj->target->part->homeY, obj->baseZ, 0x180);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = tanoomba_strike_touch;
        obj->handlers[CONTACT_JUMP] = tanoomba_strike_hit_by_jump;
        obj->state = tanoomba_strike_choose_wait;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

void tanoomba_strike_step_back(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        s32 movesLeft;

        sprite_set_action(obj, TANOOMBA_RUNS, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(48), obj->target->part->homeY, obj->baseZ, 0x180);
        movesLeft = obj->work.strike.count - 1;
        obj->work.strike.count = movesLeft;
        obj->state = movesLeft > 0 ? tanoomba_strike_choose_wait : tanoomba_strike_end;
    }
}

void tanoomba_mimic_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        play_sound(SE_BUMP, -1);
        if (obj->work.aim.hero == PARTY_LUIGI)
        {
            sprite_set_action(obj, TANOOMBA_BECOMES_MARIO, 0, 0);
            effect_spawn_at(EFFECT_TANOOMBA_BECOMES_MARIO, BASE_PX(obj), obj);
        }
        else
        {
            sprite_set_action(obj, TANOOMBA_BECOMES_LUIGI, 0, 0);
            effect_spawn_at(EFFECT_TANOOMBA_BECOMES_LUIGI, BASE_PX(obj), obj);
        }
        obj->state = tanoomba_mimic_ready;
    }
}

/* Its tail is an actor of its own: the hammer has to hit it. targetX counts the hops left, targetY is the
 * hero it attacks (PARTY_*); it looks like the other one. */
void tanoomba_mimic_ready(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        if (obj->work.aim.hero == PARTY_LUIGI)
            sprite_set_action(obj, HERO_WIND_UP, SPRITE_MARIO, 0);
        else
            sprite_set_action(obj, HERO_WIND_UP, SPRITE_LUIGI, 0);
        child = actor_spawn(obj->part, SPRITE_TANOOMBA_TAIL, BASE_PX(obj), obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->flags.noShadow = 1;
        child->touchFlags.hitOnce = obj->touchFlags.hitOnce;
        child->touchFlags.skipHurt = 0;
        child->onEnd = actor_end_attack;
        share_attack(child, obj);
        child->drawGroup = obj->drawGroup;
        child->flags.attached = 0;
        contact_list_add_enemy(child);
        child->handlers[CONTACT_BODY] = NULL;
        child->handlers[CONTACT_HAMMER] = tanoomba_tail_hit_by_hammer;
        child->state = NULL;
        child->work.tail.wasHit = 0;
        obj->targetX = 3;
        obj->targetY = obj->work.aim.hero;
        obj->state = tanoomba_mimic_next_hop;
    }
}

void tanoomba_mimic_next_hop(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->work.tail.wasHit != 0)
    {
        tanoomba_unmask(obj, child);
        return;
    }
    if (obj->sprite->flags.animDone)
    {
        s32 peak;
        s32 goalX;
        s32 goalY;

        MIMIC_ACTION(obj, HERO_JUMP);
        if (obj->targetX > 1)
            obj->state = tanoomba_mimic_hop_closer;
        else if (obj->targetX == 1)
            obj->state = tanoomba_mimic_hop_in_front;
        else
        {
            play_sound(SE_HOP, -1);
            peak = (mt19937_next() & 0xF) + 48;
            obj->targetZ = peak;
            goalX = obj->target->part->homeX;
            goalY = obj->target->part->homeY;
            obj->u.dx = TO_PIXELS(obj->baseX);
            obj->dy = TO_PIXELS(obj->baseY);
            START_HOP(obj, goalX, goalY, peak);
            obj->timer = 0;
            obj->state = tanoomba_mimic_stomp;
        }
    }
}

/* A part of the way, into a row that chance picks. */
void tanoomba_mimic_hop_closer(struct Actor *obj)
{
    struct Actor *child = obj->child;
    s32 landY;

    if (child->work.tail.wasHit != 0)
    {
        tanoomba_unmask(obj, child);
    }
    else
    {
        s32 hopX;
        s32 peak;
        s32 distX;
        s32 distY;
        s32 curve;
        s32 goalX;

        play_sound(SE_HOP, -1);
        goalX = obj->target->part->homeX + PIXELS(16);
        hopX = (obj->baseX - goalX) / (obj->targetX + 1);
        mt19937_next();
        peak = (mt19937_next() & 0xF) + 48;
        obj->targetZ = peak;
        distX = obj->baseX - hopX;
        landY = PIXELS((mt19937_next() & 0x3F) + 80);
        ARC_FROM_BASE(obj);
        distX -= PIXELS(obj->u.dx);
        distY = landY - PIXELS(obj->dy);
        SQRT(distX * distX + distY * distY);
        curve = PIXELS(peak) / (20 * 20);
        SET_ARC(obj, curve, 40, distX, distY);
        obj->timer = 0;
        obj->state = tanoomba_mimic_hop_fly;
    }
}

void tanoomba_mimic_hop_in_front(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->work.tail.wasHit != 0)
    {
        tanoomba_unmask(obj, child);
    }
    else
    {
        s32 peak;
        s32 goalX;
        s32 goalY;

        play_sound(SE_HOP, -1);
        peak = (mt19937_next() & 0xF) + 48;
        obj->targetZ = peak;
        goalX = obj->target->part->homeX + PIXELS(28);
        goalY = obj->target->part->homeY;
        ARC_FROM_BASE(obj);
        START_HOP(obj, goalX, goalY, peak);
        obj->timer = 0;
        obj->state = tanoomba_mimic_hop_fly;
    }
}

void tanoomba_mimic_hop_fly(struct Actor *obj)
{
    struct Actor *child = obj->child;
    s32 fromPeak;

    if (child->work.tail.wasHit != 0)
    {
        tanoomba_unmask(obj, child);
    }
    else
    {
        ARC_MOVE(obj, obj);
        fromPeak = obj->timer - obj->work.arc.frames / 2;

        obj->posZ = (fromPeak * fromPeak) * obj->work.arc.curve + PIXELS(obj->targetZ) + PIXELS(obj->dh);
        child->posX = obj->posX;
        child->posY = obj->posY;
        child->posZ = obj->posZ;
        obj->timer++;
        if (obj->timer == obj->work.arc.frames / 2)
        {
            MIMIC_ONCE(obj, HERO_FALL);
        }
        if (obj->timer > obj->work.arc.frames)
        {
            MIMIC_ACTION(obj, HERO_WIND_UP);
            obj->targetX--;
            obj->posZ = 0;
            obj->state = tanoomba_mimic_next_hop;
        }
    }
}

void tanoomba_mimic_stomp(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->work.tail.wasHit != 0)
    {
        tanoomba_unmask(obj, child);
    }
    else
    {
        ARC_MOVE(obj, obj);
        obj->posZ = (obj->timer - obj->work.arc.frames / 2) * (obj->timer - obj->work.arc.frames / 2) *
                        obj->work.arc.curve +
                    PIXELS(obj->targetZ) + PIXELS(obj->dh);
        child->posX = obj->posX;
        child->posY = obj->posY;
        child->posZ = obj->posZ;
        obj->timer++;
        if (obj->timer == obj->work.arc.frames / 2)
        {
            MIMIC_ONCE(obj, HERO_FALL);
        }
        if (obj->timer > obj->work.arc.frames / 2 && obj->posZ < obj->target->part->homeZ + PIXELS(24))
        {
            actor_release(obj->child);
            obj->timer = 10;
            obj->posY = obj->target->part->homeY;
            obj->posX = obj->target->part->homeX;
            MIMIC_ONCE(obj, HERO_STOMP);
            obj->state = tanoomba_mimic_jump_home;
        }
    }
}

void tanoomba_mimic_jump_home(struct Actor *obj)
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
        MIMIC_ACTION(obj, HERO_JUMP);
        apex = 64;
        obj->targetZ = apex;
        targetX = obj->part->homeX;
        targetY = obj->part->homeY;
        obj->u.dx = TO_PIXELS(obj->baseX);
        obj->dy = TO_PIXELS(obj->baseY);
        spanX = targetX - PIXELS(obj->u.dx);
        spanY = targetY - PIXELS(obj->dy);
        dist = SQRT(spanX * spanX + spanY * spanY);
        duration = dist / 0x400;
        half = duration / 2;
        curve = PIXELS(apex) / (half * half);
        SET_ARC(obj, curve, duration, spanX, spanY);
        obj->timer = 0;
        obj->state = tanoomba_mimic_fly_home;
    }
}

void tanoomba_mimic_fly_home(struct Actor *obj)
{
    struct Actor *child;
    struct ActorPart *part;

    FLY_ARC_TO(obj, PIXELS(obj->targetZ));
    child = obj->child;
    child->posX = obj->posX;
    child->posY = obj->posY;
    child->posZ = obj->posZ;
    if (obj->timer == obj->work.arc.frames / 2)
    {
        MIMIC_ONCE(obj, HERO_FALL);
    }
    if (obj->timer > obj->work.arc.frames)
    {
        if (obj->targetY == PARTY_LUIGI)
        {
            sprite_set_action(obj, TANOOMBA_WAS_MARIO, SPRITE_TANOOMBA, 0);
            part = obj->part;
            effect_spawn_at(EFFECT_TANOOMBA_WAS_MARIO, HOME_PX(part), obj);
        }
        else
        {
            sprite_set_action(obj, TANOOMBA_WAS_LUIGI, SPRITE_TANOOMBA, 0);
            part = obj->part;
            effect_spawn_at(EFFECT_TANOOMBA_WAS_LUIGI, HOME_PX(part), obj);
        }
        obj->state = tanoomba_mimic_end;
    }
}

void tanoomba_mimic_fall(struct Actor *obj)
{
    if (obj->posZ > 0)
    {
        obj->posX += 0x133;
        obj->posZ += obj->work.fall.speed;
        obj->work.fall.speed -= obj->work.fall.gravity;
    }
    else
    {
        obj->posZ = 0;
        if (obj->targetY == PARTY_LUIGI)
        {
            sprite_set_action(obj, TANOOMBA_WAS_MARIO, 0, 0);
            effect_spawn_at(EFFECT_TANOOMBA_WAS_MARIO, BASE_PX(obj), obj);
        }
        else
        {
            sprite_set_action(obj, TANOOMBA_WAS_LUIGI, 0, 0);
            effect_spawn_at(EFFECT_TANOOMBA_WAS_LUIGI, BASE_PX(obj), obj);
        }
        obj->state = tanoomba_mimic_unmasked;
    }
}

void tanoomba_mimic_unmasked(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct Actor *target = obj->target;

        bro_attack_hit(target, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
                       HIT_BY(target) | HIT_HAMMER | HIT_COUNTER);
        sprite_set_action(obj, TANOOMBA_WALKS_HOME, SPRITE_TANOOMBA, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 tanoomba_tail_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = hammer_contact_check(obj, partner, face);

    if (missed != CONTACT_PARRIED)
        return missed;
    obj->work.tail.wasHit = 1;
    return CONTACT_PARRIED;
}

void tanoomba_mimic_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, TANOOMBA_STANDS, SPRITE_TANOOMBA, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 tanoomba_strike_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face)
{
    u32 result = jump_contact_check(obj, other, face);

    if (result != CONTACT_PARRIED)
        return result;
    obj->state = enemy_go_home_when_there;
    return CONTACT_PARRIED;
}

s32 tanoomba_strike_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    obj->state = tanoomba_strike_arrive;
    return 0;
}

void tanoomba_strike_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, TANOOMBA_WALKS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void tanoomba_strike_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 12;
        obj->state = tanoomba_strike_hit;
    }
}

void tanoomba_strike_choose_wait(struct Actor *obj)
{
    s32 range;

    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        range = obj->work.strike.maxWait - obj->work.strike.minWait;
        obj->work.strike.timer = obj->work.strike.minWait + mt19937_next() % range;
        obj->state = tanoomba_strike_run;
    }
}

u32 tanoomba_mimic(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = tanoomba_mimic_start;
    return 1;
}

/* The arguments: how many strikes (0: 1 to 4) and the shortest and longest wait before each. */
u32 tanoomba_strike(struct Actor *obj)
{
    if (obj->work.strike.count == 0)
    {
        obj->work.strike.count = (mt19937_next() & 3) + 1;
        obj->work.strike.minWait = 20;
        obj->work.strike.maxWait = 60;
    }
    obj->state = tanoomba_strike_hop_up;
    return 1;
}

void tanoomba_strike_hit(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, TANOOMBA_SPINS_TAIL, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_TANOOMBA_TAIL);
        obj->state = tanoomba_strike_step_back;
        play_sound(SE_SWING, -1);
    }
}

void tanoomba_strike_run(struct Actor *obj)
{
    if (--obj->work.strike.timer <= 0)
    {
        sprite_set_action(obj, TANOOMBA_RUNS, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(22), obj->target->part->homeY, obj->baseZ, 0x199);
        obj->state = tanoomba_strike_arrive;
    }
}

void tanoomba_strike_hop_up(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, TANOOMBA_HOPS, 0, 0);
        obj->targetZ = PIXELS(3);
        obj->work.strike.timer = 0x66;
        obj->state = tanoomba_strike_hop_down;
    }
}
