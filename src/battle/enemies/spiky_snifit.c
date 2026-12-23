/* The attacks of the Spiky Snifit: it throws a spiked ball or an item, which hops on its way when it is not
 * aimed at the hero directly. */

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
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

void spiky_snifit_throw_release(struct Actor *obj)
{
    struct Actor *child;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;

    if (obj->sprite->flags.animDone)
    {
        if ((obj->throwKind & 2) == 0)
            sprite_set_action(obj, 6, 0, 0);
        else
            sprite_set_action(obj, 8, 0, 0);
        obj->state = spiky_snifit_throw_end;
        if (obj->work.thrown.item < 0)
            effect_spawn_at(0xF69, BASE_PX(obj), obj);
        else
            effect_spawn_at(0xF75, BASE_PX(obj), obj);
        spawnX = TO_PIXELS(obj->baseX) - 0x12;
        spawnY = TO_PIXELS(obj->baseY) + 1;
        spawnZ = TO_PIXELS(obj->baseZ) + 0x1D;
        if (obj->work.thrown.item < 0)
            child = actor_spawn(obj->part, 0x40D7, spawnX, spawnY, spawnZ, 1, 1);
        else
            child = actor_spawn(obj->part, (obj->work.thrown.item & 0x7F) + SPRITE_ITEM, spawnX, spawnY,
                                spawnZ, 1, 1);
        obj->child = child;
        child->target = obj->target;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        contact_list_add_enemy(child);
        child->drawGroup = 0xFF;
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
    s32 arcBias;
    s32 peakZ;
    s32 riseHeight;
    s32 gravity;

    if ((obj->throwKind & 4) == 0)
    {
        switch (obj->throwKind & 3)
        {
        case 0:
            arcBias = -0x20;
            break;
        case 1:
            arcBias = -0x20;
            break;
        case 2:
            arcBias = 0;
            break;
        case 3:
            arcBias = 0;
            break;
        }
    }
    else
    {
        switch (obj->throwKind & 3)
        {
        case 0:
            arcBias = 0x28;
            break;
        case 1:
            arcBias = 0x28;
            break;
        case 2:
            arcBias = 0x10;
            break;
        case 3:
            arcBias = 0x10;
            break;
        }
    }
    obj->targetX = obj->baseX + DIV(dx * ((arcBias << 6) + dist), dist) * 4;
    obj->targetY = obj->baseY + DIV(dy * ((arcBias << 6) + dist), dist) * 4;
    obj->targetZ = partner->part->homeZ + PIXELS(4);
    switch (obj->throwKind & 3)
    {
    case 0:
        peakZ = 0x38;
        break;
    case 1:
        peakZ = 0x38;
        break;
    case 2:
        peakZ = 0x28;
        break;
    case 3:
        peakZ = 0x28;
        break;
    }
    riseHeight = PIXELS(peakZ) - obj->baseZ;
    if (riseHeight <= 0)
        riseHeight = 1;
    switch (obj->throwKind & 3)
    {
    case 0:
        gravity = 0x500;
        break;
    case 1:
        gravity = 0x500;
        break;
    case 2:
        gravity = 0x400;
        break;
    case 3:
        gravity = 0x400;
        break;
    }
    obj->dhStep =
        jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      obj->targetZ - obj->baseZ, riseHeight, gravity, 0x100, NULL);
    obj->state = snifit_throw_fly;
}

void snifit_throw_fly(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    add_velocity(obj);
    if (obj->work.thrown.item < 0)
        obj->sprite->rotation += 0xA00;
    if (obj->targetZ >= obj->posZ)
    {
        if (SPRITE_ID(obj->sprite) == 0x40D7)
            play_sound(SE_SHOT_BOUNCES, -1);
        else
            play_sound(SE_SHOT_BOUNCES, -1);
        if (!(obj->throwKind & 4))
        {
            obj->throwKind |= 4;
            obj->posX = obj->targetX;
            obj->posY = obj->targetY;
            obj->posZ = obj->targetZ;
            obj->state = snifit_throw_start_hop;
        }
        else
            actor_release(obj);
    }
}

s32 snifit_throw_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    if (hammer_contact_check(obj, partner, kind) == 0)
    {
        obj->state = snifit_throw_knocked_down;
        obj->u.dx /= 2;
        obj->dy = 0;
        obj->dh = 0;
        contact_list_remove(obj);
    }
    return 0;
}

/* The hero gets it. */
s32 snifit_throw_touch_item(struct Actor *obj, struct Actor *partner, s32 kind)
{
    battle_change_item_count(obj->work.thrown.item & 0x7F, 1);
    effect_spawn_at(EFFECT_ITEM_HEALS, BASE_PX(obj), obj);
    play_sound(0x152, -1);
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
        obj->throwKind = 6;
    else
        obj->throwKind = 7;
    return 1;
}

/* The same, but the thing lands in front of the hero first and jumps over them if they stand still. */
u32 spiky_snifit_throw_hop(struct Actor *obj)
{
    u32 mode;

    obj->state = spiky_snifit_throw_start;
    obj->onEnd = actor_end_attack;
    mode = 1;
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
    obj->dh -= 0x5E;
    get_screen_pos(obj, screen);
    if (screen[1] > 0x110)
        actor_release(obj);
    else if (screen[0] < -0x10)
        actor_release(obj);
}

void spiky_snifit_throw_start(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->state = spiky_snifit_throw_reach_back;
}

void spiky_snifit_throw_reach_back(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (!(obj->throwKind & 1))
            sprite_set_action(obj, 3, 0, 0);
        else
            sprite_set_action(obj, 4, 0, 0);
        play_sound(SE_WIND_UP, -1);
        obj->state = spiky_snifit_throw_swing;
    }
}

void spiky_snifit_throw_swing(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (!(obj->throwKind & 2))
            sprite_set_action(obj, 5, 0, 0);
        else
            sprite_set_action(obj, 7, 0, 0);
        obj->state = spiky_snifit_throw_release;
    }
}
