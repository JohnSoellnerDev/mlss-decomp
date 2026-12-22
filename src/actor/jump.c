/* Attacks of the Tanoomba (runs up and strikes, or jumps at the hero disguised as a bro), the Troopeas and the
 * Dry Bones (run into the hero) and the Paratroopeas (dive at it). */

#include "global.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "system/ram_routines.h"
#include "actor/actor_motion.h"
#include "actor/jump.h"
#include "effect/particle_points.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"
#include "actor/actor_inline.h"

/* The tail was hit: the disguised Tanoomba falls down. */
static inline void tanoomba_unmask(struct Actor *obj, struct Actor *tail)
{
    obj->work.fall.speed = 0x300;
    obj->work.fall.gravity = 0x66;
    obj->state = tanoomba_mimic_fall;
    obj_release(tail);
}

/* The disguised Tanoomba uses the pictures of the hero it looks like. */
#define MIMIC_ACTION(obj, action)                            \
    {                                                        \
        if ((obj)->targetY == 1)                             \
            sprite_set_action(obj, action, SPRITE_MARIO, 0); \
        else                                                 \
            sprite_set_action(obj, action, SPRITE_LUIGI, 0); \
    }

/* The same; the last picture stays. */
#define MIMIC_ONCE(obj, action)                              \
    {                                                        \
        if ((obj)->targetY == 1)                             \
        {                                                    \
            sprite_set_action(obj, action, SPRITE_MARIO, 0); \
            (obj)->sprite->flags.bits.mode = ANIM_HOLD_LAST; \
        }                                                    \
        else                                                 \
        {                                                    \
            sprite_set_action(obj, action, SPRITE_LUIGI, 0); \
            (obj)->sprite->flags.bits.mode = ANIM_HOLD_LAST; \
        }                                                    \
    }

/* 40 frames from (u.dx, dy) to the goal, peak pixels high */
#define START_HOP(obj, goalX, goalY, peak)        \
    {                                             \
        s32 distX = (goalX) - ((obj)->u.dx << 8); \
        s32 distY = (goalY) - ((obj)->dy << 8);   \
        s32 curve;                                \
                                                  \
        SQRT(distX * distX + distY * distY);      \
        curve = ((peak) << 8) / (20 * 20);        \
        if (curve == 1)                           \
            curve = 2;                            \
        (obj)->work.arc.curve = -curve;           \
        (obj)->work.arc.frames = 40;              \
        (obj)->work.arc.dx = distX;               \
        (obj)->work.arc.dy = distY;               \
    }

void tanoomba_strike_hop_down(struct Actor *obj)
{
    obj->posZ += obj->targetZ;
    obj->targetZ -= obj->work.strike.timer;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action(obj, 3, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + 0x3000, obj->target->part->homeY, obj->baseZ, 0x180);
        obj_list_push_default(obj);
        obj->handlers[0] = tanoomba_strike_touch;
        obj->handlers[1] = tanoomba_strike_hit_by_jump;
        obj->state = tanoomba_strike_choose_wait;
        play_sound(0x81, -1);
    }
}

void tanoomba_strike_step_back(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        s32 movesLeft;

        sprite_set_action(obj, 4, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + 0x3000, obj->target->part->homeY, obj->baseZ, 0x180);
        movesLeft = obj->work.strike.count - 1;
        obj->work.strike.count = movesLeft;
        obj->state = movesLeft > 0 ? tanoomba_strike_choose_wait : tanoomba_strike_end;
    }
}

void tanoomba_mimic_start(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        play_sound(0x55, -1);
        if (obj->work.aim.hero == 1)
        {
            sprite_set_action(obj, 7, 0, 0);
            effect_spawn_at(0x1D5A, BASE_PX(obj), obj);
        }
        else
        {
            sprite_set_action(obj, 9, 0, 0);
            effect_spawn_at(0x1D6E, BASE_PX(obj), obj);
        }
        obj->state = tanoomba_mimic_ready;
    }
}

/* Its tail is an actor of its own: the hammer has to hit it. targetX counts the hops left, targetY is the hero
 * it looks like. */
void tanoomba_mimic_ready(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.aim.hero == 1)
        {
            sprite_set_action(obj, HERO_WIND_UP, SPRITE_MARIO, 0);
        }
        else
        {
            sprite_set_action(obj, HERO_WIND_UP, SPRITE_LUIGI, 0);
        }
        child = obj_spawn(obj->part, 0x4072, BASE_PX(obj), obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->flags.bits.noShadow = 1;
        child->touchFlags.bits.hitOnce = obj->touchFlags.bits.hitOnce;
        child->touchFlags.bits.skipHurt = 0;
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        child->drawGroup = obj->drawGroup;
        child->flags.bits.attached = 0;
        obj_list_push_default(child);
        child->handlers[0] = NULL;
        child->handlers[2] = tanoomba_tail_hit_by_hammer;
        child->state = NULL;
        child->work.aim.hero = 0;
        obj->targetX = 3;
        obj->targetY = obj->work.aim.hero;
        obj->state = tanoomba_mimic_next_hop;
    }
}

void tanoomba_mimic_next_hop(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->work.aim.hero != 0)
    {
        tanoomba_unmask(obj, child);
        return;
    }
    if (obj->sprite->flags.bits.animDone)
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
            play_sound(0x30, -1);
            peak = (mt19937_next() & 0xF) + 0x30;
            obj->targetZ = peak;
            goalX = obj->target->part->homeX;
            goalY = obj->target->part->homeY;
            obj->u.dx = obj->baseX / 0x100;
            obj->dy = obj->baseY / 0x100;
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

    if (child->work.aim.hero != 0)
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

        play_sound(0x30, -1);
        goalX = obj->target->part->homeX + 0x1000;
        hopX = (obj->baseX - goalX) / (obj->targetX + 1);
        mt19937_next();
        peak = (mt19937_next() & 0xF) + 0x30;
        obj->targetZ = peak;
        distX = obj->baseX - hopX;
        landY = ((mt19937_next() & 0x3F) + 0x50) << 8;
        ARC_FROM_BASE(obj);
        distX = distX - (obj->u.dx << 8);
        distY = landY - (obj->dy << 8);
        SQRT(distX * distX + distY * distY);
        curve = (peak << 8) / 400;
        if (curve == 1)
            curve = 2;
        obj->work.arc.curve = -curve;
        obj->work.arc.frames = 40;
        obj->work.arc.dx = distX;
        obj->work.arc.dy = distY;
        obj->timer = 0;
        obj->state = tanoomba_mimic_hop_fly;
    }
}

void tanoomba_mimic_hop_in_front(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->work.aim.hero != 0)
    {
        tanoomba_unmask(obj, child);
    }
    else
    {
        s32 peak;
        s32 goalX;
        s32 goalY;

        play_sound(0x30, -1);
        peak = (mt19937_next() & 0xF) + 0x30;
        obj->targetZ = peak;
        goalX = obj->target->part->homeX + 0x1C00;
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

    if (child->work.aim.hero != 0)
    {
        tanoomba_unmask(obj, child);
    }
    else
    {
        s32 arcX;
        s32 arcY;

        arcX = (obj->work.arc.dx * obj->timer) / obj->work.arc.frames + (obj->u.dx << 8);
        obj->posX = arcX;
        arcY = (obj->work.arc.dy * obj->timer) / obj->work.arc.frames + (obj->dy << 8);
        obj->posY = arcY;
        fromPeak = obj->timer - obj->work.arc.frames / 2;

        obj->posZ = (fromPeak * fromPeak) * obj->work.arc.curve + (obj->targetZ << 8) + (obj->dh << 8);
        child->posX = arcX;
        child->posY = obj->posY;
        child->posZ = obj->posZ;
        obj->timer++;
        if (obj->timer == obj->work.arc.frames / 2)
        {
            MIMIC_ONCE(obj, 6);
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
    struct Actor *child;
    s32 arcX;

    child = obj->child;
    if (child->work.aim.hero != 0)
    {
        tanoomba_unmask(obj, child);
    }
    else
    {
        arcX = (obj->work.arc.dx * obj->timer) / obj->work.arc.frames + (obj->u.dx << 8);
        obj->posX = arcX;
        obj->posY = (obj->work.arc.dy * obj->timer) / obj->work.arc.frames + (obj->dy << 8);
        obj->posZ = (obj->timer - obj->work.arc.frames / 2) * (obj->timer - obj->work.arc.frames / 2) *
                        obj->work.arc.curve +
                    (obj->targetZ << 8) + (obj->dh << 8);
        child->posX = arcX;
        child->posY = obj->posY;
        child->posZ = obj->posZ;
        obj->timer++;
        if (obj->timer == obj->work.arc.frames / 2)
        {
            MIMIC_ONCE(obj, 6);
        }
        if (obj->timer > obj->work.arc.frames / 2 && obj->posZ < obj->target->part->homeZ + 0x1800)
        {
            obj_release(obj->child);
            obj->timer = 10;
            obj->posY = obj->target->part->homeY;
            obj->posX = obj->target->part->homeX;
            MIMIC_ONCE(obj, 7);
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
    s32 sign;

    if (--obj->timer <= 0)
    {
        partner_link_update(obj, obj->target, 0xFF);
        MIMIC_ACTION(obj, HERO_JUMP);
        apex = 0x40;
        obj->targetZ = apex;
        targetX = obj->part->homeX;
        targetY = obj->part->homeY;
        obj->u.dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        spanX = targetX - (obj->u.dx << 8);
        spanY = targetY - (obj->dy << 8);
        dist = SQRT(spanX * spanX + spanY * spanY);
        if (dist < 0)
        {
            dist += 0x3FF;
        }
        duration = dist >> 10;
        sign = (u32)dist >> 31;
        half = (duration + sign) >> 1;
        curve = (apex << 8) / (half * half);
        if (curve == 1)
        {
            curve = 2;
        }
        obj->work.arc.curve = -curve;
        obj->work.arc.frames = duration;
        obj->work.arc.dx = spanX;
        obj->work.arc.dy = spanY;
        obj->timer = 0;
        obj->state = tanoomba_mimic_fly_home;
    }
}

void tanoomba_mimic_fly_home(struct Actor *obj)
{
    struct Actor *child;
    struct ActorPart *part;

    FLY_ARC_TO(obj, obj->targetZ << 8);
    child = obj->child;
    child->posX = obj->posX;
    child->posY = obj->posY;
    child->posZ = obj->posZ;
    if (obj->timer == obj->work.arc.frames / 2)
    {
        MIMIC_ONCE(obj, 6);
    }
    if (obj->timer > obj->work.arc.frames)
    {
        if (obj->targetY == 1)
        {
            sprite_set_action(obj, 8, 0x4071, 0);
            part = obj->part;
            effect_spawn_at(0x1D82, part->homeX / 256, part->homeY / 256, part->homeZ / 256, obj);
        }
        else
        {
            sprite_set_action(obj, 0xA, 0x4071, 0);
            part = obj->part;
            effect_spawn_at(0x1D90, part->homeX / 256, part->homeY / 256, part->homeZ / 256, obj);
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
        if (obj->targetY == 1)
        {
            sprite_set_action(obj, 8, 0, 0);
            effect_spawn_at(0x1D82, BASE_PX(obj), obj);
        }
        else
        {
            sprite_set_action(obj, 0xA, 0, 0);
            effect_spawn_at(0x1D90, BASE_PX(obj), obj);
        }
        obj->state = tanoomba_mimic_unmasked;
    }
}

void tanoomba_mimic_unmasked(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct Actor *target = obj->target;

        resolve_contact_action(target, obj, obj->posX / 0x100, obj->posZ / 0x100,
                               HIT_BY(target) | HIT_HAMMER | HIT_COUNTER);
        sprite_set_action(obj, 6, 0x4071, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 tanoomba_tail_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 found = hammer_contact_check(obj, partner, kind);

    if (found != 0)
    {
        return found;
    }
    obj->work.aim.hero = 1;
    return 0;
}

void tanoomba_mimic_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0x4071, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 tanoomba_strike_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind)
{
    u32 result = jump_contact_check(obj, other, kind);

    if (result != 0)
    {
        return result;
    }
    obj->state = enemy_go_home_when_there;
    return 0;
}

s32 tanoomba_strike_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    partner_link_update(obj, obj->target, 0xFF);
    obj->state = tanoomba_strike_arrive;
    return 0;
}

void tanoomba_strike_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void tanoomba_strike_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0xC;
        obj->state = tanoomba_strike_hit;
    }
}

void tanoomba_strike_choose_wait(struct Actor *obj)
{
    s32 range;

    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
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
        obj->work.strike.minWait = 0x14;
        obj->work.strike.maxWait = 0x3C;
    }
    obj->state = tanoomba_strike_hop_up;
    return 1;
}

void tanoomba_strike_hit(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, 0x1810);
        obj->state = tanoomba_strike_step_back;
        play_sound(0xAF, -1);
    }
}

void tanoomba_strike_run(struct Actor *obj)
{
    if (--obj->work.strike.timer <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + 0x1600, obj->target->part->homeY, obj->baseZ, 0x199);
        obj->state = tanoomba_strike_arrive;
    }
}

void tanoomba_strike_hop_up(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->targetZ = 0x300;
        obj->work.strike.timer = 0x66;
        obj->state = tanoomba_strike_hop_down;
    }
}

void troopea_charge_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + (obj->work.ambush.distance << 8), obj->target->part->homeY,
                obj->baseZ, 0x200);
        obj->state = troopea_charge_arrive;
        play_sound(0x81, -1);
    }
}

void troopea_charge_run(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + 0x800, obj->target->part->homeY, obj->baseZ, 0x200);
        obj_list_push_default(obj);
        obj->handlers[0] = troopea_touch;
        obj->handlers[1] = troopea_hit_by_jump;
        obj->state = troopea_charge_missed;
        play_sound(0x81, -1);
    }
}

void paratroopea_dive_down(struct Actor *obj)
{
    s32 spanX;
    s32 spanY;
    s32 duration;
    s32 curve;

    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        ARC_FROM_BASE(obj);
        spanX = obj->targetX - (obj->u.dx << 8);
        spanY = obj->targetY - (obj->dy << 8);
        duration = SQRT(spanX * spanX + spanY * spanY) / obj->work.fall.speed;
        curve = obj->baseZ / (duration * duration);
        if (curve == 1)
        {
            curve = 2;
        }
        obj->work.arc.curve = curve;
        obj->work.arc.frames = duration;
        obj->work.arc.dx = spanX;
        obj->work.arc.dy = spanY;
        obj->timer = 0;
        obj->touchFlags.bits.hitOnce = 1;
        obj_list_push_default(obj);
        obj->handlers[0] = paratroopea_touch;
        obj->handlers[1] = paratroopea_hit_by_jump;
        obj->state = paratroopea_dive_fly;
        play_sound(0x111, -1);
    }
}

/* Down to the hero, up again and off the screen, then home from the right. */
void paratroopea_dive_fly(struct Actor *obj)
{
    obj->posX = (obj->work.arc.dx * obj->timer) / obj->work.arc.frames + (obj->u.dx << 8);
    obj->posY = (obj->work.arc.dy * obj->timer) / obj->work.arc.frames + (obj->dy << 8);
    obj->posZ =
        ((obj->timer - obj->work.arc.frames) * (obj->timer - obj->work.arc.frames)) * obj->work.arc.curve;
    obj->timer++;
    if (obj->timer > obj->work.arc.frames * 2)
    {
        obj_list_remove(obj);
        obj->posX = 0x10000;
        obj->posY = obj->part->homeY;
        obj->posZ = obj->part->homeZ;
        sprite_set_action(obj, 5, 0, 0);
        MOVE_HOME(obj, 0x180);
        obj->state = paratroopea_dive_end;
        sound_stop_song(0x111);
    }
}

s32 paratroopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result;

    sound_stop_song(0x111);
    result = enemy_hit_by_jump(obj, partner, kind);
    if (result != 0)
    {
        return result;
    }
    obj->state = paratroopea_dive_fall;
    return 0;
}

s32 paratroopea_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    partner_link_update(obj, obj->target, 0xFF);
    obj->state = paratroopea_dive_fly;
    return 0;
}

void paratroopea_dive_fall(struct Actor *obj)
{
    obj->posZ -= 0x200;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        obj->state = enemy_go_home_when_there;
    }
}

void paratroopea_dive_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

u32 paratroopea_dive(struct Actor *obj)
{
    obj->state = paratroopea_dive_start;
    return 1;
}

s32 troopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x81);
    return enemy_hit_by_jump(obj, partner, kind);
}

s32 troopea_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x81);
    partner_link_update(obj, partner, 0xFF);
    obj->state = enemy_go_home_when_there;
    return 0;
}

void troopea_charge_missed(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        obj->timer = 0xFF;
        obj->state = troopea_charge_end;
    }
}

void troopea_charge_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = obj->work.ambush.minWait + mt19937_next() % obj->work.ambush.waitRange;
        obj->state = troopea_charge_run;
    }
}

u32 attack_skip(void)
{
    return 1;
}

/* The arguments: shortest wait, how much longer it can be, and the distance from the hero in pixels. */
u32 troopea_charge(struct Actor *obj)
{
    obj->state = troopea_charge_start;
    return 1;
}

void paratroopea_dive_start(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->state = paratroopea_dive_rise;
}

void troopea_charge_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void troopea_charge_start(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = troopea_charge_approach;
    }
}

void paratroopea_dive_rise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        MOVE_TO(obj, obj->baseX, obj->baseY, obj->baseZ + 0x8000, 0x180);
        obj->state = paratroopea_dive_hover;
        play_sound(0x112, -1);
    }
}

void paratroopea_dive_hover(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x1E;
        obj->state = paratroopea_dive_down;
    }
}
