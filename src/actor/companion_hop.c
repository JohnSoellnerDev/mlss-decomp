/* The attacks of the Spiky Snifit: it throws a spiked ball or an item, which hops on its way when it is not
 * aimed at the hero directly. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/companion_hop.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "actor/actor_inline.h"

void spiky_snifit_throw_release(struct Actor *body)
{
    struct Actor *child;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;

    if (body->sprite->flags.bits.animDone)
    {
        if ((body->ground & 2) == 0)
            sprite_set_action(body, 6, 0, 0);
        else
            sprite_set_action(body, 8, 0, 0);
        body->state = spiky_snifit_throw_end;
        if (body->work.thrown.item < 0)
            effect_spawn_at(0xF69, BASE_PX(body), body);
        else
            effect_spawn_at(0xF75, BASE_PX(body), body);
        spawnX = body->baseX / 0x100 - 0x12;
        spawnY = body->baseY / 0x100 + 1;
        spawnZ = body->baseZ / 0x100 + 0x1D;
        if (body->work.thrown.item < 0)
            child = actor_spawn(body->part, 0x40D7, spawnX, spawnY, spawnZ, 1, 1);
        else
            child = actor_spawn(body->part, (body->work.thrown.item & 0x7F) + 0x4188, spawnX, spawnY, spawnZ,
                                1, 1);
        body->child = child;
        child->target = body->target;
        child->onEnd = actor_end_attack;
        child->attack = body->attack;
        contact_list_add_enemy(child);
        child->drawGroup = 0xFF;
        pass_hit_flags(child, body);
        pass_work(child, body);
        child->ground = body->ground;
        if (body->work.thrown.item < 0)
        {
            child->handlers[CONTACT_HAMMER] = snifit_throw_hit_by_hammer;
            child->showFlags.bits.shadow = 1;
            play_sound(SE_ENEMY_SHOOT, -1);
        }
        else
        {
            child->handlers[CONTACT_BODY] = snifit_throw_touch_item;
            child->handlers[CONTACT_JUMP] = snifit_throw_touch_item;
            child->handlers[CONTACT_HAMMER] = snifit_throw_hit_by_hammer;
            child->showFlags.bits.shadow = 1;
            play_sound(SE_ENEMY_SHOOT, -1);
        }
        snifit_throw_start_hop(child);
    }
}

void snifit_throw_start_hop(struct Actor *body)
{
    struct Actor *partner = body->target;
    struct ActorPart *partnerData = partner->part;
    s32 dx = (partnerData->homeX - body->baseX) / 4;
    s32 dy = (partnerData->homeY - body->baseY) / 4;
    s32 dist = USQRT(dx * dx + dy * dy);
    s32 arcBias;
    s32 peakZ;
    s32 riseHeight;
    s32 gravity;

    if ((body->ground & 4) == 0)
    {
        switch (body->ground & 3)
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
        switch (body->ground & 3)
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
    body->targetX = body->baseX + DIV(dx * ((arcBias << 6) + dist), dist) * 4;
    body->targetY = body->baseY + DIV(dy * ((arcBias << 6) + dist), dist) * 4;
    body->targetZ = partner->part->homeZ + 0x400;
    switch (body->ground & 3)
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
    riseHeight = (peakZ << 8) - body->baseZ;
    if (riseHeight <= 0)
        riseHeight = 1;
    switch (body->ground & 3)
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
    body->dhStep = jump_velocity(&body->u.dx, &body->dy, &body->dh, body->targetX - body->baseX,
                                 body->targetY - body->baseY, body->targetZ - body->baseZ, riseHeight,
                                 gravity, 0x100, NULL);
    body->state = snifit_throw_fly;
}

void snifit_throw_fly(struct Actor *body)
{
    body->dh += body->dhStep;
    add_velocity(body);
    if (body->work.thrown.item < 0)
        body->sprite->rotation += 0xA00;
    if (body->targetZ >= body->posZ)
    {
        if (SPRITE_ID(body->sprite) == 0x40D7)
            play_sound(0x6A, -1);
        else
            play_sound(0x6A, -1);
        if (!(body->ground & 4))
        {
            body->ground |= 4;
            body->posX = body->targetX;
            body->posY = body->targetY;
            body->posZ = body->targetZ;
            body->state = snifit_throw_start_hop;
        }
        else
            actor_release(body);
    }
}

s32 snifit_throw_hit_by_hammer(struct Actor *body, struct Actor *partner, s32 kind)
{
    if (hammer_contact_check(body, partner, kind) == 0)
    {
        body->state = snifit_throw_knocked_down;
        body->u.dx /= 2;
        body->dy = 0;
        body->dh = 0;
        contact_list_remove(body);
    }
    return 0;
}

/* The hero gets it. */
s32 snifit_throw_touch_item(struct Actor *body, struct Actor *partner, s32 kind)
{
    change_item_count(body->work.thrown.item & 0x7F, 1);
    effect_spawn_at(0xF93, BASE_PX(body), body);
    play_sound(0x152, -1);
    actor_release(body);
    return 0;
}

void spiky_snifit_throw_end(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
        actor_end_attack(body);
}

/* The argument is what it throws: an item, or a spiked ball if it is negative. */
u32 spiky_snifit_throw_straight(struct Actor *body)
{
    body->state = spiky_snifit_throw_start;
    body->onEnd = actor_end_attack;
    if (body->target->part->id == PART_ID_MARIO)
        body->ground = 6;
    else
        body->ground = 7;
    return 1;
}

/* The same, but the thing lands in front of the hero first and jumps over them if they stand still. */
u32 spiky_snifit_throw_hop(struct Actor *body)
{
    u32 mode;

    body->state = spiky_snifit_throw_start;
    body->onEnd = actor_end_attack;
    mode = 1;
    if (body->target->part->id == PART_ID_MARIO)
        body->ground = 0;
    else
        body->ground = mode;
    return mode;
}

void snifit_throw_knocked_down(struct Actor *body)
{
    s32 screen[3];

    body->posX = body->baseX + body->u.dx;
    body->posZ = body->baseZ + body->dh;
    body->dh -= 0x5E;
    get_screen_pos(body, screen);
    if (screen[1] > 0x110)
        actor_release(body);
    else if (screen[0] < -0x10)
        actor_release(body);
}

void spiky_snifit_throw_start(struct Actor *body)
{
    sprite_set_action(body, 2, 0, 0);
    body->state = spiky_snifit_throw_reach_back;
}

void spiky_snifit_throw_reach_back(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        if (!(body->ground & 1))
            sprite_set_action(body, 3, 0, 0);
        else
            sprite_set_action(body, 4, 0, 0);
        play_sound(0x88, -1);
        body->state = spiky_snifit_throw_swing;
    }
}

void spiky_snifit_throw_swing(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        if (!(body->ground & 2))
            sprite_set_action(body, 5, 0, 0);
        else
            sprite_set_action(body, 7, 0, 0);
        body->state = spiky_snifit_throw_release;
    }
}
