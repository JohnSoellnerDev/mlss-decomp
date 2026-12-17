#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/flags79_bits.h"
#include "struct/lo3_bits.h"
#include "struct/action_bits.h"
#include "struct/part.h"
#include "struct/actor_part.h"
#include "struct/actor.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/actor_travel.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/sprite.h"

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

struct AffineFlags
{
    u8 unk0 : 3;
    u8 bank : 1;
    u8 unk4 : 4;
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
    part->flags77.bits.unk77_6 = data->sub8.flags77.bits.unk77_6;
    part->flags77.bits.unk77_5 = data->sub8.flags77.bits.unk77_5;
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
        toX = obj->part->sub8.targetX / 0x100;
        toY = obj->part->sub8.targetY / 0x100;
        toH = obj->part->sub8.targetZ / 0x100;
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
        spawned = (struct Actor *)obj_spawn((struct PoolObj *)data, 0x4066, data->sub8.targetX / 0x100, data->sub8.targetY / 0x100, data->sub8.targetZ / 0x100, 0, 1);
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
        cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->sub8.dx * 18, (s16)*step);
        sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->sub8.dy * 18, (s16)*step);
        group = oam_affine_group_of(obj);
        group->pa = cosScaled;
        group->pb = sinScaled;
        group->pc = -sinScaled;
        group->pd = cosScaled;
        if ((s16)*step == 1)
        {
            obj->part->sub8.timer = 0;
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
    spawned = (struct Actor *)obj_spawn((struct PoolObj *)data, 0x4066, data->sub8.targetX / 0x100, data->sub8.targetY / 0x100, data->sub8.targetZ / 0x100, 0, 1);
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
        cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->sub8.dx << 4, (s16)*step);
        sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->part->sub8.dy << 4, (s16)*step);
        group = oam_affine_group_of(obj);
        group->pa = cosScaled;
        group->pb = sinScaled;
        group->pc = -sinScaled;
        group->pd = cosScaled;
        if ((s16)*step <= 1)
        {
            sound_stop_song(0x5E);
            obj->part->sub8.timer = 0;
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
