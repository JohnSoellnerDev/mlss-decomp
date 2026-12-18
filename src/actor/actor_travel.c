/* Traveller and walker actors that walk home from their owner, the shot children they spawn,
 * and their timed wait-and-act sequences. */

#include "global.h"
#include "struct/actor.h"
#include "struct/flags78_bits.h"
#include "struct/flags79_bits.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/action_bits.h"
#include "struct/part.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/actor_flags77_byte.h"
#include "struct/pose_flag_bits.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/actor_travel.h"
#include "gfx/sprite_objects.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "battle/partner_contact.h"

/* ActorPose.flags: the animation has reached its end */
#define POSE_ANIM_DONE 8

/* ActorPose.unk11 */
struct PoseFacingBits
{
    u8 low6 : 6;
    u8 mirrored : 1; /* facing the other way */
    u8 high : 1;
};

/* Once the current animation has finished: sets owner-state flag 0x40000000 (both copies), plays
 * action 6 (looping) and sound 0x9D, and spawns object 0x405A at the actor's position, facing the
 * same way, as its child. The child plays action 0 and holds its last frame, with tag 0xFF;
 * await_child_pose then waits for it. */
void spawn_child_405a(struct Actor *obj)
{
    s32 clearMask;
    struct ActorPart *part;

    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        set_cur_flags_both(0x40000000);
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        set_slot_value(0x9D, -1);
        obj->sprite->flags.bits.mode = 0;
        clearMask = ~6;
        part = obj->part;
        /* bit 6 of pose->unk11: facing (mirrored) */
        obj->child = (struct Actor *)obj_spawn((struct PoolObj *)part, 0x405A, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100,
                               ((u32)obj->sprite->mirror << 25) >> 31, 1);
        sprite_set_action((struct SpriteObj *)obj->child, 0, 0, 0);
        /* mode 1: hold the last frame */
        (obj->child)->sprite->flags.byte = ((obj->child)->sprite->flags.byte & clearMask) | 2;
        (obj->child)->drawGroup = 0xFF;
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))await_child_pose;
    }
}

/* Once the current animation has finished: releases the child, plays sound 0x6C and moves (speed 0x200)
 * to the part's target, playing action 2 (looping) facing the default way; turn_and_arrive follows. */
void finish_child_and_move(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        obj_release((struct PoolObj *)obj->child);
        set_slot_value(0x6C, -1);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->sprite->flags.bits.mode = 0;
        ((struct PoseFacingBits *)&obj->sprite->mirror)->mirrored = 0;
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))turn_and_arrive;
    }
}

/*
 * State: once the pose signals its event (flag 8), switch to action 6, play
 * sound 0x85 (set_slot_value plays a sound) and launch a projectile (sprite
 * 0x4059) from 12 px left / 50 px above this actor. The projectile flies at
 * 3 px per frame to the owner's part target; remove_if_no_index makes it hit
 * and vanish when it arrives.
 */
void spawn_child_4059(struct Actor *obj)
{
    struct Actor *owner;
    struct Actor *shot;
    struct ActorPart *part;

    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        set_slot_value(0x85, -1);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))pose_update_if_visible_g;
        owner = obj->owner;
        part = obj->part;
        shot = (struct Actor *)obj_spawn((struct PoolObj *)part, 0x4059, obj->posX / 0x100 - 12, obj->posY / 0x100,
                         obj->posZ / 0x100 + 50, 1, 1);
        obj->child = shot;
        shot->drawGroup = 0xFF;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        shot->param9C = obj->param9C;
        shot->paramA0 = obj->paramA0;
        shot->paramA4 = obj->paramA4;
        shot->paramA8 = obj->paramA8;
        /* fly to the owner part's target (absolute target, speed 3.0) */
        shot->targetX = owner->part->targetX;
        shot->targetY = owner->part->targetY;
        shot->targetZ = owner->part->targetH;
        ((struct Flags79Bits *)&shot->flags)->bit5 = 1;
        shot->motionSpeed = 0x300;
        shot->motionStart = 0;
        start_motion((struct MotionObj *)shot);
        shot->anim = (const u8 *)(s32)obj->anim;
        obj_list_push_arg((struct SpriteObj *)shot, 0);
        shot->state = (void (*)(struct Actor *))(void (*)(struct Actor *))remove_if_no_index;
    }
}

/*
 * State: once the actor's pose sets flag 8, switches it to action 0xA, plays
 * sound slot 0x85 and spawns a type-0x4059 child 12 px left of and 50 px above
 * it. The child copies the actor's params, moves (speed 0x300) to the owner's
 * part target and removes itself once its index is clear.
 */
void spawn_child_4059_b(struct Actor *obj)
{
    struct Actor *owner;
    struct Actor *child;
    struct ActorPart *part;

    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))pose_update_if_visible_f;
        set_slot_value(0x85, -1);
        owner = obj->owner;
        part = obj->part;
        child = (struct Actor *)obj_spawn((struct PoolObj *)part, 0x4059, obj->posX / 0x100 - 0xC, obj->posY / 0x100,
                          obj->posZ / 0x100 + 0x32, 1, 1);
        obj->child = child;
        child->drawGroup = 0xFF;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        child->targetX = owner->part->targetX;
        child->targetY = owner->part->targetY;
        child->targetZ = owner->part->targetH;
        ((struct Flags79Bits *)&child->flags)->bit5 = 1;
        child->motionSpeed = 0x300;
        child->motionStart = 0;
        start_motion((struct MotionObj *)child);
        child->anim = (const u8 *)(s32)obj->anim;
        obj_list_push_arg((struct SpriteObj *)child, 0);
        child->state = (void (*)(struct Actor *))(void (*)(struct Actor *))remove_if_no_index;
    }
}

/* While the object's index is 0, counts its timer down; when it runs out the object leaves
 * the list and starts moving 0x3000 to the right of its base, set to action 2 and state
 * wait_for_index. */
void release_then_move(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if ((s16)timer <= 0)
        {
            obj_list_remove((struct SpriteObj *)obj);
            obj->targetX = obj->baseX + 0x3000;
            obj->targetY = obj->baseY;
            obj->targetZ = obj->baseZ;
            ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
            obj->motionSpeed = 0x600;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            obj->sprite->flags.bits.mode = 0;
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
        }
    }
}

extern struct World *gWorld;

extern struct Sys gSys;

// The template record starts 8 bytes into the data record and has the layout of an actor.
struct Template
{
    u8 filler0[0x2C];
    struct Actor *owner;
    u8 filler30[0x6C - 0x30];
    const u8 *anim;
};

// The sprite node an actor draws with (sprite_node_take).
struct Oam
{
    struct Oam *next;
    struct Sprite *pose;
    void **link;
    u8 index : 5;
    u8 unkC_5 : 3;
};

struct AffineSet
{
    u8 filler0[0x6];
    volatile u16 pa;
    u8 filler8[0xE - 0x8];
    volatile u16 pb;
    u8 filler10[0x16 - 0x10];
    volatile u16 pc;
    u8 filler18[0x1E - 0x18];
    volatile u16 pd;
};


// The rotation entry of the object's sprite: sys flag bit 3 selects the bank, the OAM index the entry.
static inline struct AffineSet *oam_affine_group_of(struct Actor *obj)
{
    u32 bank = gSys.oamBank;
    u32 off;
    bank <<= 10;
    off = (((struct Oam *)obj->node)->index << 5) + (u32)&gSys.oam;
    return (struct AffineSet *)(bank + off);
}

// A spawned part takes over bits 5 and 6 of the template flags.
static inline void copy_template_flags(struct Actor *part, struct ActorPart *data)
{
    part->flags77.bits.unk77_6 = data->body.flags77.bits.unk77_6;
    part->flags77.bits.unk77_5 = data->body.flags77.bits.unk77_5;
}

// How far (in pixels) a jumping part lands past its owner, by its mode.
static inline s32 part_jump_overshoot(struct Actor *obj)
{
    s32 off;

    switch (obj->ground)
    {
    case 0:
        off = 0;
        break;
    case 1:
        off = 0;
        break;
    case 2:
        off = 0x1A;
        break;
    case 3:
        off = 0x1E;
        break;
    }
    return off;
}


// Once the current animation has ended: switch to action 5, play sound 0x85 and launch a shot
// (object 0x4068, with effect 0xC52) from just in front of the actor toward a fixed point near
// the owner's target position (32 px behind, 4 px up in y, 16 px higher). The shot bursts into an
// effect when it arrives (place_effect_and_remove).
void spawn_child_4068_sprite(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *owner;
    s32 pixelX;
    s32 pixelY;
    s32 pixelH;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = pose_update_if_visible_e;
        set_slot_value(0x85, -1);

        // Positions are 24.8 fixed point; spawning works in whole pixels.
        pixelX = obj->posX / 0x100;
        pixelY = obj->posY / 0x100;
        pixelH = obj->posZ / 0x100;
        owner = obj->owner;
        shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4068, pixelX - 12, pixelY, pixelH + 50, 1, 1);
        effect_spawn_at(0xC52, pixelX, pixelY, pixelH, obj);
        obj->child = shot;

        shot->drawGroup = 0xFF;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        shot->param9C = obj->param9C;
        shot->paramA0 = obj->paramA0;
        shot->paramA4 = obj->paramA4;
        shot->paramA8 = obj->paramA8;
        shot->timer = 0;

        shot->targetX = owner->part->targetX - 0x2000;
        shot->targetY = owner->part->targetY - 0x400;
        shot->targetZ = owner->part->targetH + 0x1000;
        ((struct Flags79Bits *)&shot->flags)->bit5 = 1;
        shot->motionSpeed = 0x400;
        shot->motionStart = 0;
        start_motion((struct MotionObj *)shot);

        shot->anim = obj->anim;
        obj_list_push_arg((struct SpriteObj *)shot, 0);
        shot->state = place_effect_and_remove;
    }
}

// Once the current animation has ended: switch to action 9, play sound 0x85 and launch a shot
// (object 0x4068, with effect 0xC52) from just in front of the actor toward a fixed point near
// the owner's target position (32 px behind, 4 px down in y, 18 px higher). The shot bursts into an
// effect when it arrives (place_effect_and_remove).
void spawn_child_4068_sprite_b(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *owner;
    s32 pixelX;
    s32 pixelY;
    s32 pixelH;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        obj->state = pose_update_if_visible_d;
        set_slot_value(0x85, -1);

        // Positions are 24.8 fixed point; spawning works in whole pixels.
        pixelX = obj->posX / 0x100;
        pixelY = obj->posY / 0x100;
        pixelH = obj->posZ / 0x100;
        owner = obj->owner;
        shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4068, pixelX - 10, pixelY, pixelH + 40, 1, 1);
        effect_spawn_at(0xC52, pixelX, pixelY, pixelH, obj);
        obj->child = shot;

        shot->drawGroup = 0xFF;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        shot->param9C = obj->param9C;
        shot->paramA0 = obj->paramA0;
        shot->paramA4 = obj->paramA4;
        shot->paramA8 = obj->paramA8;
        shot->timer = 0;

        shot->targetX = owner->part->targetX - 0x2000;
        shot->targetY = owner->part->targetY + 0x400;
        shot->targetZ = owner->part->targetH + 0x1200;
        ((struct Flags79Bits *)&shot->flags)->bit5 = 1;
        shot->motionSpeed = 0x400;
        shot->motionStart = 0;
        start_motion((struct MotionObj *)shot);

        shot->anim = obj->anim;
        obj_list_push_arg((struct SpriteObj *)shot, 0);
        shot->state = place_effect_and_remove;
    }
}

// Once the current animation has ended: switch to action 5, play sound 0x85 and launch a shot
// (object 0x4068, with effect 0xC59) from just in front of the actor toward the owner's target
// position, offset by (timer, paramA0, paramA4) pixels. The shot bursts into an effect when it
// arrives (place_effect_and_remove).
void spawn_child_4068_sprite_c(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *owner;
    s32 pixelX;
    s32 pixelY;
    s32 pixelH;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = pose_update_if_visible_c;
        set_slot_value(0x85, -1);

        // Positions are 24.8 fixed point; spawning works in whole pixels.
        pixelX = obj->posX / 0x100;
        pixelY = obj->posY / 0x100;
        pixelH = obj->posZ / 0x100;
        owner = obj->owner;
        shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4068, pixelX - 12, pixelY, pixelH + 50, 1, 1);
        effect_spawn_at(0xC59, pixelX, pixelY, pixelH, obj);
        obj->child = shot;

        shot->drawGroup = 0xFF;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        shot->param9C = obj->param9C;
        shot->paramA0 = obj->paramA0;
        shot->paramA4 = obj->paramA4;
        shot->paramA8 = obj->paramA8;
        shot->timer = 0;

        // Fly to the owner's target, offset by the pixel offsets kept in timer/paramA0/paramA4.
        shot->targetX = owner->part->targetX + (obj->param9C << 8);
        shot->targetY = owner->part->targetY + (obj->paramA0 << 8);
        shot->targetZ = owner->part->targetH + (obj->paramA4 << 8);
        ((struct Flags79Bits *)&shot->flags)->bit5 = 1;
        shot->motionSpeed = 0x300;
        shot->motionStart = 0;
        start_motion((struct MotionObj *)shot);

        shot->anim = obj->anim;
        obj_list_push_arg((struct SpriteObj *)shot, 0);
        shot->state = place_effect_and_remove;
    }
}

// Once the current animation has ended: switch to action 9, play sound 0x85 and launch a shot
// (object 0x4068) from just in front of the actor toward the owner's target position, offset by
// (timer, paramA0, paramA4) pixels. The shot inherits the actor's flags77 bits 5 and 6 and bursts
// into an effect when it arrives (place_effect_and_remove).
void spawn_child_4068_sprite_d(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *owner;
    s32 pixelX;
    s32 pixelY;
    s32 pixelH;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        obj->state = pose_update_if_visible_b;
        set_slot_value(0x85, -1);

        // Positions are 24.8 fixed point; spawning works in whole pixels.
        pixelX = obj->posX / 0x100;
        pixelY = obj->posY / 0x100;
        pixelH = obj->posZ / 0x100;
        owner = obj->owner;
        shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4068, pixelX - 10, pixelY, pixelH + 22, 1, 1);
        effect_spawn_at(0xC59, pixelX, pixelY, pixelH, obj);
        obj->child = shot;

        shot->drawGroup = 0xFF;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        shot->param9C = obj->param9C;
        shot->paramA0 = obj->paramA0;
        shot->paramA4 = obj->paramA4;
        shot->paramA8 = obj->paramA8;
        shot->timer = 0;

        // Fly to the owner's target, offset by the pixel offsets kept in timer/paramA0/paramA4.
        shot->targetX = owner->part->targetX + (obj->param9C << 8);
        shot->targetY = owner->part->targetY + (obj->paramA0 << 8);
        shot->targetZ = owner->part->targetH + (obj->paramA4 << 8);
        ((struct Flags79Bits *)&shot->flags)->bit5 = 1;
        shot->motionSpeed = 0x300;
        shot->motionStart = 0;
        start_motion((struct MotionObj *)shot);

        shot->anim = obj->anim;
        obj_list_push_arg((struct SpriteObj *)shot, 0);
        shot->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
        shot->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
        shot->state = place_effect_and_remove;
    }
}

/* Aims a traveller at its target: sets its affine rotation to the direction from the target to the
   traveller (the template's dx/dy hold the same cos and sin), then lays its path nodes on the straight
   line between them: at (2i - 1) / 26 of the way when it has a child to aim at, otherwise spaced at
   the template's pace (speed, from obj->dx). Returns the length of the path. */
s32 travel_aim_at_target(struct Actor *obj)
{
    struct Actor *tmpl;
    struct PathNode *node;
    s32 fromX;
    s32 fromY;
    s32 fromH;
    s32 toX;
    s32 toY;
    s32 toH;
    s32 dx;
    s32 dy;
    s32 len;
    s32 cosScaled;
    s32 sinScaled;
    struct AffineSet *affine;
    s32 pathLength;
    s32 startX;
    s32 startY;
    s32 startH;
    s32 odd;

    tmpl = (struct Actor *)((u8 *)obj->part + 8);
    fromX = obj->targetX / 0x100;
    fromY = obj->targetY / 0x100;
    fromH = obj->targetZ / 0x100;
    if (obj->child != NULL)
    {
        toX = obj->child->baseX / 0x100;
        toY = obj->child->baseY / 0x100;
        toH = obj->child->baseZ / 0x100;
    }
    else
    {
        toX = obj->part->body.targetX / 0x100;
        toY = obj->part->body.targetY / 0x100;
        toH = obj->part->body.targetZ / 0x100;
    }
    offset_three_words_camera(&fromX, &fromY, &fromH, 0);
    offset_three_words_camera(&toX, &toY, &toH, 0);
    dx = fromX - toX;
    dy = fromY - toY;
    len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx << 8, len);
    sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy << 8, len);
    tmpl->dx = cosScaled;
    tmpl->dy = sinScaled;
    affine = oam_affine_group_of(obj);
    affine->pa = cosScaled;
    affine->pb = sinScaled;
    affine->pc = -sinScaled;
    affine->pd = cosScaled;

    startX = obj->targetX;
    startY = obj->targetY;
    startH = obj->targetZ;
    if (obj->child != NULL)
    {
        s32 endX = obj->child->baseX;
        s32 endY = obj->child->baseY;
        s32 endH = obj->child->baseZ;
        s32 ofsX = endX - startX;
        s32 ofsY = endY - startY;
        s32 ofsH = endH - startH;

        for (node = (struct PathNode *)&obj->nodes, odd = 1; node != NULL; node = node->next, odd += 2)
        {
            node->x = startX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsX * odd, 0x1A);
            node->y = startY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsY * odd, 0x1A);
            node->h = startH + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsH * odd, 0x1A);
        }
    }
    else
    {
        s32 endX = tmpl->targetX;
        s32 endY = tmpl->targetY;
        s32 endH = tmpl->targetZ;
        s32 stepX = (endX - startX) / 8;
        s32 stepY = (endY - startY) / 8;
        s32 stepH = (endH - startH) / 8;
        s32 dist;
        s32 speed;

        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(stepX * stepX + stepY * stepY + stepH * stepH);
        pathLength = dist << 3;
        speed = (s16)obj->dx;
        stepX *= speed;
        stepY *= speed;
        stepH *= speed;
        dist *= 13;
        for (node = (struct PathNode *)&obj->nodes, odd = 1; node != NULL; node = node->next, odd += 2)
        {
            node->x = startX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(stepX * odd, dist);
            node->y = startY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(stepY * odd, dist);
            node->h = startH + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(stepH * odd, dist);
        }
    }
    return pathLength;
}

/*
 * Counts the object's step down each frame. When it runs out, spawns a traveler actor at this object's
 * spot, hands it the owner's links and parameters, links it to 11 new nodes and sends it to the owner's
 * position. The object then waits 6 frames and turns off the two slots 0x5C and 0x5E.
 */
void wait_then_spawn_traveler(struct Actor *obj)
{
    u16 *stepLeft;
    u16 stepBefore;
    struct Actor *traveler;
    struct ActorPart *ownerData;
    void **node;
    void **link;
    u16 *timer;
    s32 *targetX;
    s32 *targetY;
    s32 *targetH;
    s32 i;

    stepLeft = &obj->timer;
    stepBefore = *stepLeft;
    *stepLeft = stepBefore - 1;
    if ((s16)stepBefore <= 0)
    {
        traveler = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4066, (obj->posX / 0x100) - 0xA, obj->posY / 0x100, (obj->posZ / 0x100) + 0x18, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = traveler;
        traveler->dx = 0;
        ((struct Flags79Bit0 *)&traveler->flags)->bit0 = 1;
        traveler->targetX = traveler->baseX;
        traveler->targetY = traveler->baseY;
        traveler->targetZ = traveler->baseZ;
        traveler->drawGroup = 0;
        ((struct ActionBits *)&traveler->mode)->mode = 3;
        traveler->owner = obj->owner;
        traveler->param9C = obj->param9C;
        traveler->paramA0 = obj->paramA0;
        traveler->paramA4 = obj->paramA4;
        traveler->paramA8 = obj->paramA8;
        sprite_node_take_link((struct NodeDesc *)traveler);
        ((struct Oam *)traveler->node)->index = gWorld->affine.bits.affineNext--;

        timer = &obj->timer;
        targetX = &obj->targetX;
        targetY = &obj->targetY;
        targetH = &obj->targetZ;

        link = (void **)&traveler->nodes;
        for (i = 0; i < 11; i++)
        {
            node = (void **)sprite_node_alloc(traveler->posX, traveler->posY, traveler->posZ);
            *link = node;
            link = node;
        }
        *link = 0;
        traveler->state = travel_then_spawn_home;

        ownerData = obj->owner->part;
        *targetX = ownerData->targetX;
        *targetY = ownerData->targetY;
        *targetH = ownerData->targetH;
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->state = arrive_when_timer_done;
        *timer = 6;
        set_slot_value(0x5C, -1);
        set_slot_value(0x5E, -1);
    }
}

// Moves the traveler along its path to the target (travel_aim_at_target), timer / 2 px a frame
// (dx counts the distance). Once it has covered the path, spawns a copy of its data's template
// (kind 0x4066, action 1) at the data's spawn point, which waits 6 frames and is removed
// (wait_then_remove_part); the traveler itself shrinks away over 0x10 frames (settle_aim_then_finish).
void travel_then_spawn_home(struct Actor *obj)
{
    struct ActorPart *data;
    struct Template *template;
    struct Actor *spawned;
    s32 pathLength;
    u16 *distance;

    distance = &obj->dx;
    *distance = (obj->param9C << 7) + *distance;
    pathLength = travel_aim_at_target(obj);
    if (((s16)*distance << 1) >= pathLength)
    {
        data = obj->part;
        template = (struct Template *)((u8 *)data + 8);
        spawned = (struct Actor *)obj_spawn((struct PoolObj *)data, 0x4066, data->body.targetX / 0x100, data->body.targetY / 0x100, data->body.targetZ / 0x100, 0, 1);
        sprite_set_action((struct SpriteObj *)spawned, 1, 0, 0);
        spawned->drawGroup = 0xFF;
        ((struct Flags79Bit0 *)&spawned->flags)->bit0 = 1;
        ((struct ActionBits *)&spawned->mode)->mode = 3;
        spawned->owner = template->owner;
        spawned->anim = template->anim;
        obj_list_push_arg((struct SpriteObj *)spawned, 0);
        copy_template_flags(spawned, data);
        spawned->sprite->flags.bits.mode = 0;
        spawned->state = wait_then_remove_part;
        spawned->timer = 6;
        obj->child = spawned;
        obj->timer = 0x10;
        obj->state = settle_aim_then_finish;
    }
}

// The traveler's last state: keeps it on its path (travel_aim_at_target) while it shrinks away,
// its affine matrix the data's direction (dirX, dirY) rotation scaled by 18 / step as step counts
// down from 0x10. At step 1 it clears data->mark, stops sound 0x5E and removes itself.
void settle_aim_then_finish(struct Actor *obj)
{
    u16 *step;
    s32 cosScaled;
    s32 sinScaled;
    struct AffineSet *group;

    travel_aim_at_target(obj);
    step = &obj->timer;
    *step = *step - 1;
    if ((s16)*step <= 0x12)
    {
        cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->body.dx * 18, (s16)*step);
        sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->body.dy * 18, (s16)*step);
        group = oam_affine_group_of(obj);
        group->pa = cosScaled;
        group->pb = sinScaled;
        group->pc = -sinScaled;
        group->pd = cosScaled;
        if ((s16)*step == 1)
        {
            obj->part->body.timer = 0;
            sound_stop_song(0x5E);
            obj_release((struct PoolObj *)obj);
        }
    }
}

/* Counts the wait in obj->step down. When it runs out, spawns the walker next to the owner (on
   the side of its pose's turn), gives it its pose, nodes and parameters, and aims obj at the
   owner's position offset by a fixed step, mirrored for the second of the owner's two data
   records. Then obj starts action 4 and sets the two slots it waited for. */
void wait_then_spawn_walker(struct Actor *obj)
{
    u16 *counter;
    u16 before;
    struct Actor *walker;
    struct Oam *head;
    void **node;
    void **link;
    struct ActorPart *firstData;
    struct ActorPart *secondData;
    struct ActorPart *ownerData;
    s16 offsetX;
    s16 offsetY;
    s16 offsetH;
    s32 dx;
    s32 dy;
    s32 dh;
    s32 i;

    counter = &obj->timer;
    before = *counter;
    *counter = before - 1;
    if ((s16)before <= 0)
    {
        walker = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4066, (obj->posX / 0x100) - 0xA, obj->posY / 0x100, (obj->posZ / 0x100) + 0x18, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = walker;
        walker->dx = 0;
        ((struct Flags79Bit0 *)&walker->flags)->bit0 = 1;
        walker->targetX = walker->baseX;
        walker->targetY = walker->baseY;
        walker->targetZ = walker->baseZ;
        walker->drawGroup = 0;
        ((struct ActionBits *)&walker->mode)->mode = 3;
        walker->owner = obj->owner;
        walker->param9C = obj->param9C;
        walker->paramA0 = obj->paramA0;
        walker->paramA4 = obj->paramA4;
        walker->paramA8 = obj->paramA8;
        link = (void **)&walker->nodes;
        head = (struct Oam *)sprite_node_take();
        walker->node = (struct SpriteNode *)head;
        head->pose = walker->sprite;
        head->link = link;
        head->index = gWorld->affine.bits.affineNext--;

        link = (void **)&walker->nodes;
        for (i = 0; i < 11; i++)
        {
            node = (void **)sprite_node_alloc(walker->posX, walker->posY, walker->posZ);
            *link = node;
            link = node;
        }
        *link = 0;
        walker->state = walk_then_spawn_home;

        firstData = obj->owner->part;
        if (firstData->slot == -2)
            firstData = (struct ActorPart *)((u8 *)firstData - 0x130);
        secondData = (struct ActorPart *)((u8 *)firstData + 0x130);
        dx = 0xE;
        dy = -0x20;
        dh = 0;
        move_step(&offsetX, &offsetY, &offsetH, dx, dy, dh, 0x2000);
        if (obj->owner->part == secondData)
        {
            offsetX = -offsetX;
            offsetY = -offsetY;
            offsetH = -offsetH;
        }
        ownerData = obj->owner->part;
        obj->targetX = ownerData->targetX + offsetX;
        obj->targetY = ownerData->targetY + offsetY;
        obj->targetZ = ownerData->targetH + offsetH;
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->timer = 1;
        obj->state = start_action5_if_idle;
        set_slot_value(0x5C, -1);
        set_slot_value(0x5E, -1);
    }
}

// Walks the object 3 px a frame (dx counts the distance) along its path to the target
// (travel_aim_at_target). Once it has covered the path, spawns a copy of its data's template
// (kind 0x4066, action 1) at the data's spawn point, which waits 60 frames and then moves to the
// partner (wait_then_start_motion); the walker itself shrinks away (settle_aim_then_remove).
void walk_then_spawn_home(struct Actor *obj)
{
    struct ActorPart *data;
    struct Template *template;
    struct Actor *spawned;
    s32 pathLength;

    obj->dx += 0x300;
    pathLength = travel_aim_at_target(obj);
    if (((s16)obj->dx << 1) < pathLength)
        return;
    data = obj->part;
    template = (struct Template *)((u8 *)data + 8);
    spawned = (struct Actor *)obj_spawn((struct PoolObj *)data, 0x4066, data->body.targetX / 0x100, data->body.targetY / 0x100, data->body.targetZ / 0x100, 0, 1);
    sprite_set_action((struct SpriteObj *)spawned, 1, 0, 0);
    spawned->sprite->flags.bits.mode = 0;
    spawned->drawGroup = 0xFF;
    spawned->owner = template->owner;
    ((struct Flags79Bit0 *)&spawned->flags)->bit0 = 1;
    spawned->anim = template->anim;
    obj_list_push_arg((struct SpriteObj *)spawned, 0);
    copy_template_flags(spawned, data);
    spawned->timer = 60;
    spawned->state = wait_then_start_motion;
    obj->child = spawned;
    obj->timer = 0;
    obj->state = settle_aim_then_remove;
}

// The walker's last state (after walk_then_spawn_home): keeps it on its path (travel_aim_at_target).
// While step is non-zero (walk_then_spawn_home leaves it at 0 until it is set) it counts step down and
// shrinks away, its affine matrix the data's direction (dirX, dirY) rotation scaled by 16 / step.
// At step 1 it stops sound 0x5E, clears data->mark and removes the object it spawned and itself.
void settle_aim_then_remove(struct Actor *obj)
{
    u16 *step;
    u16 before;
    s32 cosScaled;
    s32 sinScaled;
    struct AffineSet *group;

    travel_aim_at_target(obj);
    step = &obj->timer;
    before = *step;
    if (*(s16 *)step != 0)
    {
        *step = before - 1;
        cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->body.dx << 4, (s16)*step);
        sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->body.dy << 4, (s16)*step);
        group = oam_affine_group_of(obj);
        group->pa = cosScaled;
        group->pb = sinScaled;
        group->pc = -sinScaled;
        group->pd = cosScaled;
        if ((s16)*step <= 1)
        {
            sound_stop_song(0x5E);
            obj->part->body.timer = 0;
            obj_release((struct PoolObj *)obj->child);
            obj_release((struct PoolObj *)obj);
        }
    }
}

/* Counts the object's wait (step) down. Once it has run out, aims the object at its owner's part entry (the
   entry 0x130 bytes after the owner's data, or 0x130 before it when partNo is -2), starts the motion at speed
   0x100 and hands over to sub_0808C7C8. */
void wait_then_start_motion(struct Actor *obj)
{
    u16 frames = obj->timer;

    obj->timer = frames - 1;
    if ((s16)frames <= 0)
    {
        struct Part *entry;
        if (obj->owner->part->slot == -2)
            entry = (struct Part *)((u8 *)obj->owner->part - 0x130);
        else
            entry = (struct Part *)((u8 *)obj->owner->part + 0x130);
        obj->targetX = entry->unkD8;
        obj->targetY = entry->unkDC;
        obj->targetZ = entry->unkE0;
        ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = sub_0808C7C8;
    }
}

/* Sets slot 0xAF to -1 and plays the action for the object's mode (action 7 for modes 1 and 3, action 3 for modes 0 and 2),
   clears the pose's mode, and waits 24 frames in wait_then_set_action before the next action. */
void set_action_by_mode(struct Actor *obj)
{
    u16 wait;

    set_slot_value(0xAF, -1);
    switch (obj->ground)
    {
    case 1:
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        break;
    case 0:
    case 2:
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        break;
    case 3:
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        break;
    }
    obj->sprite->flags.bits.mode = 0;
    switch (obj->ground)
    {
    case 1:
        wait = 0x18;
        break;
    case 0:
    case 2:
        wait = 0x18;
        break;
    case 3:
        wait = 0x18;
        break;
    }
    obj->timer = wait;
    obj->state = wait_then_set_action;
}

/* Once the actor's pose is visible: plays its action for its mode, then spawns part 0x405D to the actor's
 * left (offsets depend on the mode), hands it the actor's parameters and starts its jump. */
void spawn_part_by_mode(struct Actor *obj)
{
    s32 nearXOff = 0x1B;
    s32 xOff;
    s32 yOff;
    s32 x;
    s32 y;
    struct Actor *part;
    struct Actor *owner;

    if (obj->sprite->flags.bits.animDone)
    {
        switch (obj->ground)
        {
        case 1:
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
            break;
        case 0:
        case 2:
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            break;
        case 3:
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
            break;
        }
        obj->state = pose_update_if_visible_a;
        set_slot_value(0x11A, -1);
        owner = obj->owner;
        switch (obj->ground)
        {
        case 1:
            xOff = nearXOff;
            break;
        case 0:
        case 2:
            xOff = 0x35;
            break;
        case 3:
            xOff = 0x1B;
            break;
        }
        x = (obj->posX / 0x100) - xOff;
        switch (obj->ground)
        {
        case 1:
            yOff = -5;
            break;
        case 0:
        case 2:
            yOff = -9;
            break;
        case 3:
            yOff = -5;
            break;
        }
        y = (obj->posY / 0x100) + yOff;
        part = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x405D, x, y, obj->posZ / 0x100, 1, 1);
        obj->child = part;
        part->drawGroup = 0xFF;
        ((struct Flags78Bits *)&part->flags78)->kind = 1;
        part->param9C = obj->param9C;
        part->paramA0 = obj->paramA0;
        part->paramA4 = obj->paramA4;
        part->paramA8 = obj->paramA8;
        part->anim = obj->anim;
        part->ground = obj->ground;
        part->owner = owner;
        part_jump_setup(part);
    }
}

/*
 * Starts a part's jump toward its owner's position. The landing point is pulled out along the way
 * by the overshoot, the peak height depends on the mode (0x14 for modes 0-1, 0x37 for 2-3, in 8.8),
 * and the gravity is 0x400 or 0x600 with a scale of 1. The jump speed comes from jump_velocity,
 * and the object then runs jump_arc_step.
 */
void part_jump_setup(struct Actor *obj)
{
    struct Actor *owner = obj->owner;
    struct ActorPart *data = owner->part;
    s32 dx = (data->targetX - obj->baseX) / 4;
    s32 dy = (data->targetY - obj->baseY) / 4;
    s32 dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    s32 apexH;
    s32 riseH;
    s32 baseGravity;
    s32 gravityScale;
    s32 gravity;

    obj->targetX = obj->baseX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * (dist + (part_jump_overshoot(obj) << 6)), dist) * 2;
    obj->targetY = obj->baseY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * (dist + (part_jump_overshoot(obj) << 6)), dist) * 2;
    obj->targetZ = owner->part->targetH;
    switch (obj->ground)
    {
    case 0:
        apexH = 0x14;
        break;
    case 1:
        apexH = 0x14;
        break;
    case 2:
        apexH = 0x37;
        break;
    case 3:
        apexH = 0x37;
        break;
    }
    riseH = (apexH << 8) - obj->baseZ;
    if (riseH <= 0)
        riseH = 1;
    switch (obj->ground)
    {
    case 0:
        baseGravity = 0x400;
        break;
    case 1:
        baseGravity = 0x400;
        break;
    case 2:
        baseGravity = 0x600;
        break;
    case 3:
        baseGravity = 0x600;
        break;
    }
    switch (obj->ground)
    {
    case 0:
        gravityScale = 0x100;
        break;
    case 1:
        gravityScale = 0x100;
        break;
    case 2:
        gravityScale = 0x100;
        break;
    case 3:
        gravityScale = 0x100;
        break;
    }
    gravity = baseGravity * gravityScale / 0x100;
    obj->dhStep = jump_velocity((s16 *)&obj->dx, &obj->dy, (s16 *)&obj->dh, obj->targetX - obj->baseX,
                               obj->targetY - obj->baseY, obj->targetZ - obj->baseZ, riseH, gravity, 0x100, 0);
    obj_list_push_arg((struct SpriteObj *)obj, 0);
    obj->state = jump_arc_step;
}

// One frame of a jump: the object moves along its velocity and rises or falls under its speed.
// When it reaches the target height it lands on the target point and aims a new jump at its
// owner's position (overshooting it by the mode's amount), with an apex and gravity that depend
// on the mode. Then it switches to the landing state.
void jump_arc_step(struct Actor *obj)
{
    struct Actor *owner;
    s32 dx;
    s32 dy;
    s32 dist;

    obj->dh += obj->dhStep;
    obj->posX += (s16)obj->dx;
    obj->posY += obj->dy;
    obj->posZ += (s16)obj->dh;
    if (obj->targetZ >= obj->posZ)
    {
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        owner = obj->owner;
        dx = (owner->part->targetX - obj->baseX) / 4;
        dy = (owner->part->targetY - obj->baseY) / 4;
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
        obj->targetX = obj->baseX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * (dist + (part_jump_overshoot(obj) << 6)), dist) * 4;
        obj->targetY = obj->baseY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * (dist + (part_jump_overshoot(obj) << 6)), dist) * 4;
        obj->targetZ = owner->part->targetH;
        {
            s32 apexPx;
            s32 apexH;
            s32 gravityAccel;
            s32 gravityScale;
            s32 gravity;

            switch (obj->ground)
            {
            case 0:
                apexPx = 0x14;
                break;
            case 1:
                apexPx = 0x14;
                break;
            case 2:
                apexPx = 0x37;
                break;
            case 3:
                apexPx = 0x37;
                break;
            }
            apexH = apexPx << 8;
            switch (obj->ground)
            {
            case 0:
                gravityAccel = 0x400;
                break;
            case 1:
                gravityAccel = 0x400;
                break;
            case 2:
                gravityAccel = 0x600;
                break;
            case 3:
                gravityAccel = 0x600;
                break;
            }
            switch (obj->ground)
            {
            case 0:
                gravityScale = 0x100;
                break;
            case 1:
                gravityScale = 0x100;
                break;
            case 2:
                gravityScale = 0x100;
                break;
            case 3:
                gravityScale = 0x100;
                break;
            }
            gravity = gravityAccel * gravityScale / 0x100;
            obj->dhStep = jump_velocity((s16 *)&obj->dx, &obj->dy, (s16 *)&obj->dh, obj->targetX - obj->baseX,
                                       obj->targetY - obj->baseY, obj->targetZ - obj->baseZ, apexH, gravity, 0x100, 0);
        }
        obj->state = part_landing_step;
    }
}

/* One frame of a falling part: speeds it up, moves it, and once its height reaches the target
 * it spawns the landing effect at its 8.8 fixed-point position, stops the landing song and
 * releases the part. */
void part_landing_step(struct Actor *obj)
{
    s32 pos_x;
    s32 pos_y;
    s32 height;

    obj->dh += obj->dhStep;
    pos_x = obj->posX + (s16)obj->dx;
    obj->posX = pos_x;
    pos_y = obj->posY + obj->dy;
    obj->posY = pos_y;
    height = obj->posZ + (s16)obj->dh;
    obj->posZ = height;
    if (obj->targetZ >= height)
    {
        effect_spawn_at(0xC67, pos_x / 256, pos_y / 256, height / 256, obj);
        sound_stop_song(0x11A);
        set_slot_value(0xAD, -1);
        obj_release((struct PoolObj *)obj);
    }
}

#define POSE_FLAG_ANIM_DONE 0x08 // Pose.flags: the current animation has finished

/* Pose.flags: the current animation has ended */
#define POSE_FLAG_ANIM_END 8

/* Calls on_arrive for the actor when its pose has flag 8 set; otherwise does nothing. */
void pose_update_if_visible_a(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        on_arrive(obj);
    }
}

/* Counts obj->timer down. When it runs out, plays sound 0x128, sets the pose for obj->mode,
 * and moves on to spawn_part_by_mode. */
void wait_then_set_action(struct Actor *obj)
{
    u16 timer = obj->timer;

    obj->timer = timer - 1;
    if ((s16)timer <= 0)
    {
        set_slot_value(0x128, -1);
        switch (obj->ground)
        {
        case 1:
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
            break;
        case 0:
        case 2:
            sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
            break;
        case 3:
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
            break;
        }
        obj->state = spawn_part_by_mode;
    }
}

/* Part step for wait mode 3: hands the part over to arm_wait_by_mode in mode 3 and reports the step as taken (1). */
s32 part_step_wait_mode_3(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))arm_wait_by_mode;
    obj->ground = 3;
    return 1;
}

/* Step handler: hands the arm over to arm_wait_by_mode in wait mode 2; returns 1. */
s32 part_step_wait_mode_2(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))arm_wait_by_mode;
    obj->ground = 2;
    return 1;
}

/* Sets the wait mode to 1 and hands the actor to arm_wait_by_mode. Returns the mode. */
s32 part_step_wait_mode_1(struct Actor *obj)
{
    s32 mode;

    obj->state = (void (*)(struct Actor *))arm_wait_by_mode;
    mode = 1;
    obj->ground = mode;
    return mode;
}

/* Part step for wait mode 0: hands the part over to arm_wait_by_mode in mode 0 and reports the step as taken (1). */
s32 part_step_wait_mode_0(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))arm_wait_by_mode;
    obj->ground = 0;
    return 1;
}

/* Runs after wait_then_start_motion's motion: stores how far obj sits from its base position
 * (dx, dy, dh) and goes on to clear_record_b4. */
void sub_0808C7C8(struct Actor *obj)
{
    obj->dx = obj->posX - obj->baseX;
    obj->dy = obj->posY - obj->baseY;
    obj->dh = obj->posZ - obj->baseZ;
    obj->state = clear_record_b4;
}

/* Once the actor's timer has run out, plays action 5, gives its child a timer of 16 frames and moves
   the actor on to on_arrive_if_posed_b. */
void start_action5_if_idle(struct Actor *obj)
{
    if ((s16)obj->timer == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->child->timer = 0x10;
        obj->state = on_arrive_if_posed_b;
    }
}

/* Step handler: switches the actor to the art2 arm state and reports the step as done. */
s32 part_step_arm_timed_motion_art2_v12(struct Actor *obj)
{
    obj->state = arm_timed_motion_art2_v12;
    return 1;
}

/* Each frame, while the owner is not flagged 0x80 and stands at height 0, the part is linked to its
 * owner. Its timer then counts down; when it runs out, the data's unkB4 is cleared if its unk38 is 0,
 * song 0x5E stops, and the part is released. */
void wait_then_remove_part(struct Actor *obj)
{
    struct Actor *owner = obj->owner;
    u16 timer;
    s32 v;

    if (!(owner->mode & 0x80) && owner->posZ == 0)
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)owner, 0xFF);
    timer = obj->timer;
    obj->timer = timer - 1;
    if ((s16)timer <= 0)
    {
        v = (s32)(struct Actor *)obj->part->body.child;
        if (v == 0)
            obj->part->body.timer = v;
        sound_stop_song(0x5E);
        obj_release((struct PoolObj *)obj);
    }
}

/* Once the actor's state timer has run out, the actor has arrived: calls on_arrive. */
void arrive_when_timer_done(struct Actor *obj)
{
    if ((s16)obj->timer == 0)
        on_arrive(obj);
}

/* Part step: hands the object to arm_slot_motions, which times its slot motions on the next frame. Returns 1 (step done). */
s32 part_step_arm_slot_motions(struct Actor *obj)
{
    obj->state = arm_slot_motions;
    return 1;
}

/* Once obj's pose has finished its animation (pose flag 8), obj arrives. */
void pose_update_if_visible_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
        on_arrive(obj);
}

/* Switches the actor to the arm_timed_motion_art6_v5 state handler; the state runs on later frames. */
s32 enter_arm_timed_motion_art6_v5(struct Actor *obj)
{
    obj->state = arm_timed_motion_art6_v5;
    return 1;
}

/* Once the pose's animation has finished, the object arrives (on_arrive). */
void pose_update_if_visible_c(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
        on_arrive(obj);
}

/* Switches the actor to the arm_timed_motion_art2_v5 state handler (a 5-frame action 2 motion); returns 1. */
s32 enter_arm_timed_motion_art2_v5(struct Actor *obj)
{
    obj->state = arm_timed_motion_art2_v5;
    return 1;
}

/* State for a visible actor playing action 9: once the pose's animation is over (flags bit 3 set), runs on_arrive. */
void pose_update_if_visible_d(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
        on_arrive(obj);
}

/* Part step: switches the object to arm_timed_motion_art6_v5_b (sprite motion 6 for 5 frames, then begin_wait_act7_b).
 * Returns 1 (step done). */
s32 enter_arm_timed_motion_art6_v5_b(struct Actor *obj)
{
    obj->state = arm_timed_motion_art6_v5_b;
    return 1;
}

/* Calls on_arrive for the actor when its pose has flag 8 set; otherwise does nothing. */
void pose_update_if_visible_e(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        on_arrive(obj);
    }
}

/* Switches the actor to the arm_timed_motion_art2_v5_b state handler; the state runs on later frames. */
s32 enter_arm_timed_motion_art2_v5_b(struct Actor *obj)
{
    obj->state = arm_timed_motion_art2_v5_b;
    return 1;
}

/* Shot arrival (state of the shot spawned by spawn_child_4068_sprite): for the object at index 0,
   plays sound 0xAD, bursts into effect 0xC4B at the shot's position (x, y, h in 1/256 units) and
   releases the shot. Other indexes do nothing. */
void place_effect_and_remove(struct Actor *shot)
{
    if (shot->motionLeft == 0)
    {
        set_slot_value(0xAD, -1);
        effect_spawn_at(0xC4B, shot->posX / 0x100, shot->posY / 0x100, shot->posZ / 0x100, (struct Actor *)shot);
        obj_release((struct PoolObj *)shot);
    }
}

s32 part_step_move_to_owner_base_3000(struct Actor *obj)
{
    // Step handler: switches the part to move_to_owner_base_3000, and once that
    // finishes, resume with reset_index_and_act2 (which then starts the release).
    obj->state = move_to_owner_base_3000;
    obj->handler54 = reset_index_and_act2;
    return 1;
}

/* State for an object whose sprite has just played action 0xA (see spawn_child_4059_b): once the pose
   reports its animation finished (POSE_FLAG_ANIM_DONE), the object arrives and is removed. */
void pose_update_if_visible_f(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
        on_arrive(obj);
}

/* Step: switches the actor to arm_timed_motion_art7_v3, which plays the timed arm motion; returns 1 (step done). */
s32 enter_arm_timed_motion_art7_v3(struct Actor *obj)
{
    obj->state = arm_timed_motion_art7_v3;
    return 1;
}

/* Calls on_arrive for the actor when its pose's current animation has ended. */
void pose_update_if_visible_g(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_END)
        on_arrive(obj);
}

/* Enter step: switches the object to arm_timed_motion_art2_v3, which starts timed motion 2 on the next frame. Returns 1 (step done). */
s32 enter_arm_timed_motion_art2_v3(struct Actor *obj)
{
    obj->state = arm_timed_motion_art2_v3;
    return 1;
}

/* Once the object's index is 0, releases its slot 0xAD, plays action 1, takes it off the object list
   and goes on to finish_if_posed. */
void remove_if_no_index(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        set_slot_value(0xAD, -1);
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj_list_remove((struct SpriteObj *)obj);
        obj->state = finish_if_posed;
    }
}

/* For the object at index 0: stops song 0x6C, sets the pose's turn bit, then calls on_arrive. */
void turn_and_arrive(struct Actor *obj)
{
    struct Sprite *pose;

    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x6C);
        pose = obj->sprite;
        ((struct PoseDirBits *)&pose->mirror)->turn = 1;
        on_arrive(obj);
    }
}

/* Waits for the child object's pose to become active (flag bit 8). Then it
   sets the child to action 1, clears its pose mode, and waits 8 frames before
   moving on to wait_release_child. */
void await_child_pose(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)child, 1, 0, 0);
        ((struct PoseFlagBits *)&obj->child->sprite->flags.byte)->mode = 0;
        obj->timer = 8;
        obj->state = wait_release_child;
    }
}

/* Step: hands the actor over to start_move_to_owner (its next state) and returns 1. */
s32 part_step_start_move_to_owner(struct Actor *obj)
{
    obj->state = start_move_to_owner;
    return 1;
}

/* Sets the arm's wait timer to 8 frames for every mode, then starts a timed motion when the owner's
   slot is -1 (motion 2) or -2 (motion 6), and moves on to set_action_by_mode. */
void arm_wait_by_mode(struct Actor *obj, u32 defaultTimer)
{
    struct Actor *owner = obj->owner;

    switch (obj->ground)
    {
    case 0:
        defaultTimer = 8;
        break;
    case 1:
        defaultTimer = 8;
        break;
    case 2:
        defaultTimer = 8;
        break;
    case 3:
        defaultTimer = 8;
        break;
    }
    obj->timer = defaultTimer;
    if (owner->part->slot == -1)
        motion_timed(obj, 2, 8);
    if (owner->part->slot == -2)
        motion_timed(obj, 6, 8);
    obj->savedState = set_action_by_mode;
}

/* For the object in slot 0: stops song 0x5E, clears the data record's unkB4 and moves on to
 * state_advance_pos_by_vel. Other slots do nothing. */
void clear_record_b4(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        sound_stop_song(0x5E);
        obj->part->body.timer = index;
        obj->state = state_advance_pos_by_vel;
    }
}

/* Once the current animation has ended, the actor has arrived: calls on_arrive. */
void on_arrive_if_posed_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_END)
        on_arrive(obj);
}

/* Sets the actor's timer to 12 frames, starts timed motion 2 over those 12 frames, and moves on to
 * wait_then_spawn_walker. */
void arm_timed_motion_art2_v12(struct Actor *obj)
{
    obj->timer = 12;
    motion_timed(obj, 2, 12);
    obj->savedState = wait_then_spawn_walker;
}

/* Sets the actor's timer to 24 frames, starts timed motion 4 if its owner's slot is -1 or motion 6 if it is -2,
 * then moves the actor on to wait_then_spawn_traveler. */
void arm_slot_motions(struct Actor *obj)
{
    obj->timer = 0x18;
    if (obj->owner->part->slot == -1)
        motion_timed(obj, 4, 0);
    if (obj->owner->part->slot == -2)
        motion_timed(obj, 6, 0);
    obj->savedState = wait_then_spawn_traveler;
}

/* Arms a 5-frame timer and starts timed motion 6 (motion_timed), then moves the actor on to
   begin_wait_act7. */
void arm_timed_motion_art6_v5(struct Actor *obj)
{
    obj->timer = 5;
    motion_timed(obj, 6, 5);
    obj->savedState = begin_wait_act7;
}

/* Arms a 5-frame timer, plays action 2 as a timed motion for those 5 frames, then moves the actor on to begin_wait_act3. */
void arm_timed_motion_art2_v5(struct Actor *obj)
{
    obj->timer = 5;
    motion_timed(obj, 2, 5);
    obj->savedState = begin_wait_act3;
}

/* Variant of arm_timed_motion_art6_v5: arms a 5-frame timer and starts timed motion 6, then moves the
   actor on to begin_wait_act7_b. */
void arm_timed_motion_art6_v5_b(struct Actor *obj)
{
    obj->timer = 5;
    motion_timed(obj, 6, 5);
    obj->savedState = begin_wait_act7_b;
}

/* Variant of arm_timed_motion_art2_v5: arms a 5-frame timer, plays action 2 as a timed motion for those 5 frames,
   then moves the actor on to begin_wait_act3_b. */
void arm_timed_motion_art2_v5_b(struct Actor *obj)
{
    obj->timer = 5;
    motion_timed(obj, 2, 5);
    obj->savedState = begin_wait_act3_b;
}

/* Resume callback set by part_step_move_to_owner_base_3000: resets the index and timer,
   starts sprite action 2, then hands the object to release_then_move. */
void reset_index_and_act2(struct Actor *obj)
{
    obj->motionLeft = 0;
    obj->timer = 0;
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = (void (*)(struct Actor *))release_then_move;
}

/* Starts a move to a point 0x3000 to the side of the owner's base position, with the 0x20 bit set
   in flags79, speed 0x200, then the action 2 and the slot 0x81 setting; the state then waits to begin. */
void move_to_owner_base_3000(struct Actor *obj)
{
    struct Actor *owner;
    u8 *flags;

    owner = obj->owner;
    obj->targetX = owner->baseX + 0x3000;
    obj->targetY = owner->baseY;
    obj->targetZ = owner->baseZ;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    set_slot_value(0x81, -1);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
    obj->state = begin_motion_wait_a;
}

void arm_timed_motion_art7_v3(struct Actor *obj)
{
    /* Starts sprite action 7 as a timed motion lasting 3 frames, then waits in begin_wait_act8. */
    obj->timer = 3;
    motion_timed(obj, 7, 3);
    obj->savedState = begin_wait_act8;
}

void arm_timed_motion_art2_v3(struct Actor *obj)
{
    /* Starts timed motion 2 over 3 frames (the timer is its divisor), then the actor moves on to begin_wait_act3_c. */
    obj->timer = 3;
    motion_timed(obj, 2, 3);
    obj->savedState = begin_wait_act3_c;
}

/* Releases the actor when its pose has flag 8 set; otherwise does nothing. */
void finish_if_posed(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* While the owner is up (not flagged 0x80, height 0) keeps linking it to this object. Counts the timer
 * down; at zero, sends the object and its child into their release actions and hands the child over to
 * finish_child_and_move. */
void wait_release_child(struct Actor *obj)
{
    struct Actor *owner = obj->owner;
    u16 timeLeft;

    if (!(owner->mode & 0x80) && owner->posZ == 0)
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)owner, 0xFF);
    timeLeft = obj->timer;
    obj->timer = timeLeft - 1;
    if ((s16)timeLeft <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        sprite_set_action((struct SpriteObj *)obj->child, 2, 0, 0);
        ((struct PoseFlagBits *)&obj->child->sprite->flags.byte)->mode = 1;
        obj->state = (void (*)(struct Actor *))finish_child_and_move;
    }
}

/* Starts the actor's move to a point beside its owner: the target is the owner's base
   position shifted 0x4800 in X, then the motion and the walk sprite action are started. */
void start_move_to_owner(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    set_slot_value(0x6c, -1);
    obj->targetX = owner->baseX + 0x4800;
    obj->targetY = owner->baseY;
    obj->targetZ = owner->baseZ;
    *(u8 *)&obj->flags |= 0x20;
    obj->motionSpeed = 0x200; /* travel speed */
    obj->motionStart = 0;     /* travel start */
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = begin_motion_wait_b;
}

/* Moves the actor by one frame of its velocity (dx, dy, dh). */
void state_advance_pos_by_vel(struct Actor *obj)
{
    obj->posX += obj->dx;
    obj->posY += obj->dy;
    obj->posZ += obj->dh;
}

/* Plays sprite action 7 with the pose's mode cleared, sets a 45-frame timer and waits in wait_then_act8. */
void begin_wait_act7(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
    obj->timer = 0x2d;
    obj->state = wait_then_act8;
}

/* Starts action 3, clears the pose's mode bits, and sets the timer to 0x2d for wait_then_act4 to
 * count down before it starts action 4. */
void begin_wait_act3(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
    obj->timer = 0x2d;
    obj->state = wait_then_act4;
}

/* Starts the wait animation (sprite action 7) and clears the pose's mode bits. The timer runs for
   0x2D frames, then the state moves on to wait_then_act8_b. */
void begin_wait_act7_b(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
    obj->timer = 0x2d;
    obj->state = wait_then_act8_b;
}

/* Plays sprite action 3 with the pose's mode cleared, sets a 45-frame timer and waits in wait_then_act4_b. */
void begin_wait_act3_b(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
    obj->timer = 0x2d;
    obj->state = wait_then_act4_b;
}

/* Once the move's time left (index) is 0, stops song 0x81, puts obj on the default list, and runs a timed
 * motion of kind 3 for 0x18 frames. Then obj moves on to start_move_to_owner_b. */
void begin_motion_wait_a(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->timer = 0x18;
        motion_timed(obj, 3, 0);
        obj->savedState = start_move_to_owner_b;
    }
}

/* Starts action 8, clears the pose's mode bits, and sets the timer to 0xc for wait_then_act9 to
 * count down before it starts action 9. */
void begin_wait_act8(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
    obj->timer = 0xc;
    obj->state = wait_then_act9;
}

/* Starts the wait animation (sprite action 3) and clears the pose's mode bits. The timer runs for
   12 frames, then the state moves on to wait_then_act5. */
void begin_wait_act3_c(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
    obj->timer = 0xc;
    obj->state = wait_then_act5;
}

/* Once the move's time left (index) is 0, stops song 0x6C, sets the timer to 0x18 and runs a timed
 * motion of kind 3 with 0x20 frames. Then obj moves on to begin_wait_act4. */
void begin_motion_wait_b(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x6C);
        obj->timer = 0x18;
        motion_timed(obj, 3, 0x20);
        obj->savedState = begin_wait_act4;
    }
}

/* Counts the timer down one step per frame; once it has run out, switches the sprite to action 8 and moves to spawn_child_4068_sprite_d. */
void wait_then_act8(struct Actor *obj)
{
    u16 timer = obj->timer;

    obj->timer = timer - 1;
    if ((s16)timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->state = spawn_child_4068_sprite_d;
    }
}

/* Counts the actor's timer down; when it reaches zero, plays sprite action 4 and moves on to spawn_child_4068_sprite_c. */
void wait_then_act4(struct Actor *obj)
{
    u16 timer = obj->timer;

    obj->timer = timer - 1;
    if ((s16)timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = spawn_child_4068_sprite_c;
    }
}

/* Counts the object's timer down each frame; when it has run out, plays sprite action 8 and hands the
   object to spawn_child_4068_sprite_b. */
void wait_then_act8_b(struct Actor *obj)
{
    u16 t = obj->timer;

    obj->timer = t - 1;
    if ((s16)t <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->state = spawn_child_4068_sprite_b;
    }
}

/* Counts the timer down one step per frame; once it has run out, switches the sprite to action 4 and moves to spawn_child_4068_sprite. */
void wait_then_act4_b(struct Actor *obj)
{
    u16 timer = obj->timer;

    obj->timer = timer - 1;
    if ((s16)timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = spawn_child_4068_sprite;
    }
}

/* Starts this actor's move to its owner's base point at speed 0x200, with the flag-0x20 bit of flags79 set,
 * sets the timer to 10 and plays action 4. Clears the pose's mode and slot 0xD5, then hands over to
 * release_then_move. */
void start_move_to_owner_b(struct Actor *obj)
{
    struct Actor *owner;
    u8 *flags;

    owner = obj->owner;
    obj->targetX = owner->baseX;
    obj->targetY = owner->baseY;
    obj->targetZ = obj->baseZ;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->timer = 0xA;
    sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
    set_slot_value(0xD5, -1);
    obj->state = (void (*)(struct Actor *))release_then_move;
}

/* Counts the actor's timer down; when it reaches zero, plays sprite action 9 and moves on to spawn_child_4059_b. */
void wait_then_act9(struct Actor *obj)
{
    u16 timer = obj->timer;

    obj->timer = timer - 1;
    if ((s16)timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        obj->state = (void (*)(struct Actor *))spawn_child_4059_b;
    }
}

/* Counts the timer down; when it reaches zero, plays sprite action 5 and moves on to spawn_child_4059. */
void wait_then_act5(struct Actor *obj)
{
    u16 timeLeft = obj->timer;

    obj->timer = timeLeft - 1;
    if ((s16)timeLeft <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = (void (*)(struct Actor *))spawn_child_4059;
    }
}

/* Plays sprite action 4, clears the pose's mode bits, and waits 30 frames (timer 0x1E) before
   wait_then_act5_b moves the object on to action 5. */
void begin_wait_act4(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
    ((struct PoseFlagBits *)&obj->sprite->flags.byte)->mode = 0;
    obj->state = wait_then_act5_b;
    obj->timer = 0x1E;
}

/* Counts the object's timer down each frame; when it has run out, plays sprite action 5 and hands the
   object to spawn_child_405a. */
void wait_then_act5_b(struct Actor *obj)
{
    u16 t = obj->timer;

    obj->timer = t - 1;
    if ((s16)t <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = (void (*)(struct Actor *))spawn_child_405a;
    }
}
