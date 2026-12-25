/* The attacks of the Spiky Snifit: it spits a spiked ball or an item out of its mask, which hops on its way
 * when it is not aimed at the hero directly. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/spiky_snifit.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* Actor.throwKind: 0, or some of these */
enum SnifitThrow
{
    THROW_AT_LUIGI = 1, /* else at Mario */
    THROW_STRAIGHT = 2, /* right at the hero; else it hops in front of them */
    THROW_BOUNCED = 4   /* the next time it comes down is the last */
};

#define SNIFIT_ITEM_MASK 0x7F /* the item in work.thrown.item */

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

void spiky_snifit_throw_release(struct Actor *obj)
{
    struct Actor *child;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;

    if (obj->sprite->flags.animDone)
    {
        if ((obj->throwKind & THROW_STRAIGHT) == 0)
            PLAY(obj, SPIKY_SNIFIT_SPITS_HOP);
        else
            PLAY(obj, SPIKY_SNIFIT_SPITS_STRAIGHT);

        obj->state = spiky_snifit_throw_end;

        if (obj->work.thrown.item < 0)
            effect_spawn_at(EFFECT_SPIKY_SNIFIT_SPITS_BALL, BASE_PX(obj), obj);
        else
            effect_spawn_at(EFFECT_SPIKY_SNIFIT_SPITS_ITEM, BASE_PX(obj), obj);

        spawnX = TO_PIXELS(obj->baseX) - 18;
        spawnY = TO_PIXELS(obj->baseY) + 1;
        spawnZ = TO_PIXELS(obj->baseZ) + 29;

        if (obj->work.thrown.item < 0)
        {
            child = actor_spawn(obj->part, SPRITE_SNIFIT_SPIKED_BALL, spawnX, spawnY, spawnZ, 1, 1);
        }
        else
        {
            child = actor_spawn(obj->part, (obj->work.thrown.item & SNIFIT_ITEM_MASK) + SPRITE_ITEM, spawnX,
                                spawnY, spawnZ, 1, 1);
        }

        obj->child = child;
        child->target = obj->target;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        contact_list_add_enemy(child);
        child->drawGroup = -1;
        pass_hit_flags(child, obj);
        pass_work(child, obj);
        child->throwKind = obj->throwKind;

        if (obj->work.thrown.item < 0)
        {
            child->handlers[CONTACT_HAMMER] = snifit_throw_hit_by_hammer;
            child->showFlags.shadow = 1;
            play_sound(SE_ENEMY_SHOOT, -1);
        }
        else
        {
            child->handlers[CONTACT_BODY] = snifit_throw_touch_item;
            child->handlers[CONTACT_JUMP] = snifit_throw_touch_item;
            child->handlers[CONTACT_HAMMER] = snifit_throw_hit_by_hammer;
            child->showFlags.shadow = 1;
            play_sound(SE_ENEMY_SHOOT, -1);
        }

        snifit_throw_start_hop(child);
    }
}

void snifit_throw_start_hop(struct Actor *obj)
{
    struct Actor *partner = obj->target;
    struct ActorPart *partnerData = partner->part;
    s32 dx = (partnerData->homeX - obj->baseX) / 4;
    s32 dy = (partnerData->homeY - obj->baseY) / 4;
    s32 dist = USQRT(dx * dx + dy * dy);
    s32 pastHero; /* how many pixels behind the hero it lands; below 0: in front of them */
    s32 peakZ;
    s32 riseHeight;
    s32 gravity;

    if ((obj->throwKind & THROW_BOUNCED) == 0)
    {
        switch (obj->throwKind & (THROW_STRAIGHT | THROW_AT_LUIGI))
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
        switch (obj->throwKind & (THROW_STRAIGHT | THROW_AT_LUIGI))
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

    obj->targetX = obj->baseX + DIV(dx * (pastHero * 64 + dist), dist) * 4;
    obj->targetY = obj->baseY + DIV(dy * (pastHero * 64 + dist), dist) * 4;
    obj->targetZ = partner->part->homeZ + PIXELS(4);

    switch (obj->throwKind & (THROW_STRAIGHT | THROW_AT_LUIGI))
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

    riseHeight = PIXELS(peakZ) - obj->baseZ;
    if (riseHeight <= 0)
        riseHeight = 1;

    switch (obj->throwKind & (THROW_STRAIGHT | THROW_AT_LUIGI))
    {
    case 0:
        gravity = FIXED(5);
        break;
    case THROW_AT_LUIGI:
        gravity = FIXED(5);
        break;
    case THROW_STRAIGHT:
        gravity = FIXED(4);
        break;
    case THROW_STRAIGHT | THROW_AT_LUIGI:
        gravity = FIXED(4);
        break;
    }

    obj->dhStep =
        jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      obj->targetZ - obj->baseZ, riseHeight, gravity, FIXED(1), NULL);
    obj->state = snifit_throw_fly;
}

void snifit_throw_fly(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    add_velocity(obj);
    if (obj->work.thrown.item < 0)
        obj->sprite->rotation += ANGLE_TO_SPIN(10);

    if (obj->targetZ >= obj->posZ)
    {
        if (SPRITE_ID(obj->sprite) == SPRITE_SNIFIT_SPIKED_BALL)
            play_sound(SE_SHOT_BOUNCES, -1);
        else
            play_sound(SE_SHOT_BOUNCES, -1);

        if (!(obj->throwKind & THROW_BOUNCED))
        {
            obj->throwKind |= THROW_BOUNCED;
            obj->posX = obj->targetX;
            obj->posY = obj->targetY;
            obj->posZ = obj->targetZ;

            obj->state = snifit_throw_start_hop;
        }
        else
        {
            actor_release(obj);
        }
    }
}

s32 snifit_throw_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    if (hammer_contact_check(obj, partner, face) == 0)
    {
        obj->state = snifit_throw_knocked_down;
        obj->u.dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        contact_list_remove(obj);
    }

    return CONTACT_PARRIED;
}

/* The hero gets it. */
s32 snifit_throw_touch_item(struct Actor *obj, struct Actor *partner, s32 face)
{
    battle_change_item_count(obj->work.thrown.item & SNIFIT_ITEM_MASK, 1);
    effect_spawn_at(EFFECT_ITEM_HEALS, BASE_PX(obj), obj);
    play_sound(SE_SNIFIT_ITEM_CAUGHT, -1);
    actor_release(obj);

    return 0;
}

void spiky_snifit_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

/* The argument is what it throws: an item, or a spiked ball if it is negative. */
u32 spiky_snifit_throw_straight(struct Actor *obj)
{
    obj->state = spiky_snifit_throw_start;
    obj->onEnd = actor_end_attack;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->throwKind = THROW_BOUNCED | THROW_STRAIGHT;
    else
        obj->throwKind = THROW_BOUNCED | THROW_STRAIGHT | THROW_AT_LUIGI;

    return 1;
}

/* The same, but the thing lands in front of the hero first and jumps over them if they stand still. */
u32 spiky_snifit_throw_hop(struct Actor *obj)
{
    u32 mode;

    obj->state = spiky_snifit_throw_start;
    obj->onEnd = actor_end_attack;
    mode = THROW_AT_LUIGI;

    if (obj->target->part->id == PART_ID_MARIO)
        obj->throwKind = 0;
    else
        obj->throwKind = mode;

    return mode;
}

void snifit_throw_knocked_down(struct Actor *obj)
{
    s32 screen[3];

    obj->posX = obj->baseX + obj->u.dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= FIXED(0.37);

    get_screen_pos(obj, screen);
    if (screen[1] > 272)
        actor_release(obj);
    else if (screen[0] < -16)
        actor_release(obj);
}

void spiky_snifit_throw_start(struct Actor *obj)
{
    PLAY(obj, SPIKY_SNIFIT_STARTS);
    obj->state = spiky_snifit_throw_reach_back;
}

void spiky_snifit_throw_reach_back(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (!(obj->throwKind & THROW_AT_LUIGI))
            PLAY(obj, SPIKY_SNIFIT_MEANS_MARIO);
        else
            PLAY(obj, SPIKY_SNIFIT_MEANS_LUIGI);

        play_sound(SE_WIND_UP, -1);
        obj->state = spiky_snifit_throw_swing;
    }
}

void spiky_snifit_throw_swing(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (!(obj->throwKind & THROW_STRAIGHT))
            PLAY(obj, SPIKY_SNIFIT_AIMS_HOP);
        else
            PLAY(obj, SPIKY_SNIFIT_AIMS_STRAIGHT);

        obj->state = spiky_snifit_throw_release;
    }
}
