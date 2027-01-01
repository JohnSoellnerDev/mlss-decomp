/* The attacks of the Spiky Snifit: it spits a spiked ball or an item out of its mask, which hops on its way
 * when it is not aimed at the hero directly. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/spiky_snifit.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* what a Spiky Snifit throws: an item (bits 0-6), or a spiked ball if it is negative */
enum ThrownWork
{
    THROWN_ITEM
};

/* Actor.ground: 0, or some of these */
enum SnifitThrow
{
    THROW_AT_LUIGI = 1, /* else at Mario */
    THROW_STRAIGHT = 2, /* right at the hero; else it hops in front of them */
    THROW_BOUNCED = 4   /* the next time it comes down is the last */
};

#define SNIFIT_ITEM_MASK 0x7F /* the item in work[THROWN_ITEM] */

enum SpikySnifitAction
{
    SPIKY_SNIFIT_STARTS = 2,
    SPIKY_SNIFIT_MEANS_MARIO = 3, /* a hand moves in front of its belly */
    SPIKY_SNIFIT_MEANS_LUIGI = 4, /* without the hand */
    SPIKY_SNIFIT_AIMS_HOP = 5,    /* the mouth of its mask opens */
    SPIKY_SNIFIT_SPITS_HOP = 6,
    SPIKY_SNIFIT_AIMS_STRAIGHT = 7, /* it opens and closes once before */
    SPIKY_SNIFIT_SPITS_STRAIGHT = 8
};

enum SpikySnifitSprite
{
    SPRITE_SNIFIT_SPIKED_BALL = 0x40D7 /* small and yellow */
};

enum SpikySnifitEffect
{
    EFFECT_SPIKY_SNIFIT_SPITS_BALL = 0xF69, /* a puff of dust and a sound */
    EFFECT_SPIKY_SNIFIT_SPITS_ITEM = 0xF75  /* the same with another sound */
};

enum SpikySnifitSound
{
    SE_SNIFIT_ITEM_CAUGHT = 0x152
};

static void snifit_throw_start_hop(Actor *obj);
static void snifit_throw_fly(Actor *obj);
static void spiky_snifit_throw_start(Actor *obj);
static void spiky_snifit_throw_reach_back(Actor *obj);
static void spiky_snifit_throw_swing(Actor *obj);
static void spiky_snifit_throw_end(Actor *obj);
static s32 snifit_throw_touch_item(Actor *obj, Actor *partner, s32 face);
static s32 snifit_throw_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void snifit_throw_knocked_down(Actor *obj);

static void spiky_snifit_throw_release(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        Actor *child;

        /* the animation of spitting, and the effect at its mouth */
        if ((obj->ground & THROW_STRAIGHT) == 0)
            sprite_set_action(obj, SPIKY_SNIFIT_SPITS_HOP, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, SPIKY_SNIFIT_SPITS_STRAIGHT, SAME_SPRITE, 0);

        obj->state = spiky_snifit_throw_end;

        if (obj->work[THROWN_ITEM] < 0)
            effect_spawn_at(EFFECT_SPIKY_SNIFIT_SPITS_BALL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
        else
            effect_spawn_at(EFFECT_SPIKY_SNIFIT_SPITS_ITEM, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);

        /* what it spits: a spiked ball or an item */
        s32 spawnX = obj->baseX / ONE_PIXEL - 18;
        s32 spawnY = obj->baseY / ONE_PIXEL + 1;
        s32 spawnZ = obj->baseZ / ONE_PIXEL + 29;

        if (obj->work[THROWN_ITEM] < 0)
        {
            child = actor_spawn(obj->part, SPRITE_SNIFIT_SPIKED_BALL, spawnX, spawnY, spawnZ, 1, 1);
        }
        else
        {
            child = actor_spawn(obj->part, (obj->work[THROWN_ITEM] & SNIFIT_ITEM_MASK) + SPRITE_ITEM, spawnX,
                                spawnY, spawnZ, 1, 1);
        }

        /* it hits in place of the Snifit */
        obj->child = child;
        child->target = obj->target;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        contact_list_add_enemy(child);

        /* it gets all that the Snifit knew about the throw */
        child->drawGroup = -1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;

        /* the attack's own values go on with it (Actor.work) */
        child->work[0] = obj->work[0];
        child->work[1] = obj->work[1];
        child->work[2] = obj->work[2];
        child->work[3] = obj->work[3];
        child->ground = obj->ground;

        /* the ball can only be hit with the hammer; an item can be caught as well */
        if (obj->work[THROWN_ITEM] < 0)
        {
            child->handlers[CONTACT_HAMMER] = snifit_throw_hit_by_hammer;
            child->shadow = 1;
            play_sound(SE_ENEMY_SHOOT, -1);
        }
        else
        {
            child->handlers[CONTACT_BODY] = snifit_throw_touch_item;
            child->handlers[CONTACT_JUMP] = snifit_throw_touch_item;
            child->handlers[CONTACT_HAMMER] = snifit_throw_hit_by_hammer;
            child->shadow = 1;
            play_sound(SE_ENEMY_SHOOT, -1);
        }

        snifit_throw_start_hop(child);
    }
}

/* A thrown item picks its landing spot and starts its jump. The first landing is in front of the hero or
 * at them; after a bounce it lands behind them. */
static void snifit_throw_start_hop(Actor *obj)
{
    Actor *partner = obj->target;
    s32 dx = (partner->part->homeX - obj->baseX) / 4;
    s32 dy = (partner->part->homeY - obj->baseY) / 4;
    s32 dist = gSqrt(dx * dx + dy * dy);
    s32 pastHero; /* how many pixels behind the hero it lands; below 0: in front of them */
    s32 peakZ;
    s32 riseHeight;
    s32 gravity;

    /* the first landing: a straight throw lands on the hero, the others in front of them */
    if ((obj->ground & THROW_BOUNCED) == 0)
    {
        switch (obj->ground & (THROW_STRAIGHT | THROW_AT_LUIGI))
        {
        case 0:
            pastHero = -32;
            break;
        case THROW_AT_LUIGI:
            pastHero = -32;
            break;
        case THROW_STRAIGHT:
            pastHero = 0;
            break;
        case THROW_STRAIGHT | THROW_AT_LUIGI:
            pastHero = 0;
            break;
        }
    }
    else
    {
        /* after the bounce it lands behind the hero, a straight throw nearer */
        switch (obj->ground & (THROW_STRAIGHT | THROW_AT_LUIGI))
        {
        case 0:
            pastHero = 40;
            break;
        case THROW_AT_LUIGI:
            pastHero = 40;
            break;
        case THROW_STRAIGHT:
            pastHero = 16;
            break;
        case THROW_STRAIGHT | THROW_AT_LUIGI:
            pastHero = 16;
            break;
        }
    }

    /* the landing spot lies on the line from the snifit to the hero */
    obj->targetX = obj->baseX + DIV(dx * (pastHero * 64 + dist), dist) * 4;
    obj->targetY = obj->baseY + DIV(dy * (pastHero * 64 + dist), dist) * 4;
    obj->targetZ = partner->part->homeZ + 4 * ONE_PIXEL;

    /* the peak of the arc: a straight throw stays lower */
    switch (obj->ground & (THROW_STRAIGHT | THROW_AT_LUIGI))
    {
    case 0:
        peakZ = 56;
        break;
    case THROW_AT_LUIGI:
        peakZ = 56;
        break;
    case THROW_STRAIGHT:
        peakZ = 40;
        break;
    case THROW_STRAIGHT | THROW_AT_LUIGI:
        peakZ = 40;
        break;
    }

    /* how far the item has to rise to the peak */
    riseHeight = peakZ * ONE_PIXEL - obj->baseZ;
    if (riseHeight <= 0)
        riseHeight = 1;

    /* gravity: a straight throw falls more slowly */
    switch (obj->ground & (THROW_STRAIGHT | THROW_AT_LUIGI))
    {
    case 0:
        gravity = 0x500;
        break;
    case THROW_AT_LUIGI:
        gravity = 0x500;
        break;
    case THROW_STRAIGHT:
        gravity = 0x400;
        break;
    case THROW_STRAIGHT | THROW_AT_LUIGI:
        gravity = 0x400;
        break;
    }

    /* the jump's speeds, set so the item reaches the landing spot */
    obj->dhStep =
        jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      obj->targetZ - obj->baseZ, riseHeight, gravity, 0x100, NULL);
    obj->state = snifit_throw_fly;
}

/* The thrown item flies on its arc. At the first landing it bounces and starts a new hop; at the second it
 * goes away. */
static void snifit_throw_fly(Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->pos.x += obj->dx;
    obj->pos.y += obj->dy;
    obj->pos.z += obj->dh;

    /* some items spin as they fly */
    if (obj->work[THROWN_ITEM] < 0)
        obj->sprite->rotation += 0xA00;

    /* the item has come down to the landing height */
    if (obj->targetZ >= obj->pos.z)
    {
        /* a bounce plays the same sound for every item */
        if ((obj->sprite->spriteId | ((obj->sprite->bank + 1) << 12)) == SPRITE_SNIFIT_SPIKED_BALL)
            play_sound(SE_SHOT_BOUNCES, -1);
        else
            play_sound(SE_SHOT_BOUNCES, -1);

        if (!(obj->ground & THROW_BOUNCED))
        {
            obj->ground |= THROW_BOUNCED;
            obj->pos.x = obj->targetX;
            obj->pos.y = obj->targetY;
            obj->pos.z = obj->targetZ;
            obj->state = snifit_throw_start_hop;
        }
        else
        {
            /* after the second landing the item is removed */
            actor_release(obj);
        }
    }
}

/* The same, but the thing lands in front of the hero first and jumps over them if they stand still. */
bool spiky_snifit_throw_hop(Actor *obj)
{
    obj->state = spiky_snifit_throw_start;
    obj->onEnd = actor_end_attack;
    bool started = true;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->ground = 0;
    else
        obj->ground = THROW_AT_LUIGI;

    return started;
}

/* The argument is what it throws: an item, or a spiked ball if it is negative. */
bool spiky_snifit_throw_straight(Actor *obj)
{
    obj->state = spiky_snifit_throw_start;
    obj->onEnd = actor_end_attack;
    bool started = true;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->ground = THROW_BOUNCED | THROW_STRAIGHT;
    else
        obj->ground = THROW_BOUNCED | THROW_STRAIGHT | THROW_AT_LUIGI;

    return started;
}

static void spiky_snifit_throw_start(Actor *obj)
{
    sprite_set_action(obj, SPIKY_SNIFIT_STARTS, SAME_SPRITE, 0);
    obj->state = spiky_snifit_throw_reach_back;
}

static void spiky_snifit_throw_reach_back(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if ((obj->ground & THROW_AT_LUIGI) == 0)
            sprite_set_action(obj, SPIKY_SNIFIT_MEANS_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, SPIKY_SNIFIT_MEANS_LUIGI, SAME_SPRITE, 0);

        play_sound(SE_WIND_UP, -1);
        obj->state = spiky_snifit_throw_swing;
    }
}

static void spiky_snifit_throw_swing(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (!(obj->ground & THROW_STRAIGHT))
            sprite_set_action(obj, SPIKY_SNIFIT_AIMS_HOP, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, SPIKY_SNIFIT_AIMS_STRAIGHT, SAME_SPRITE, 0);

        obj->state = spiky_snifit_throw_release;
    }
}

static void spiky_snifit_throw_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

/* The hero gets it. */
static s32 snifit_throw_touch_item(Actor *obj, Actor *partner, s32 face)
{
    battle_change_item_count(obj->work[THROWN_ITEM] & SNIFIT_ITEM_MASK, 1);
    effect_spawn_at(EFFECT_ITEM_HEALS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL,
                    obj);
    play_sound(SE_SNIFIT_ITEM_CAUGHT, -1);
    actor_release(obj);
    return 0;
}

static s32 snifit_throw_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    if (hammer_contact_check(obj, partner, face) == 0)
    {
        obj->state = snifit_throw_knocked_down;
        obj->dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        contact_list_remove(obj);
    }

    return CONTACT_PARRIED;
}

static void snifit_throw_knocked_down(Actor *obj)
{
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.z = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;

    s32 x = obj->pos.x / ONE_PIXEL;
    s32 y = obj->pos.y / ONE_PIXEL;
    s32 z = obj->pos.z / ONE_PIXEL;
    world_to_screen(&x, &y, &z, 0);

    if (y > 272)
        actor_release(obj);
    else if (x < -16)
        actor_release(obj);
}
