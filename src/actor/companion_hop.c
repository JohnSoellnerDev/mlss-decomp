/* Companion item hop: a thrown body's hop toward its target pose, its pose choice and its removal
 * once off screen. */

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

struct Actor;

/* HeroSprite.flags: the current animation has ended */
#define POSE_FLAG_ANIM_END 8

/* Actor.flags77 bits, read through the body pointer */
struct StyleBits
{
    u8 filler0[0x77];
    u8 low : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

typedef void (*BodyFunc)(struct Actor *);

/* When the body's sprite has flag 8, plays its launch action and effect at the target, spawns its child
   item (kind 0x40D7 for the special item, where unk9C < 0; otherwise one picked by unk9C's low bits),
   copies the body's settings into the child, and starts the child's hop to the pose. */
void spawn_child_pose(struct Actor *body)
{
    struct Actor *child;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;

    if (body->sprite->flags.byte & 8)
    {
        if (((u32)body->ground & 2) == 0)
            sprite_set_action((struct SpriteObj *)body, 6, 0, 0);
        else
            sprite_set_action((struct SpriteObj *)body, 8, 0, 0);
        body->state = (void (*)(struct Actor *))update_pose_if_shown_b;
        if (body->param9C < 0)
            effect_spawn_at(0xF69, body->baseX / 0x100, body->baseY / 0x100,
                            body->baseZ / 0x100, body);
        else
            effect_spawn_at(0xF75, body->baseX / 0x100, body->baseY / 0x100,
                            body->baseZ / 0x100, body);
        spawnX = body->baseX / 0x100 - 0x12;
        spawnY = body->baseY / 0x100 + 1;
        spawnZ = body->baseZ / 0x100 + 0x1D;
        if (body->param9C < 0)
            child = (struct Actor *)obj_spawn((struct PoolObj *)body->part, 0x40D7, spawnX, spawnY, spawnZ, 1, 1);
        else
            child = (struct Actor *)obj_spawn((struct PoolObj *)body->part, (body->param9C & 0x7F) + 0x4188, spawnX, spawnY, spawnZ, 1, 1);
        body->child = child;
        child->owner = body->owner;
        child->handler68 = (void (*)(struct Actor *))(BodyFunc)on_arrive;
        child->anim = (const u8 *)(u32)body->anim;
        obj_list_push_default((struct SpriteObj *)child);
        child->drawGroup = 0xFF;
        ((struct StyleBits *)child)->bit6 = ((struct StyleBits *)body)->bit6;
        ((struct StyleBits *)child)->bit5 = ((struct StyleBits *)body)->bit5;
        child->param9C = body->param9C;
        child->paramA0 = body->paramA0;
        child->paramA4 = body->paramA4;
        child->paramA8 = body->paramA8;
        child->ground = (u32)body->ground;
        if (body->param9C < 0)
        {
            child->handlers[2] = (void *)(BodyFunc)try_lookup_slot;
            child->flags78 = (child->flags78 & 0x1F) | 0x20;
            set_slot_value(0x85, -1);
        }
        else
        {
            child->handlers[0] = (void *)(BodyFunc)finish_and_remove;
            child->handlers[1] = (void *)(BodyFunc)finish_and_remove;
            child->handlers[2] = (void *)(BodyFunc)try_lookup_slot;
            child->flags78 = (child->flags78 & 0x1F) | 0x20;
            set_slot_value(0x85, -1);
        }
        child_jump_to_pose(child);
    }
}

/* Starts a child item's hop toward its target pose. The launch point lies on the line from the target
   toward the partner, pushed out by the variant's arc bias; the peak height depends on the variant
   (unk98 & 3), and jump_velocity works out the launch velocity. apply_velocity_step flies it from there. */
void child_jump_to_pose(struct Actor *body)
{
    struct Actor *partner = body->owner;
    struct ActorPart *partnerData = partner->part;
    s32 dx = (partnerData->targetX - body->baseX) / 4;
    s32 dy = (partnerData->targetY - body->baseY) / 4;
    s32 dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy);
    s32 arcBias;
    s32 peakZ;
    s32 riseHeight;
    s32 gravity;

    if (((u32)body->ground & 4) == 0)
    {
        switch ((s32)(u32)body->ground & 3)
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
        switch ((s32)(u32)body->ground & 3)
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
    body->targetX = body->baseX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * ((arcBias << 6) + dist), dist) * 4;
    body->targetY = body->baseY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * ((arcBias << 6) + dist), dist) * 4;
    body->targetZ = partner->part->targetH + 0x400;
    switch ((s32)(u32)body->ground & 3)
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
    switch ((s32)(u32)body->ground & 3)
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
    body->dhStep = jump_velocity(&body->dx, &body->dy, (s16 *)&body->dh, body->targetX - body->baseX,
                                body->targetY - body->baseY, body->targetZ - body->baseZ, riseHeight, gravity, 0x100, 0);
    body->state = (void (*)(struct Actor *))apply_velocity_step;
}

/* One frame of a spawned item's hop: adds gravity (unk94) to the z speed (unkB2), moves by the
   x/y/z speed (unkAE/unkB0/unkB2) and spins the sprite for the special kind (unk9C < 0). Landing on
   the ground height (unk8C) plays sound 0x6A; the first landing (bit 2 of unk98) restarts the jump
   from the start position, the second releases the item. */
void apply_velocity_step(struct Actor *body)
{
    body->dh += (u32)body->dhStep;
    body->posX += body->dx;
    body->posY += body->dy;
    body->posZ += (s16)(u16)body->dh;
    if (body->param9C < 0)
        body->sprite->rotation += 0xA00;
    if (body->targetZ >= body->posZ)
    {
        /* the sprite's kind: unk16, plus the low 4 bits of unk1E as bits 12-15, plus 0x1000 */
        u32 spriteKind = body->sprite->key16 | ((((u32)body->sprite->b1E.byte << 28) >> 16) + 0x1000);

        if (spriteKind == 0x40D7)
            set_slot_value(0x6A, -1);
        else
            set_slot_value(0x6A, -1);
        if (!((u32)body->ground & 4))
        {
            body->ground |= 4;
            body->posX = body->targetX;
            body->posY = body->targetY;
            body->posZ = body->targetZ;
            body->state = (void (*)(struct Actor *))child_jump_to_pose;
        }
        else
            obj_release((struct PoolObj *)body);
    }
}

/* Looks up the body's slot. When there is none, the body is dropped: it moves off screen and
   removes itself (state move_and_remove_offscreen), its unkAE is halved, its unkB0 and unkB2 are
   cleared, and it leaves the object list. Returns 0 in either case. */
u32 try_lookup_slot(struct Actor *body, struct Actor *arg)
{
    u32 found = lookup_slot(body, arg);

    if (found == 0)
    {
        body->state = (void (*)(struct Actor *))move_and_remove_offscreen;
        body->dx = body->dx / 2;
        body->dy = found;
        body->dh = found;
        obj_list_remove((struct SpriteObj *)body);
    }
    return 0;
}

/* Last step of a hero body that has reached its target: gives the player back the item it carries
 * (the low 7 bits of unk9C), plays the effect at the target, sets slot 0x152 and releases the body. */
u32 finish_and_remove(struct Actor *body)
{
    change_item_count(body->param9C & 0x7F, 1);
    effect_spawn_at(0xF93, body->baseX / 0x100, body->baseY / 0x100,
                    body->baseZ / 0x100, body);
    set_slot_value(0x152, -1);
    obj_release((struct PoolObj *)body);
    return 0;
}

/* Once the sprite's current animation has ended, the body has arrived: calls on_arrive. */
void update_pose_if_shown_b(struct Actor *body)
{
    if (body->sprite->flags.byte & POSE_FLAG_ANIM_END)
        on_arrive(body);
}

/* Sets the body to play its arrival animation (anim2_then_play_flag1) and its arrival handler (on_arrive).
   Its unk98 is 7 unless the partner has no pose offset (-1), in which case it is 6. Always returns 1. */
u32 set_pose_mode_6_or_7(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))anim2_then_play_flag1;
    body->handler68 = (void (*)(struct Actor *))(BodyFunc)on_arrive;
    if ((body->owner)->part->slot == -1)
        body->ground = 6;
    else
        body->ground = 7;
    return 1;
}

/* Sets the body to play its arrival animation (anim2_then_play_flag1). Its unk98 is 1 unless the
   partner has no pose offset (-1), in which case it is 0. Always returns 1. */
u32 set_pose_mode_0_or_1(struct Actor *body)
{
    u32 mode;

    body->state = (void (*)(struct Actor *))anim2_then_play_flag1;
    body->handler68 = (void (*)(struct Actor *))(BodyFunc)on_arrive;
    mode = 1;
    if ((body->owner)->part->slot == -1)
        body->ground = 0;
    else
        body->ground = mode;
    return mode;
}

/* Moves a thrown body by its x and z speeds (z loses 0x5E a frame) and releases it once it is
 * below the bottom edge (screen y > 0x110) or left of the screen (screen x < -0x10). */
void move_and_remove_offscreen(struct Actor *body)
{
    s32 screen[3];

    body->posX = body->baseX + body->dx;
    body->posZ = body->baseZ + (s16)(u16)body->dh;
    body->dh -= 0x5E;
    screen[0] = body->posX / 0x100;
    screen[1] = body->posY / 0x100;
    screen[2] = body->posZ / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    if (screen[1] > 0x110)
        obj_release((struct PoolObj *)body);
    else if (screen[0] < -0x10)
        obj_release((struct PoolObj *)body);
}

/* Plays sprite action 2 on body, then moves body on to play_anim_by_flag1. */
void anim2_then_play_flag1(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 2, 0, 0);
    body->state = (void (*)(struct Actor *))play_anim_by_flag1;
}

/* Waits for the body's sprite flag 8 (set when its animation ends), then starts action 3, or 4 when
   unk98 bit 0 is set, plays sound 0x88 and hands over to play_anim_by_flag2. */
void play_anim_by_flag1(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        if (!((u32)body->ground & 1))
            sprite_set_action((struct SpriteObj *)body, 3, 0, 0);
        else
            sprite_set_action((struct SpriteObj *)body, 4, 0, 0);
        set_slot_value(0x88, -1);
        body->state = (void (*)(struct Actor *))play_anim_by_flag2;
    }
}

/* Once the body's sprite has reached the end of its animation (flags bit 3), plays action 5, or action 7
 * when unk98 bit 1 is set, then hands over to spawn_child_pose. */
void play_anim_by_flag2(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        if (!((u32)body->ground & 2))
            sprite_set_action((struct SpriteObj *)body, 5, 0, 0);
        else
            sprite_set_action((struct SpriteObj *)body, 7, 0, 0);
        body->state = (void (*)(struct Actor *))spawn_child_pose;
    }
}
