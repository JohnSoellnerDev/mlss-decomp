/* Actor link candidates and their pose tasks: attaching actors to record slots, arbitrating
 * candidate pairs, and the motion and state-stack steps they run. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/pose_bits.h"
#include "struct/rec.h"
#include "struct/half_bit0.h"
#include "struct/cand_mgr.h"
#include "struct/pose_bits11.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor_flags77_byte.h"
#include "struct/slot_table.h"
#include "struct/flags78_bits.h"
#include "struct/flags79_bits.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_setup.h"
#include "hero/partner_chase.h"
#include "menu/result_screen.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "agb/libagbsyscall.h"

extern struct World *gWorld;

#define POSE_FLIPPED 0x40 // Pose.flags11: drawn mirrored horizontally
#define POSE_FREE    0x20 // Pose.flags12: the record has been released

/* one entry of a record's slot table; an actor attached to it runs its routine */
struct SlotEntry
{
    u8 filler0[0x4];
    void (*routine4)(struct Actor *); /* run by poll_link_routine once the state isn't busy */
    u8 flags8;          /* bits 5, 6: cleared ones set the actor's flags77 bits 6, 5 */
    u8 filler9[0xE - 0x9];
    s16 offE;
    s16 off10;
    u16 unk12;
};


struct CandBits
{
    u8 low : 4;
    u8 high : 4;
};

struct PoseFlags11
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct FlagBits81
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 rest : 5;
};

extern const u16 gActionCodes[];

extern const s16 gOffsetRows[];

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct StatusBits110
{
    u8 low5 : 5;
    u8 high3 : 3;
} __attribute__((packed));

struct LinkBitsCC
{
    u8 low7 : 7;
    u8 bit7 : 1;
} __attribute__((packed));

/* Springs the object toward its record's target on x and h: the distance from the base point / 32
 * is added to the velocity (offX/offZ), which is then damped to 0xF2/0x100 and added to the
 * position. Once velocity and pull are both small (v*v + a*a <= 0x40 on each axis) it snaps to the
 * target and stops. */
void obj_step_velocity(struct Actor *obj)
{
    struct Rec *rec = (struct Rec *)obj->part;
    s32 distX = rec->targetX - obj->baseX;
    s32 distH;
    s32 pullX;
    s32 pullH;

    if (distX < 0)
        distX += 0x1F;
    pullX = distX >> 5;
    distH = rec->targetH - obj->baseZ;
    if (distH < 0)
        distH += 0x1F;
    pullH = distH >> 5;
    *(u16 *)&obj->dx += pullX;
    *(u16 *)&obj->dh += pullH;
    obj->dx = (obj->dx * 0xF2) / 0x100;
    obj->dh = (obj->dh * 0xF2) / 0x100;
    obj->posX += obj->dx;
    obj->posZ += obj->dh;
    if (obj->dx * obj->dx + pullX * pullX <= 0x40 && obj->dh * obj->dh + pullH * pullH <= 0x40)
    {
        obj->posX = ((struct Rec *)obj->part)->targetX;
        obj->posZ = ((struct Rec *)obj->part)->targetH;
        obj->state = NULL;
    }
}

// Attaches an actor to entry `entryIndex` of its record's slot table. It takes the owner and the
// entry's offsets and link flags, and, when it is the record's head (or a flagged part), links the
// flagged parts and every piece of the record's ring to that entry. It then starts the link routine.
void obj_attach(struct Actor *obj, struct Actor *owner, u32 entryIndex)
{
    struct SlotEntry *slot;
    struct Rec *rec;
    s32 unset;
    u8 held;

    if ((obj->mode & 6) != 4)
        return;
    *((u8 *)&gWorld->flags2BF.byte) |= 1; /* gWorld->unk2BF */
    obj->owner = owner;
    ((struct ObjFlags77 *)obj)->bit3 = 0;
    ((struct ObjFlags77 *)obj)->bit4 = 0;
    slot = &((struct Rec *)obj->part)->table->unkC[entryIndex];
    /* entry flag bits 5 and 6 that are clear */
    unset = (slot->flags8 & 0x60) ^ 0x60;
    obj->flags77.bits.unk77_6 = (unset >> 5) & 1;
    obj->flags77.bits.unk77_5 = (unset >> 6) & 1;
    obj->anim = (const u8 *)(struct Actor *)slot;
    rec = (struct Rec *)obj->part;
    if (rec != NULL && ((struct Actor *)((u8 *)rec + 8) == obj || (obj->flags & 8)))
    {
        struct Actor *part = rec->field38;
        struct Rec *first = rec->ringNext;
        struct Rec *cur;
        struct Rec *next;

        for (; part != NULL; part = part->child)
        {
            if (part->flags & 8)
                part->anim = (const u8 *)(struct Actor *)slot;
        }
        cur = first;
        if (cur != NULL && cur != rec)
        {
            do
            {
                *(struct SlotEntry **)((u8 *)cur + 0x74) = slot;
                part = cur->field38;
                next = cur->ringNext;
                for (; part != NULL; part = part->child)
                {
                    if (part->flags & 8)
                        part->anim = (const u8 *)(struct Actor *)slot;
                }
                cur = next;
            } while (cur != rec);
        }
    }
    ((struct StatusBits110 *)&((struct Rec *)obj->part)->status110)->low5 = entryIndex;
    obj->handler68 = (void (*))on_arrive;
    obj->handler54 = set_targets_from_record;
    obj->param9C = slot->offE;
    obj->paramA0 = slot->off10;
    /* low 15 bits, sign-extended */
    obj->paramA4 = ((s32)(slot->unk12 << 17)) >> 17;
    held = obj->cc & 0x80;
    if (held != 0)
    {
        ((struct LinkBitsCC *)&obj->cc)->bit7 = 0;
    }
    else
    {
        obj->unkC8 = held;
        ((struct LinkBitsCC *)&obj->cc)->low7 = 0;
        obj->scale = held;
    }
    copy_obj_mode_to_world((struct Owner *)obj);
    run_sequence_of_obj((struct SpriteObj *)obj);
    obj->state = poll_link_routine;
}

/*
 * Attaches an actor in mode 4 (bits 1-2 of mode) to entry `index` of its
 * record's slot table, under `owner`: takes the entry's flags and offsets,
 * records the index in the record's status, sets the arrive / retarget
 * callbacks, starts the actor's sequence and then waits to run the entry's
 * routine (poll_link_routine).
 */
void obj_attach_entry(struct Actor *obj, struct Actor *owner, s32 index)
{
    struct SlotEntry *ent;
    s32 cleared;
    u8 heldCC;

    if ((obj->mode & 6) != 4)
        return;
    *((u8 *)&gWorld->flags2BF.byte) |= 1; /* gWorld->unk2BF */
    obj->owner = owner;
    ((struct ObjFlags77 *)obj)->bit3 = 0;
    ((struct ObjFlags77 *)obj)->bit4 = 0;
    ent = &((struct Rec *)obj->part)->table->unkC[index];
    /* entry flag bits 5 and 6 that are clear */
    cleared = (ent->flags8 & 0x60) ^ 0x60;
    obj->flags77.bits.unk77_6 = (cleared >> 5) & 1;
    obj->flags77.bits.unk77_5 = (cleared >> 6) & 1;
    obj->anim = (const u8 *)(struct Actor *)ent;
    ((struct StatusBits110 *)&((struct Rec *)obj->part)->status110)->low5 = index;
    obj->handler68 = (void (*)(struct Actor *))(struct Actor *)on_arrive;
    obj->handler54 = set_targets_from_record;
    obj->param9C = ent->offE;
    obj->paramA0 = ent->off10;
    /* low 15 bits, sign-extended */
    obj->paramA4 = ((s32)(ent->unk12 << 17)) >> 17;
    heldCC = obj->cc & 0x80;
    if (heldCC != 0)
    {
        ((struct LinkBitsCC *)&obj->cc)->bit7 = 0;
    }
    else
    {
        obj->unkC8 = heldCC;
        ((struct LinkBitsCC *)&obj->cc)->low7 = 0;
        obj->scale = heldCC;
    }
    run_sequence_of_obj((struct SpriteObj *)obj);
    obj->state = poll_link_routine;
}


/* Sets the step (stepX/Y/Z) to the direction (dx, dy, dh) scaled to length 0x200. */
static inline void set_step_toward(s16 *stepX, s16 *stepY, s16 *stepZ, s32 dx, s32 dy, s32 dh)
{
    s32 speed = 0x200;
    s32 len;

    dx /= 4;
    dy /= 4;
    dh /= 4;
    if (dx == 0 && dy == 0 && dh == 0)
    {
        *stepX = 0;
        *stepY = 0;
        *stepZ = 0;
    }
    else
    {
        /* gMathRoutines starts with the integer square root */
        len = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy + dh * dh);
        *stepX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed * dx, len);
        *stepY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed * dy, len);
        *stepZ = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed * dh, len);
    }
}

/* Sets the actor's step (offX/offY/offZ) to length 0x200 toward its record's target. Without a step
   it stops walking and returns to savedState; otherwise it picks the walk animation for slots -1 and
   -2, faces the step's direction and continues in obj_arrive_check. */
void obj_track_target(struct Actor *obj)
{
    struct Rec *rec = (struct Rec *)obj->part;
    s32 none = -1;

    set_step_toward(&obj->dx, &obj->dy, &obj->dh, rec->targetX - obj->baseX,
                    rec->targetY - obj->baseY, rec->targetH - obj->baseZ);
    if (obj->dx == 0 && *(s32 *)&obj->dy == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, none, none, 0);
        ((struct PoseBits11 *)&obj->sprite->mirror)->bit6 = 0;
        obj->handler58 = 0;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
    else
    {
        if (((struct Rec *)obj->part)->slot == -1
            && (obj->sprite->key16 | ((((u32)obj->sprite->b1E << 28) >> 16) + 0x1000)) != 0x2002)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2002, 0);
        if (((struct Rec *)obj->part)->slot == -2
            && (obj->sprite->key16 | ((((u32)obj->sprite->b1E << 28) >> 16) + 0x1000)) != 0x204F)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x204F, 0);
        /* walking left: draw the pose mirrored */
        if (obj->dx < 0)
            ((struct PoseBits11 *)&obj->sprite->mirror)->bit6 = 1;
        obj->state = obj_arrive_check;
    }
}

/* State run while an actor walks to its record's target (obj_track_target sets the step
   offX/offY/offZ): places it one step from its base, and once that step gets it no closer to the
   target (squared distances in 1/16 units, so they don't overflow) snaps it onto the target,
   stops its walk action, unflips its pose and returns to the state it had saved. */
void obj_arrive_check(struct Actor *obj)
{
    struct Rec *rec;
    s32 nextX;
    s32 nextY;
    s32 nextH;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    s32 nextDx;
    s32 nextDy;
    s32 nextDh;
    s32 baseDx;
    s32 baseDy;
    s32 baseDh;
    s32 nextDist2;
    s32 baseDist2;

    nextX = obj->baseX + obj->dx;
    obj->posX = nextX;
    nextY = obj->baseY + obj->dy;
    obj->posY = nextY;
    nextH = obj->baseZ + obj->dh;
    obj->posZ = nextH;
    rec = (struct Rec *)obj->part;
    targetX = rec->targetX;
    nextDx = (nextX - targetX) / 16;
    targetY = rec->targetY;
    nextDy = (nextY - targetY) / 16;
    targetH = rec->targetH;
    nextDh = (nextH - targetH) / 16;
    baseDx = (obj->baseX - targetX) / 16;
    baseDy = (obj->baseY - targetY) / 16;
    baseDh = (obj->baseZ - targetH) / 16;
    nextDist2 = nextDx * nextDx + nextDy * nextDy + nextDh * nextDh;
    baseDist2 = baseDx * baseDx + baseDy * baseDy + baseDh * baseDh;
    if (nextDist2 >= baseDist2)
    {
        obj->posX = targetX;
        obj->posY = rec->targetY;
        obj->posZ = rec->targetH;
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        /* bit 6: flipped horizontally (obj_track_target sets it when walking left) */
        ((struct PoseBits11 *)&obj->sprite->mirror)->bit6 = 0;
        obj->handler58 = 0;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* Stops an actor that is attached to an owner record. Does nothing while the actor is in mode 2
   or 6, when it has no owner, or when the owner is busy (status bit 1). Otherwise switches the actor
   to its no-op state, queues obj_stop_step on the owner, sets the owner's status bit 0, releases the
   object and returns 1. */
s32 obj_stop(struct Actor *obj)
{
    s32 mode = obj->mode & 6;
    struct Rec *owner;
    u8 busy;

    if (mode == 6)
        return 0;
    if (mode == 2)
        return 0;
    owner = (struct Rec *)obj->part;
    if (owner == NULL)
        return 0;
    busy = owner->status111 & 2;
    if (busy != 0)
        return 0;
    obj->state = noop_state_08087c7c;
    obj->motionLeft = busy;
    task_create_list_4c(obj_stop_step, owner);
    {
        s32 status = owner->status111;

        owner->status111 = status | 1;
    }
    release_object((struct SpriteEntry *)obj->part);
    return 1;
}

/* Starts a hero's placement and nudges its partner. The pair is (first, second) = the slot -2 hero
   and the slot -1 hero (data->slot); the partner is gWorld->slotTab[slot + 8] (the hero pointers at
   +0x70/+0x74, each one's actor at +8), or NULL while gWorld->unk84 is 0. If the partner is in
   mode 2 it walks to its target (obj_track_target) when unk48 <= 0, else starts its placement when
   gWorld->flags0C bit 6 is set. Then clears that bit and moves on to obj_place_start. */
void obj_slot_update(struct Actor *obj)
{
    s16 *slot = &((struct Rec *)obj->part)->slot;
    struct Rec *first;
    struct Rec *second;

    if (*slot == -1)
    {
        second = (struct Rec *)obj->part;
        if ((s32)((struct Rec *)gWorld->fig[1]) != 0)
            first = (struct Rec *)gWorld->slots[*slot + 8];
        else
            first = NULL;
    }
    else
    {
        first = (struct Rec *)obj->part;
        if ((s32)((struct Rec *)gWorld->fig[1]) != 0)
            second = (struct Rec *)gWorld->slots[*slot + 8];
        else
            second = NULL;
    }
    // The partner is whichever of the two this actor isn't.
    if ((struct Rec *)obj->part == second)
    {
        if ((first->flags7E & 6) == 2)
        {
            if (first->unk48 <= 0)
                obj_track_target((struct Actor *)((u8 *)first + 8));
            else if (gWorld->flagsC.byte & 0x40)
                ((struct Actor *)((u8 *)first + 8))->state = start_placement;
        }
    }
    else
    {
        if ((second->flags7E & 6) == 2)
        {
            if (second->unk48 <= 0)
                obj_track_target((struct Actor *)((u8 *)second + 8));
            else if (gWorld->flagsC.byte & 0x40)
                ((struct Actor *)((u8 *)second + 8))->state = start_placement;
        }
    }
    gWorld->flagsC.bits.bit6 = 0;
    obj->state = obj_place_start;
}

/*
 * Spawns a follower for obj from the gOffsetRows row at halfword `row`: the row's first 6 values go to
 * unk44-unk49, and after them come x/y/z offsets per animation frame. The follower stays at obj's
 * current position plus the offset for obj's frame (mirrored with obj's flip) while obj keeps playing
 * the same animation (effect_follow). It is placed right away, and obj takes its field58-field64.
 */
struct Actor *effect_from_table_obj(struct Actor *obj, u32 row)
{
    struct Actor *follower;
    void (*follow)(struct Actor *);
    const u16 *header;
    struct Sprite *followerPose;

    follower = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, 0, 1);
    header = &((const u16 *)gOffsetRows)[row];
    ((struct HalfBit6 *)&follower->mode)->bit6 = 1;
    follower->unk44 = header[0];
    follower->unk45 = header[1];
    follower->unk46 = header[2];
    follower->unk47 = header[3];
    follower->unk48 = header[4];
    follower->unk49 = header[5];
    follower->owner = obj->owner;
    follower->targetX = obj->posX;
    follower->targetY = obj->posY;
    follower->targetZ = obj->posZ;
    follower->motionSpeed = obj->sprite->anim; /* the animation it follows */
    follower->child = obj;
    follower->motionStart = row;
    followerPose = follower->sprite;
    {
        register u32 flags asm("r0") = obj->sprite->mirror;
        ((struct PoseBits11 *)&followerPose->mirror)->bit6 = (flags << 25) >> 31;
    }
    ((struct HalfBit0 *)&follower->flags)->bit0 = 1;
    follower->anim = obj->anim;
    follow = effect_follow;
    follower->state = follow;
    obj_list_push_default((struct SpriteObj *)follower);
    follow(follower);
    follower->baseX = follower->posX;
    follower->baseY = follower->posY;
    follower->baseZ = follower->posZ;
    obj->handler58 = follower->handler58;
    obj->handler5C = follower->handler5C;
    obj->handler60 = follower->handler60;
    obj->handler64 = follower->handler64;
    return follower;
}

/* State of a follower made by effect_from_table_obj: released once the object it follows
 * (child) is gone, plays another animation, or no other live object is left in
 * gWorld->list78. Otherwise placed at its anchor (targetX/Y/H) plus the gOffsetRows offset for
 * the followed pose's current frame (pose->unk23), mirrored in x when that pose is flipped. */
void effect_follow(struct Actor *obj)
{
    struct Sprite *pose;
    struct Rec *cur;
    const s16 *offset;
    s32 anchorX;
    s32 x;
    s32 frameOff;
    const u8 *row;

    pose = obj->child->sprite;
    if (pose == NULL || pose->anim != obj->motionSpeed || (pose->flags.byte & POSE_FREE) != 0)
    {
        obj_release((struct PoolObj *)obj);
        return;
    }
    cur = (struct Rec *)gWorld->layers;
    for (;;)
    {
        if (cur == NULL)
        {
            obj_release((struct PoolObj *)obj);
            return;
        }
        if (cur != (struct Rec *)obj && cur->state != NULL)
            break;
        cur = cur->ringNext;
    }
    /* the row starts with a 6-halfword header, then (x, y, z) per frame */
    row = (const u8 *)gOffsetRows + (obj->motionStart << 1);
    frameOff = pose->frame * 6 + 12;
    offset = (const s16 *)(row + frameOff);
    anchorX = obj->targetX;
    if ((pose->mirror & POSE_FLIPPED) != 0)
        x = anchorX - (offset[0] << 8);
    else
        x = anchorX + (offset[0] << 8);
    obj->posX = x;
    obj->posY = obj->targetY + (offset[1] << 8);
    obj->posZ = obj->targetZ + (offset[2] << 8);
}

/* Starts a hero's hop to its placement target (data->targetX/Y) in three jumps: plays action
   gActionCodes[5] (the next code for the slot -2 hero), aims the first jump a third of the way from
   base to target at speed 0x700 and 24 px above baseH, and leaves the other two to obj_place_step. */
void obj_place_start(struct Actor *obj)
{
    s32 action = gActionCodes[5];
    s32 x;
    s32 y;

    if (((struct Rec *)obj->part)->slot == -2)
        action += 1;
    sprite_set_action((struct SpriteObj *)obj, 0, action, 0);
    ((struct PoseBits *)&obj->sprite->flags.byte)->mode = 0;
    obj->paramA8 = 3;
    x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((((struct Rec *)obj->part)->targetX + obj->baseX * 2) / 0x100, 3);
    y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((((struct Rec *)obj->part)->targetY + obj->baseY * 2) / 0x100, 3);
    place_targets(obj, x, y, 0, 0x100);
    set_step_and_offsets(obj, 0x700, (obj->baseZ / 0x100) + 0x18);
    obj->paramA8--;
    obj->state = obj_place_step;
}

/* One frame of the placement hops started by obj_place_start: when a jump lands and jumps are left,
   aims the next one 1/n of the way from base to data->targetX/Y (n = jumps left) at speed 0x700 and
   20 px above baseH; after the last one, waits 20 frames in timed_wait_step. */
void obj_place_step(struct Actor *obj)
{
    s32 jumpsLeft;
    s32 *count;
    s32 x;
    s32 y;

    if (step_motion(obj) == 0)
    {
        count = &obj->paramA8;
        jumpsLeft = *count;
        if (jumpsLeft != 0)
        {
            x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((((struct Rec *)obj->part)->targetX + obj->baseX * (jumpsLeft - 1)) / 0x100, jumpsLeft);
            y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((((struct Rec *)obj->part)->targetY + obj->baseY * (jumpsLeft - 1)) / 0x100, jumpsLeft);
            place_targets(obj, x, y, 0, 0x100);
            set_step_and_offsets(obj, 0x700, (obj->baseZ / 0x100) + 0x14);
            *count = *count - 1;
        }
        else
        {
            *count = 0x14;
            obj->state = timed_wait_step;
        }
    }
}

/* State after the placement hops: once the pose's animation ends, sends the hero (speed 0x400) to its
   record's target point, plays its stand action (0x2002 for the slot -1 hero, else 0x204F) mirrored
   (PoseFlags11.bit6 is POSE_FLIPPED), and runs the move through enter_finish_rebuild with no state
   to return to. */
void obj_finish_placement(struct Actor *obj)
{
    struct Rec *hero;
    s32 action;

    if ((obj->sprite->flags.byte & 8) != 0)
    {
        hero = (struct Rec *)obj->part;
        place_targets(obj, hero->targetX / 0x100, hero->targetY / 0x100, hero->targetH / 0x100, 0x100);
        set_motion_start(obj, 0x400);
        action = (hero->slot == -1) ? 0x2002 : 0x204F;
        sprite_set_action((struct SpriteObj *)obj, 0, action, 0);
        ((struct PoseFlags11 *)&obj->sprite->mirror)->bit6 = 1;
        ((struct PoseBits *)&obj->sprite->flags.byte)->mode = 0;
        obj->state = NULL;
        enter_finish_rebuild(obj);
    }
}

/* inlined copy of query_contact (defined further down) */
static inline s32 query_contact_inline(struct Actor *obj, struct Actor *other, s32 kind)
{
    struct CandMgr *mgr;

    if (kind != 3)
        return 1;
    if ((obj->mode & 6) == 4 && obj->anim != NULL && (((u8 *)obj->anim)[9] & 0x80) == 0)
        return 1;
    set_slot_value(0x2A, -1);
    if (((struct Rec *)other->part)->slot == -1)
    {
        mgr = (struct CandMgr *)gWorld;
        ((struct CandBits *)&mgr->status08)->low = 1;
    }
    if (((struct Rec *)other->part)->slot == -2)
    {
        mgr = (struct CandMgr *)gWorld;
        ((struct CandBits *)&mgr->status08)->low = 4;
    }
    return 0;
}

/* Contact handler: when a partner touches the object with contact kind 3, records the contact
   (query_contact), resolves the partner's action (0x04021010 for slot -1, 0x04021011 otherwise)
   and, if the object is its record's main actor or one of the parts chained from it, links it to
   the partner (actor_init_linked), or makes it wait for its pose while gWorld->unk2F9 is 1.
   Returns query_contact's or the action's result when they handle it, -1 once linked, else 0. */
u32 lookup_part(struct Actor *obj, struct Actor *partner, u32 kind)
{
    struct Rec *rec;
    struct Actor *part;
    s32 result;
    u8 isPart;

    result = query_contact_inline(obj, partner, kind);
    if (result != 0)
        return result;
    result = resolve_contact_action((struct PartnerObj *)partner, (struct PartnerObj *)obj, 0, 0, (((struct Rec *)partner->part)->slot == -1) ? 0x04021010 : 0x04021011);
    if (result > 0)
        return result;
    rec = (struct Rec *)obj->part;
    if (rec == NULL)
        return 0;
    isPart = 0;
    /* not the record's main actor (embedded at +8): look for it in the part chain */
    if ((void *)obj != (u8 *)rec + 8)
    {
        part = rec->field38;
        if (part != NULL)
        {
            if (obj == part)
                goto link;
            do
            {
                part = part->child;
                if (part == NULL)
                    goto check;
            } while (obj != part);
            isPart = 1;
        }
    check:
        if (!isPart)
            return 0;
    }
link:
    obj->motionLeft = 0;
    if (gWorld->stateByte == 1)
    {
        obj->state = wait_pose_flag;
        return 0;
    }
    obj->owner = partner;
    actor_init_linked(obj);
    return -1;
}

/* Contact check that only counts hits from the front: returns 1 when `partner` isn't its record's main
   actor, -1 when `obj` lies outside the half-turn in front of the partner's facing angle (partner->unkA0,
   degrees in 8.8; flipped by half a turn when the partner's pose is mirrored), and otherwise records the
   contact (slot value 0x7D, gWorld's status nibble 1 for slot -1, 4 for slot -2) and returns 0. */
u32 lookup_slot(struct Actor *obj, struct Actor *partner)
{
    s32 partnerX;
    s32 partnerH;
    s32 objX;
    s32 objH;
    s32 angle;
    s32 facing;
    s32 wrapped;
    struct CandMgr *mgr;

    if (partner != ((struct Rec *)partner->part)->field38)
        return 1;
    partnerX = partner->posX / 0x100;
    partnerH = (-partner->posZ) / 0x100;
    objX = obj->posX / 0x100;
    objH = (-obj->posZ) / 0x100;
    angle = (u16)arc_tan2((s16)(objX - partnerX), (s16)(objH - partnerH));
    /* degrees (8.8) to a 16-bit binary angle */
    wrapped = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((-partner->paramA0) << 8, 360);
    facing = wrapped & 0xFFFF;
    if ((((struct Rec *)partner->part)->pose10->mirror & 0x40) != 0)
        angle = (angle + 0x8000) & 0xFFFF;
    if (angle < facing)
        angle += 0xFFFF;
    if (angle - facing > 0x8000)
        return -1;
    set_slot_value(0x7D, -1);
    if (((struct Rec *)partner->part)->slot == -1)
    {
        mgr = (struct CandMgr *)gWorld;
        ((struct CandBits *)&mgr->status08)->low = 1;
    }
    if (((struct Rec *)partner->part)->slot == -2)
    {
        mgr = (struct CandMgr *)gWorld;
        ((struct CandBits *)&mgr->status08)->low = 4;
    }
    return 0;
}

/* Returns the pose with the lowest order (unkE) among the actor's visible children and
   those of every record in its ring; the actor's own pose is the starting candidate. */
struct Sprite *find_lowest_order_pose(struct Actor *obj)
{
    struct Sprite *lowest = obj->sprite;
    struct Actor *child;
    struct Rec *head;
    struct Rec *rec;
    struct Rec *next;

    for (child = obj->child; child != NULL; child = child->child)
    {
        if ((child->flags & 8) && child->sprite->unkE < lowest->unkE)
            lowest = child->sprite;
    }
    head = (struct Rec *)obj->part;
    rec = head->ringNext;
    if (rec != NULL)
    {
        while (rec != head)
        {
            if (rec->pose10->unkE < lowest->unkE)
                lowest = rec->pose10;
            child = rec->field38;
            next = rec->ringNext;
            for (; child != NULL; child = child->child)
            {
                if ((child->flags & 8) && child->sprite->unkE < lowest->unkE)
                    lowest = child->sprite;
            }
            rec = next;
        }
    }
    return lowest;
}

/* Settles the two link candidates in the candidate manager (candA, candB). A candidate still waiting for a
   pose (mode bits 1-2 == 2) takes its pose order from the owner's; when both wait, the one with the lower
   score is moved one step ahead in the order. Unless a waiting candidate is still busy, both are cleared
   and the owner drops its routine. */
void arbitrate_candidates(struct Actor *owner)
{
    struct CandMgr *mgr;
    struct Sprite *ownerPose;
    struct Actor *actorA;
    struct Actor *actorB;
    struct Rec *candA;
    struct Rec *candB;
    s32 scoreA;
    s32 scoreB;
    u32 zero;

    ownerPose = owner->sprite;
    mgr = (struct CandMgr *)gWorld;
    candA = mgr->candA;
    actorA = (struct Actor *)((u8 *)candA + 8);
    candB = mgr->candB;
    actorB = (struct Actor *)((u8 *)candB + 8);
    if ((actorA->mode & 6) == 2)
        actorA->sprite->unkE = ownerPose->unkE - 2;
    if ((actorB->mode & 6) == 2)
        actorB->sprite->unkE = ownerPose->unkE - 2;
    if ((actorA->mode & 6) == 2)
    {
        if ((actorB->mode & 6) == 2)
        {
            scoreA = (s8)candA->unk7C + (s8)candA->unk7D;
            scoreB = (s8)candB->unk7C + (s8)candB->unk7D;
            if (scoreA < scoreB)
                actorB->sprite->unkE++;
            else if (scoreB < scoreA)
                actorA->sprite->unkE++;
            else if (actorA->posY < actorB->posY)
                actorA->sprite->unkE++;
            else
                actorB->sprite->unkE++;
        }
        if ((actorA->mode & 6) == 2 && actorA->state != NULL)
            return;
    }
    if ((actorB->mode & 6) == 2 && actorB->state != NULL)
        return;
    *((u8 *)actorA + 0x74) = zero = 0;
    *((u8 *)actorA + 0x75) = zero;
    *((u8 *)actorB + 0x74) = zero;
    *((u8 *)actorB + 0x75) = zero;
    ((struct FlagBits81 *)&actorA->flags)->bit2 = 0;
    ((struct FlagBits81 *)&actorB->flags)->bit2 = 0;
    owner->node = NULL;
}

/* Ends the candidate pair (gWorld->candA and candB) that obj was waiting on: nothing changes while either
   record is still locked (mode 2) with an active actor; otherwise both records' counters and their mark bit
   (flags81 bit 2) are cleared and obj's routine is dropped. */
void clear_candidate_pair(struct Actor *obj)
{
    struct CandMgr *mgr = (struct CandMgr *)gWorld;
    struct Rec *recA = mgr->candA;
    struct Actor *actorA = (struct Actor *)((u8 *)recA + 8);
    struct Rec *recB = mgr->candB;
    struct Actor *actorB = (struct Actor *)((u8 *)recB + 8);

    if ((recA->flags7E & 6) == 2 && actorA->state != NULL)
        return;
    if ((recB->flags7E & 6) == 2 && actorB->state != NULL)
        return;
    recA->unk7C = 0;
    recA->unk7D = 0;
    recB->unk7C = 0;
    recB->unk7D = 0;
    ((struct FlagBits81 *)&recA->flags81)->bit2 = 0;
    ((struct FlagBits81 *)&recB->flags81)->bit2 = 0;
    obj->node = NULL;
}

/* Queues the pose task for obj. idle bit 1 is set when the actor's record ring is empty, bit 2 when none of its
   children is active (flags 8). When both are idle there is nothing to wait for and the candidate pair is
   cleared; otherwise the lowest-order pose among the children and the ring is queued for marking. */
void schedule_pose_task(struct Actor *obj)
{
    struct Rec *ringHead;
    struct Actor *child;
    s32 idle;

    if (obj == NULL)
        return;
    idle = 0;
    ringHead = (struct Rec *)obj->part;
    if (ringHead->ringNext == NULL)
        idle = 1;
    else if (ringHead->ringNext == ringHead)
        idle = 1;
    child = obj->child;
    for (;;)
    {
        if (child == NULL)
        {
            idle |= 2;
            break;
        }
        if (child->flags & 8)
            break;
        child = child->child;
    }
    if (idle == 3)
        task_create_list_4c(clear_candidate_pair, obj);
    else
        task_create_list_4c(mark_candidate_pair, find_lowest_order_pose(obj));
}

/* A state step that clears the actor's state (state, 0x4C), so nothing runs next frame; returns 1. */
s32 state_clear_08087958(struct Actor *obj)
{
    obj->state = NULL;
    return 1;
}

/* Looks up the slot linking actor a to b. Returns a found slot, or else the contact action's result
   when positive. Otherwise, if a is the record's head or one of its children, puts a back to
   wait_pose_flag. Returns 0 in every other case. */
u32 lookup_link_slot(struct Actor *a, struct Actor *b)
{
    struct Rec *rec;
    struct Actor *cur;
    s32 result;
    u8 found;

    result = lookup_slot(a, b);
    if (result != 0)
        return result;
    result = resolve_contact_action((struct PartnerObj *)b, (struct PartnerObj *)a, 0, 0, (((struct Rec *)b->part)->slot == -1) ? 0x8032012 : 0x8032013);
    if (result > 0)
        return result;
    rec = (struct Rec *)a->part;
    if (rec != NULL)
    {
        found = 0;
        if ((void *)a != (u8 *)rec + 8)
        {
            cur = rec->field38;
            if (cur != NULL)
            {
                if (a == cur)
                    goto set;
                do
                {
                    cur = cur->child;
                    if (cur == NULL)
                        goto check;
                } while (a != cur);
                found = 1;
            }
        check:
            if (!found)
                return 0;
        }
    set:
        a->motionLeft = 0;
        a->state = wait_pose_flag;
    }
    return 0;
}

// Contact check for other hitting obj. Only kind 3 counts: returns 1 (no contact) when obj is
// already linked to a live partner. Otherwise it plays the contact sound and marks the world's
// candidate status with the touched slot (-1 sets 1, -2 sets 4) and returns 0 (contact).
u32 query_contact(struct Actor *obj, struct Actor *other, u32 kind)
{
    struct CandMgr *cands;

    if (kind != 3)
        return 1;
    if ((obj->mode & 6) == 4 && obj->anim != NULL && (((u8 *)obj->anim)[9] & 0x80) == 0)
        return 1;
    set_slot_value(0x2A, -1);
    if (((struct Rec *)other->part)->slot == -1)
    {
        cands = (struct CandMgr *)gWorld;
        ((struct CandBits *)&cands->status08)->low = 1;
    }
    if (((struct Rec *)other->part)->slot == -2)
    {
        cands = (struct CandMgr *)gWorld;
        ((struct CandBits *)&cands->status08)->low = 4;
    }
    return 0;
}

/* Starts the placement jump of an actor that has come on to the field: it is placed 0x40 columns
   left of its base position and jumps with step 0x700, landing at its base height plus 0x18.
   It plays the action gActionCodes[0] + ~slot, sets bit 0x10 of the pose's flags12 and hands
   over to finish_step_and_place. */
void start_placement(struct Actor *obj)
{
    s32 flags;

    place_targets(obj, (obj->baseX / 0x100) - 0x40, obj->baseY / 0x100, 0, 0x100);
    set_step_and_offsets(obj, 0x700, (obj->baseZ / 0x100) + 0x18);
    sprite_set_action((struct SpriteObj *)obj, 0, gActionCodes[0] + ~((struct Rec *)obj->part)->slot, 0);
    flags = obj->sprite->flags.byte;
    obj->sprite->flags.byte = flags | 0x10;
    obj->state = finish_step_and_place;
}

/*
 * Per-frame state that waits out a placement. With the record's timer at 0 it marks the record
 * done (status111 bit 0), queues its release and goes idle. Otherwise it counts waitCount down
 * one frame at a time; when that runs out it resets the sprite to action 0 (arg -1), clears the
 * pose's mode and drops the state.
 */
void timed_wait_step(struct Actor *obj)
{
    s32 timer = ((struct Rec *)obj->part)->timer;
    void (*nextState)(struct Actor *);

    if (timer == 0)
    {
        s32 status = ((struct Rec *)obj->part)->status111;

        ((struct Rec *)obj->part)->status111 = status | 1;
        task_create_list_4c(task_release_obj, obj);
        obj->paramA8 = timer;
        nextState = noop_state_080883dc;
    }
    else
    {
        if (obj->paramA8 > 0)
        {
            obj->paramA8--;
            return;
        }
        sprite_set_action((struct SpriteObj *)obj, 0, -1, 0);
        ((struct PoseBits *)&obj->sprite->flags.byte)->mode = 0;
        nextState = NULL;
    }
    obj->state = nextState;
}

/* Puts the actor on its own base position (no movement), sets its height step and motion
 * offsets, clears its state and starts action 5. */
void place_and_start_action5(struct Actor *obj, u32 heightStep, u32 offsets)
{
    place_targets(obj, obj->baseX / 0x100, obj->baseY / 0x100, 0, 0x100);
    set_step_and_offsets(obj, offsets, heightStep);
    obj->state = NULL;
    start_action_5(obj);
}

/* Starts the pair setup for the chosen candidate: the second variant when flags0C bit 7 (pending joint move) is set. */
void candidate_dispatch(void)
{
    struct CandMgr *cands = (struct CandMgr *)gWorld;

    if (cands->flags0C & 0x80)
        pair_begin_setup_b((struct Actor *)((u8 *)cands->cand7C + 8));
    else
        pair_begin_setup((struct Actor *)((u8 *)cands->cand7C + 8));
}

/* Releases the actor's object and task-list entry, then clears its data pointer if its counter is 5 or less. */
void release_object_data(struct ActorPart *obj)
{
    if (obj != NULL)
    {
        release_object((struct SpriteEntry *)obj);
        task_list_remove((struct RingNode *)obj);
        if (obj->counter <= 5)
            obj->info = NULL;
    }
}

/* Plays sprite action `action`, then sets the pose's blend amount from the
 * duration (duration << 4 over the actor's timer, clamped to 1..0x7F) in timed
 * mode; with duration 0 the pose is set to untimed mode. Then waits in
 * timed_motion_done. */
void motion_timed(struct Actor *obj, s32 action, s32 duration)
{
    struct Sprite *pose;

    sprite_set_action((struct SpriteObj *)obj, action, 0, 0);
    pose = obj->sprite;
    if (duration != 0)
    {
        duration = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(duration << 4, (s16)obj->timer);
        if (duration <= 0)
            duration = 1;
        if (duration > 0x7E)
            duration = 0x7F;
        pose->animSpeed = duration;
        ((struct PoseBits *)&pose->flags.byte)->mode = 1;
    }
    else
    {
        ((struct PoseBits *)&pose->flags.byte)->mode = 0;
    }
    obj->state = timed_motion_done;
}

/* Queued by obj_stop on the owner: clears the pose's unkBA and hands the actor's routine over to place_part_sprite. */
void obj_stop_step(struct Actor *obj)
{
    obj->sprite->unkBA = 0;
    obj->node = (struct SpriteNode *)place_part_sprite;
}

/* Empty state: the object does nothing each frame until another state replaces it. */
void noop_state_08087c7c(struct Actor *obj)
{
}
/* Stops every actor in the record ring that obj belongs to: each other record, then obj's own record.
   A record whose status111 bit 1 is set is stopped later through stop_unless_flagged (queued as a task);
   the rest are stopped right away. Returns 1. */
s32 process_record_ring(struct Actor *obj)
{
    register struct Rec *next asm("r1");
    struct Rec *head = (struct Rec *)obj->part;
    struct Rec *cur;
    if ((next = head->ringNext) != NULL)
    {
        do {
            cur = next;
            if (cur->status111 & 2)
                task_create_list_4c(stop_unless_flagged, cur);
            else
                obj_stop((struct Actor *)((u8 *)cur + 8));
        } while ((next = cur->ringNext) != head);
    }
    if (head->status111 & 2)
        task_create_list_4c(stop_unless_flagged, head);
    else
        obj_stop(obj);
    return 1;
}

/* Sets the actor's target to the position in its record, marks the target as absolute
 * (flags bit 0x20: start_motion reads it as a position, not an offset), and starts a
 * full-speed move there. The state then links the actor's index once it arrives. */
void set_targets_from_record(struct Actor *obj)
{
    obj->targetX = ((struct Rec *)obj->part)->targetX;
    obj->targetY = ((struct Rec *)obj->part)->targetY;
    obj->targetZ = ((struct Rec *)obj->part)->targetH;
    {
        u8 *flagsPtr = &obj->flags;

        *flagsPtr |= 0x20;
    }
    obj->motionSpeed = 0x800;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->state = link_index_state;
}

/* Waits while the object's index is nonzero; once it reaches 0, the object moves on to set_targets_from_record. */
void wait_for_index(struct Actor *obj)
{
    if (obj->motionLeft == 0)
        obj->state = set_targets_from_record;
}

/* Waits while the pose's waitFlag21 is set; once it clears, obj moves on to set_targets_from_record. */
void wait_pose_flag(struct Actor *obj)
{
    if (obj->sprite->anim == 0)
        obj->state = set_targets_from_record;
}

/* Arrival at the end of an action: if this actor is the record's own actor (at +8) and has a pose,
 * clears the record's arrived flag and resets the pose. Then the actor leaves the active list,
 * drops its state, link and owner, and sets the flags for a mode-2 actor. */
void on_arrive(struct Actor *obj)
{
    struct Rec *rec = (struct Rec *)obj->part;

    if (rec != NULL && obj == (struct Actor *)((u8 *)rec + 8) && obj->sprite != NULL)
    {
        rec->count78 = 0;
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
    }
    obj_list_remove((struct SpriteObj *)obj);
    obj->handler68 = (void (*))NULL;
    obj->handler54 = 0;
    obj->state = NULL;
    obj->anim = NULL;
    obj->owner = NULL;
    if ((obj->mode & 6) == 2)
        set_cur_flags_both(0x40000);
}

/* Once the link is no longer busy, runs the link's routine4 on obj. */
void poll_link_routine(struct Actor *obj)
{
    if (is_state_busy() == 0)
        ((struct SlotEntry *)obj->anim)->routine4(obj);
}

/* Counts the timer down to zero, then moves on to obj_step_velocity. */
void candidates_countdown_then_state(struct Actor *obj)
{
    u16 timer = obj->timer;

    if ((s16)obj->timer > 0)
        obj->timer = timer - 1;
    else
        obj->state = obj_step_velocity;
}

struct Pose
{
    u8 filler0[0x6];
    s16 unk6;
    u8 filler8[0x2];
    s16 unkA;
    u8 filler0C[0x11 - 0x0C];
    u8 flags11;
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 amount20;
    u8 filler21[0x40 - 0x21];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler4C[0x54 - 0x4C];
    s32 unk54;
    u8 filler58[0xE4 - 0x58];
    struct Frame *frame;
    u8 fillerE8[0x111 - 0xE8];
    u8 status111;
};

struct HalfPair
{
    s16 lo;
    s16 hi;
};

struct PoseFlags12Bit4
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

/* Actor.flags bit (FlagsBits.rebuild) the step_motion functions set when the motion is done */
#define ACTOR_FLAG_MOTION_DONE 0x20

struct RecPos
{
    u8 filler0[0x10];
    s32 x;
    s32 y;
    s32 h;
};

/* Tries every frame entry of self against every frame entry of other until contact_face reports a
 * contact face for one pair. Returns that face, or 0 when no pair touches. */
u32 search_frame_pairs(struct Actor *self, struct Actor *other)
{
    s32 selfIdx;
    s32 otherIdx;
    s32 face;

    selfIdx = 0;
    while (selfIdx >= 0)
    {
        selfIdx = find_frame_entry((struct FrameObj *)self, selfIdx);
        otherIdx = 0;
        while (otherIdx >= 0)
        {
            otherIdx = find_frame_entry((struct FrameObj *)other, otherIdx);
            face = contact_face(self, other);
            if (face != 0)
                return face;
        }
    }
    return 0;
}

/* Returns the candidate held in obj's slot (the slot table is indexed by obj->slot + 8), or NULL
 * while the manager has no target. */
struct Rec *candidate_for_slot(struct Rec *obj)
{
    struct CandMgr *mgr = (struct CandMgr *)gWorld;

    if (mgr->target != NULL)
        return mgr->slotTab[obj->slot + 8];
    return NULL;
}

/* Returns the candidate to use for rec: the manager's current candidate, or its target when the current one
   is rec itself. Only a candidate whose flags7E bits 1-2 equal 2 counts as active; otherwise returns NULL. */
struct Rec *active_candidate(struct Rec *rec)
{
    struct CandMgr *mgr = (struct CandMgr *)gWorld;
    struct Rec *cand = mgr->cur;

    if (cand == rec)
        cand = mgr->target;
    if (cand != NULL && (cand->flags7E & 6) == 2)
        return cand;
    return NULL;
}

/* Height of the actor for its current frame: the frame's height value k6 in pixels, scaled by the
 * pose's two scale factors (unk6, unkA) when it has a pose (1/256 px), plus the actor's h. */
s32 height_from_frame_scale(struct Actor *obj)
{
    s32 height = ((struct Rec *)obj->part)->frame->k6;

    if ((struct Pose *)obj->sprite != NULL)
    {
        s32 scaled = height * ((struct Pose *)obj->sprite)->unk6 * ((struct Pose *)obj->sprite)->unkA;
        if (scaled < 0)
            scaled += 0xFF;
        height = scaled >> 8;
    }
    else
    {
        height = height << 8;
    }
    height += obj->posZ;
    return height;
}

/* Copies the actor's position (x, y, h) onto the active candidate's record, the one active_candidate() returns for the actor's data. */
void copy_pos_to_active_candidate(struct Actor *actor)
{
    struct RecPos *pos = (struct RecPos *)((u8 *)active_candidate((struct Rec *)actor->part) + 8);

    pos->x = actor->posX;
    pos->y = actor->posY;
    pos->h = actor->posZ;
}

/* Sets the actor's progress counter (its 16-bit progress field) to the given value. */
void set_progress(struct Actor *obj, s32 progress)
{
    obj->progress = progress;
}

/* Counts the actor's progress down by one while it is above zero. Returns 1 once it has reached zero, else 0. */
u32 tick_progress(struct Actor *obj)
{
    s16 *progress = &obj->progress;
    s32 value;
    u32 done;

    if (*progress > 0) {
        (*progress)--;
    }
    value = *progress;
    done = 1;
    if (value != 0) {
        done = 0;
    }
    return done;
}

/* Condition check: returns 1 once the actor's progress counter has run down to zero, else 0. */
u32 progress_is_zero(struct Actor *obj)
{
    if (obj->progress != 0)
        return 0;
    return 1;
}

/* Sets motionSpeed to speed / |delta| in 12-bit fixed point, where delta is the actor's (dx, dy, dh)
 * offset. The move's speed is scaled so that it is 'speed' per length of the offset. */
void set_speed_from_delta(struct Actor *obj, s32 speed)
{
    s32 len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(obj->dx * obj->dx + obj->dy * obj->dy + obj->dh * obj->dh);

    obj->motionSpeed = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed << 12, len);
}

/* Sets motionSpeed to 4 / divisor in 12-bit fixed point (the same as speed / |delta| below, with
 * speed 4: 0x4000 = 4 << 12), so a divisor of 0x4000 gives motionSpeed 0x1000 = 1.0. */
void sub_08087FCC(struct Actor *obj, s32 divisor)
{
    obj->motionSpeed = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, divisor);
}

/* Raises the object's height by one frame: adds the speed offsetA to heightStep and sets h to baseH plus it.
   Returns 0 while h is still below heightLimit; otherwise clamps h there, stops the speed and returns 1. */
u8 advance_height(struct Actor *obj)
{
    obj->arcHeight += obj->dhStep;
    obj->posZ = obj->baseZ + obj->arcHeight;
    if (obj->ground < obj->posZ)
        return 0;
    obj->posZ = obj->ground;
    obj->dhStep = 0;
    return 1;
}

/* Height of a parabolic arc at fraction `fraction` (0x4000 = the end) of a span `span`, from
   base height `baseHeight` with offset `offset`. A negative offset makes the arc a two-sided curve
   (sums the three squared terms); otherwise it is the single squared term. Fixed-point: 14 fraction
   bits, 8 for the square. */
s32 parabola_height(s32 fraction, s32 span, s32 offset, s32 baseHeight)
{
    if (offset < 0)
    {
        s32 scaled = span * (0x4000 - fraction);
        s32 a;
        s32 b;
        s32 c;
        s32 d;

        if (scaled < 0)
            scaled += 0x3FFF;
        a = (scaled >> 14) - offset;
        b = span - offset;
        {
            s32 sq = offset * offset;

            if (sq < 0)
                sq += 0xFF;
            c = baseHeight - (sq >> 8);
        }
        {
            s32 e = b * b;

            if (e < 0)
                e += 0xFF;
            d = c - (e >> 8);
        }
        {
            s32 e = a * a;

            if (e < 0)
                e += 0xFF;
            return d + (e >> 8);
        }
    }
    else
    {
        s32 scaled = span * fraction;
        s32 a;
        s32 e;

        if (scaled < 0)
            scaled += 0x3FFF;
        a = (scaled >> 14) - offset;
        e = a * a;
        if (e < 0)
            e += 0xFF;
        return baseHeight - (e >> 8);
    }
}

// Folds the position v into the range [lo, hi], works out two distances from its ends with
// iwram_sqrt (8.8 fixed point) and returns v in whole units. outA gets the sum of the two
// distances and outB the one from lo; both are negated when v was folded.
u32 clamp_reflect_offsets(s32 *outA, s32 *outB, s32 lo, s32 hi, s32 v)
{
    s32 flip = 0;
    s32 distHi;
    s32 distLo;

    if (v < lo)
    {
        if (v < hi)
        {
            v = lo + hi - v;
            flip = 1;
        }
        else
        {
            v = lo;
        }
    }
    else if (v < hi)
    {
        v = hi;
    }
    distHi = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)((v - hi) << 8);
    distLo = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)((v - lo) << 8);
    *outA = distLo + distHi;
    *outB = distLo;
    if (flip)
    {
        *outA = -*outA;
        *outB = -*outB;
    }
    {
        s32 r = v;

        if (r < 0)
            r += 0xFF;
        return r >> 8;
    }
}

/* Returns t, the root of y*t*t + (2x + y)*t - 2z = 0 that takes the minus sign on the square root. The square
   root and the division go through gMathRoutines (iwram_sqrt, iwram_div). */
s32 distance_step(s32 x, s32 y, s32 z)
{
    s32 halfB = (x << 1) + y;
    u32 root = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(halfB * halfB + ((z * y) << 3));
    s32 numer = -(s32)root - halfB;

    return MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(numer, y << 1);
}

/* Frames the object takes to rise from its base height to heightLimit, given its vertical speed (dh)
 * and gravity (offsetA). Uses distance_step. */
s32 distance_step_for_height(struct Actor *obj)
{
    return distance_step(obj->dh, obj->dhStep, obj->ground - obj->baseZ);
}

/* Velocity of length `speed` pointing along (dx, dy, dh): the delta is scaled down by 4 so the squares
 * can't overflow, each component becomes delta * speed / |delta|. Returns |delta| (in quarter units),
 * or 0 with a zero velocity when the delta is too small to move. */
s32 move_step(u16 *outX, u16 *outY, u16 *outH, s32 dx, s32 dy, s32 dh, s32 speed)
{
    s32 qx = dx;
    s32 qy = dy;
    s32 qh = dh;
    s32 dist;

    qx = qx / 4;
    qy = qy / 4;
    qh = qh / 4;
    if (qx == 0 && qy == 0 && qh == 0)
    {
        *outX = 0;
        *outY = 0;
        *outH = 0;
        return 0;
    }
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(qx * qx + qy * qy + qh * qh);
    *outX = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(qx * speed, dist);
    *outY = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(qy * speed, dist);
    *outH = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(qh * speed, dist);
    return dist;
}

/* Scales the vector (dx, dy) to length `speed`: writes that step to *outX / *outY and returns the
   vector's length. dx and dy are quartered first so their squares stay within 32 bits (the length
   is in those quarter units); a zero vector gives a zero step and length 0. */
s32 step_vector(u16 *outX, u16 *outY, s32 dx, s32 dy, s32 speed)
{
    s32 qx = dx;
    s32 qy = dy;
    s32 length;

    qx = qx / 4;
    qy = qy / 4;
    if (qx == 0 && qy == 0)
    {
        *outX = qy;
        *outY = qy;
        return 0;
    }
    length = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(qx * qx + qy * qy);
    *outX = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(qx * speed, length);
    *outY = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(qy * speed, length);
    return length;
}

/* One step of a link-candidate pair: each candidate still waiting (flags7E bits 1-2 equal to 2)
   gets flags81 bit 2 set, then the object moves on to arbitrate_candidates. */
void mark_candidate_pair(struct Actor *obj)
{
    struct Rec *candA = (struct Rec *)gWorld->slots[HERO_SLOT_A];
    struct Rec *candB = (struct Rec *)gWorld->slots[HERO_SLOT_B];

    if ((candA->flags7E & 6) == 2)
    {
        u8 *flags = &candA->flags81;
        *flags |= 4;
    }
    if ((candB->flags7E & 6) == 2)
    {
        u8 *flags = &candB->flags81;
        *flags |= 4;
    }
    obj->node = (struct SpriteNode *)arbitrate_candidates;
}

/* Runs the object's step motion. When it's done (returns 0), clears the pose's bit 4, spawns the
 * placement effect 0x33 at the object's base, sets the pose mode to 1 and goes on to obj_finish_placement. */
void finish_step_and_place(struct Actor *obj)
{
    if ((u8)step_motion(obj) == 0)
    {
        set_slot_value(0x2E, -1);
        ((struct PoseFlags12Bit4 *)&((struct Pose *)obj->sprite)->flags12)->bit4 = 0;
        effect_spawn_at(0x33, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        ((struct PoseFlagsBits *)&((struct Pose *)obj->sprite)->flags12)->mode = 1;
        obj->state = obj_finish_placement;
    }
}

/* Idle state: the actor does nothing. timed_wait_step switches to it once the placement wait is over. */
void noop_state_080883dc(struct Actor *obj)
{
}

/* Counts the timer down each frame. When it reaches 1, the pose's blend amount goes back to 0x10
 * and the actor returns to the state it saved in motion_timed. */
void timed_motion_done(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 1)
    {
        ((struct Pose *)obj->sprite)->amount20 = 0x10;
        obj->state = obj->savedState;
        obj->savedState = 0;
    }
}

/* Plays the current frame's effect at the pose's base position, if the frame names one, owned by the
 * pose's filler8 slot. Then clears pose->unk54 and actor->unk4. */
void place_part_sprite(struct Actor *actor)
{
    struct Pose *pose = (struct Pose *)actor->sprite;

    if (pose->frame->count != 0) {
        u16 effectId = pose->frame->count;

        effect_spawn_at(effectId, pose->baseX / 0x100, pose->baseY / 0x100, pose->baseH / 0x100, (struct Actor *)&pose->filler8);
    }
    pose->unk54 = 0;
    actor->node = 0;
}

/* Queued task: stops the object unless its pose's status111 bit 1 is set (the record is still in use). */
void stop_unless_flagged(struct Actor *obj)
{
    struct Pose *pose = (struct Pose *)obj->sprite;
    u8 flagged = pose->status111 & 2;

    if (flagged == 0)
    {
        obj_stop((struct Actor *)pose->filler8);
        obj->node = 0;
    }
}

/* Waits for the object's index to reach 0. Then it runs callback68 if the object has one, and sets link to 0 (the index value). */
void link_index_state(struct Actor *obj)
{
    u32 index = obj->motionLeft;

    if (index == 0)
    {
        if (obj->handler68 != NULL)
            obj->handler68(obj);
        obj->anim = (const u8 *)index;
    }
}

/* Waits for the motion to finish, then plays the rebuild action (image 0x2000 for a free slot,
   0x204D otherwise) and hands the actor over to finish_rebuild. */
void start_rebuild(struct Actor *obj)
{
    step_motion(obj);
    if (obj->flags & ACTOR_FLAG_MOTION_DONE)
    {
        u32 modeBits = obj->mode & 6;

        if (modeBits == 2 || modeBits == 4)
        {
            if (((struct Rec *)obj->part)->slot == -1)
                sprite_set_action((struct SpriteObj *)obj, 8, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)obj, 8, 0x204D, 0);
            ((struct PoseFlagsBits *)&((struct Pose *)obj->sprite)->flags12)->mode = 1;
        }
        obj->state = finish_rebuild;
    }
}

/* Advances obj's motion by motionStart * motionSpeed and moves it from the start point (low
 * halves of targetX/Y/H, in pixels) straight to the end point (high halves); with a heightLimit
 * the height follows a parabola (parabola_height) instead. Once progress passes 0x3FFF (or there
 * is no motion) obj snaps to the end point, gets its "motion done" flag and 0 is returned;
 * 1 while it is still moving. */
u8 step_motion(struct Actor *obj)
{
    s32 progress;
    s32 height;

    progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 0x100;
    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress <= 0x3FFF && obj->motionStart != 0)
    {
        obj->posX = ((obj->targetX >> 16) * progress + (s16)obj->targetX * (0x4000 - progress)) / 0x40;
        obj->posY = ((obj->targetY >> 16) * progress + (s16)obj->targetY * (0x4000 - progress)) / 0x40;
        if (obj->ground == 0)
            height = ((obj->targetZ >> 16) * progress + (s16)obj->targetZ * (0x4000 - progress)) / 0x40;
        else
            height = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight << 8);
        obj->posZ = height;
        return 1;
    }
    obj->posX = ((struct HalfPair *)&obj->targetX)->hi << 8;
    obj->posY = ((struct HalfPair *)&obj->targetY)->hi << 8;
    obj->posZ = ((struct HalfPair *)&obj->targetZ)->hi << 8;
    *((u8 *)obj + 0x79) |= ACTOR_FLAG_MOTION_DONE;
    return 0;
}

/* Jump step: advances obj's motion by motionStart * motionSpeed and moves it in x/y from the
 * start point (low halves of targetX/Y, in pixels) to the end point (high halves), with the
 * height on a parabola (parabola_height). Past the end point obj stays there and keeps falling
 * until its height drops below 0: then it lands at height 0, gets its "motion done" flag and 0
 * is returned. Returns 1 while it is still in the air. */
u32 step_motion_checked(struct Actor *obj)
{
    s32 progress;
    s32 height;

    progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 0x100;
    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress <= 0x3FFF)
    {
        obj->posX = ((obj->targetX >> 16) * progress + (s16)obj->targetX * (0x4000 - progress)) / 0x40;
        obj->posY = ((obj->targetY >> 16) * progress + (s16)obj->targetY * (0x4000 - progress)) / 0x40;
        obj->posZ = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight << 8);
        return 1;
    }
    obj->posX = ((struct HalfPair *)&obj->targetX)->hi << 8;
    obj->posY = ((struct HalfPair *)&obj->targetY)->hi << 8;
    height = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight << 8);
    obj->posZ = height;
    if (height < 0)
    {
        /* landed */
        obj->posX = ((struct HalfPair *)&obj->targetX)->hi << 8;
        obj->posY = ((struct HalfPair *)&obj->targetY)->hi << 8;
        obj->posZ = 0;
        ((struct FlagsBits *)&obj->flags)->rebuild = 1;
        return 0;
    }
    ((struct FlagsBits *)&obj->flags)->rebuild = 0;
    return 1;
}

/* Advances obj's motion by motionStart * motionSpeed and moves it from the start point (low
 * halves of targetX/Y/H, in pixels) towards the end point (high halves) along an eased curve:
 * the distance covered is heightLimit * p^2 + offsetA * p (8.8 weights, p = progress / 0x4000).
 * Once progress passes 0x3FFF (or there is no motion) obj snaps to the end point, gets its
 * "motion done" flag and 0 is returned; 1 while it is still moving. */
u32 step_motion_scaled(struct Actor *obj)
{
    s16 *progress;
    s32 p;
    s32 dist;
    s32 dx;
    s32 dy;
    s32 dh;
    s32 quadWeight;
    s32 linWeight;

    progress = &obj->progress;
    p = *progress + (obj->motionStart * obj->motionSpeed) / 0x100;
    obj->timer = *progress;
    *progress = p;
    if (p <= 0x3FFF && obj->motionStart != 0)
    {
        quadWeight = obj->ground;
        linWeight = obj->dhStep;
        dist = ((quadWeight * p) / 0x100 * p) / 0x40 + linWeight * p;
        dx = (obj->targetX >> 16) - (s16)obj->targetX;
        dy = (obj->targetY >> 16) - (s16)obj->targetY;
        dh = (obj->targetZ >> 16) - (s16)obj->targetZ;
        obj->posX = ((s16)obj->targetX << 8) + (dx * dist) / 0x4000;
        obj->posY = ((s16)obj->targetY << 8) + (dy * dist) / 0x4000;
        obj->posZ = ((s16)obj->targetZ << 8) + (dh * dist) / 0x4000;
        return 1;
    }
    obj->posX = ((struct HalfPair *)&obj->targetX)->hi << 8;
    obj->posY = ((struct HalfPair *)&obj->targetY)->hi << 8;
    obj->posZ = ((struct HalfPair *)&obj->targetZ)->hi << 8;
    *((u8 *)obj + 0x79) |= 0x20; /* FlagsBits.rebuild: the motion is done */
    return 0;
}

/* Coarse variant of step_motion: progress runs to 0x800 (motionStart * motionSpeed / 0x800 per
 * frame) and obj moves straight from the start point (low halves of targetX/Y/H, in pixels) to the
 * end point (high halves); each coordinate is the weighted sum / 8 (rounded towards 0).
 * It neither snaps to the end nor sets the "motion done" flag.
 * Returns 1 while progress is below 0x800, 0 once it got there. */
u32 step_motion_d(struct Actor *obj)
{
    s32 progress;
    s32 pos;

    progress = obj->progress;
    progress += (obj->motionStart * obj->motionSpeed) / 0x800;
    obj->timer = obj->progress;
    obj->progress = progress;

    pos = (obj->targetX >> 16) * progress + (s16)obj->targetX * (0x800 - progress);
    if (pos < 0)
        pos += 7;
    obj->posX = pos >> 3;

    pos = (obj->targetY >> 16) * progress + (s16)obj->targetY * (0x800 - progress);
    if (pos < 0)
        pos += 7;
    obj->posY = pos >> 3;

    pos = (obj->targetZ >> 16) * progress + (s16)obj->targetZ * (0x800 - progress);
    if (pos < 0)
        pos += 7;
    obj->posZ = pos >> 3;

    if (progress <= 0x7FF)
        return 1;
    return 0;
}

/* Sets obj's motion rate (motionStart) so the straight move from the start point (low halves of
 * targetX/Y/H) to the end point (high halves) runs at `speed`: rate = speed * 0x40 / distance,
 * rounded, capped at 0x4000 (the whole path in one step; also used for a zero distance).
 * Clears the "motion done" flag. */
void set_motion_start(struct Actor *obj, u32 speed)
{
    s32 dx = (obj->targetX >> 16) - (s16)obj->targetX;
    s32 dy = (obj->targetY >> 16) - (s16)obj->targetY;
    s32 dh = (obj->targetZ >> 16) - (s16)obj->targetZ;
    s32 distance = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy + dh * dh);
    s32 rate;

    if (distance != 0)
        rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((speed << 6) + distance / 2, distance);
    else
        rate = 0x4000;
    if (rate > 0x4000)
        rate = 0x4000;
    obj->motionStart = rate;
    ((struct FlagsBits *)&obj->flags)->rebuild = 0;
}

/* Clamps the height offsets with clamp_reflect_offsets and stores the new height step, then starts the
 * motion at `value` over the X/Y distance plus a height term built from the clamped offsets. */
void set_motion_offsets(struct Actor *obj, u32 value)
{
    s32 outA;
    s32 outB;
    struct HalfPair *th;
    s32 lo;
    s32 hi;
    u32 clamped;
    s32 step;
    s32 dx;
    s32 dy;
    s32 sum;
    s32 root;

    th = (struct HalfPair *)&obj->targetZ;
    lo = th->lo << 8;
    hi = th->hi << 8;
    step = obj->arcHeight;
    clamped = clamp_reflect_offsets(&outA, &outB, lo, hi, step << 8);
    obj->arcHeight = clamped;
    step = (s16)clamped;
    {
        s32 key = obj->targetX;
        s32 keyHi = key >> 16;
        s16 keyLo = key;
        dx = keyHi - keyLo;
    }
    {
        s32 key = obj->targetY;
        s32 keyHi = key >> 16;
        s16 keyLo = key;
        dy = keyHi - keyLo;
    }
    sum = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((((outA * (step - th->lo)) / 0x40) * outA), outB * (outB / 0x40));
    root = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy + sum * sum);
    obj->motionStart = root != 0 ? MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((value << 6) + root / 2, root) : 0x4000;
    ((struct FlagsBits *)&obj->flags)->rebuild = 0;
    obj->dhStep = outA;
    obj->ground = outB;
}


/* Sets up an accelerated move along the path in targetX/Y/H (each packed as to << 16 | from, in
   pixels): starting at startSpeed (1/256 px per frame) and speeding up by accel per frame, the end
   speed is sqrt(startSpeed^2 + 2 * accel * distance). The progress curve gets a linear part
   (offsetA, 2 * start / (start + end)) and a squared part (heightLimit, (end - start) / (start + end)),
   both 8.8 and adding up to 1, and the progress per frame (0x4000 = the whole path, at most 0x600)
   goes to motionStart. Clears the motion-done flag. */
void set_motion_speed_aux(struct Actor *obj, u32 startSpeed, u32 accel)
{
    s32 dx = (obj->targetX >> 16) - (s16)obj->targetX;
    s32 dy = (obj->targetY >> 16) - (s16)obj->targetY;
    s32 dz = (obj->targetZ >> 16) - (s16)obj->targetZ;
    s32 dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy + dz * dz);
    s32 endSpeed = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)((((dist << 1) * accel) << 8) + startSpeed * startSpeed);
    s32 gain;
    s32 step;

    obj->ground = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((gain = endSpeed - startSpeed) << 8, endSpeed + startSpeed);
    obj->dhStep = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(startSpeed << 9, endSpeed + startSpeed);
    if (accel != 0)
    {
        /* frames = gain / accel */
        if (gain != 0)
            step = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((accel << 14) + gain / 2, gain);
        else
            step = 0x4000;
    }
    else
    {
        /* frames = distance / speed */
        if (dist != 0)
            step = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((startSpeed << 6) + dist / 2, dist);
        else
            step = 0x4000;
    }
    if (step > 0x600)
        step = 0x600;
    obj->motionStart = step;
    ((struct FlagsBits *)&obj->flags)->rebuild = 0;
}

/* Starts a move that takes value frames: restarts the progress and sets the per-frame step to
 * 0x4000 / value (0x4000 is the whole path). Does nothing when value is 0. */
void set_motion_from_value(struct Actor *obj, s32 value)
{
    if (value != 0)
    {
        obj->progress = 0;
        obj->motionSpeed = 0x100;
        obj->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(value / 2 + 0x4000, value);
    }
}

/* Advances the actor's motion progress (8.8 fixed point, 0x4000 is the end) by motionStart * motionSpeed
 * / 256, rounded toward zero. Returns 1 while the progress is still below 0x4000, 0 once it has reached it. */
u8 candidates_advance_progress(struct Actor *actor)
{
    u16 *progress = (u16 *)&actor->progress;
    s32 step = actor->motionStart * actor->motionSpeed;
    s32 value;

    if (step < 0)
        step += 0xFF;
    step = step >> 8;
    value = step + *progress;
    *progress = value;
    if ((value << 16) <= 0x3FFF0000)
        return 1;
    return 0;
}

/* Sets the object's height step, then its motion offsets (the jump arc, see set_motion_offsets). */
void set_step_and_offsets(struct Actor *obj, s32 offsets, s32 heightStep)
{
    obj->arcHeight = heightStep;
    set_motion_offsets(obj, offsets);
}

/* Sets the move's targets. Each of targetX/Y/H packs the destination (to, in pixels) in the high
 * half and the base position (from, baseX/Y/H in 1/256 px, here in pixels) in the low half:
 * (to << 16) | from. Clears heightLimit and progress, and sets motionSpeed when speed > 0. */
void place_targets(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed)
{
    obj->targetX = (toX << 16) | ((obj->baseX / 0x100) & 0xFFFF);
    obj->targetY = (toY << 16) | ((obj->baseY / 0x100) & 0xFFFF);
    obj->targetZ = (toH << 16) | ((obj->baseZ / 0x100) & 0xFFFF);
    obj->ground = 0;
    obj->progress = 0;
    if (speed > 0)
        obj->motionSpeed = speed;
}

/* Advances obj->progress by motionStart * motionSpeed in 1/256 steps (rounded toward zero) and
 * keeps the previous progress in timer. Returns 1 while progress stays at or below 0x3FFF;
 * past that, flags the object for rebuild and returns 0. */
u32 state_stack_advance_progress(struct Actor *obj)
{
    s16 *progress = &obj->progress;
    s32 current = *progress;
    s32 step = obj->motionStart * obj->motionSpeed;
    s32 next;

    if (step < 0)
        step += 0xFF;
    next = current + (step >> 8);
    obj->timer = *(u16 *)progress;
    *progress = next;
    if (next <= 0x3FFF)
        return 1;
    ((struct FlagsBits *)&obj->flags)->rebuild = 1;
    return 0;
}

/* When the actor's rebuild flag (0x20) is set: if its mode is 2 or 4, resets its pose to action 0 with no
 * mirror and mode 0, then restores the state saved before the rebuild. */
void finish_rebuild(struct Actor *obj)
{
    if (obj->flags & 0x20)
    {
        u32 mode = obj->mode & 6;

        if (mode == 2 || mode == 4)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0xFFFFFFFF, 0);
            ((struct PoseFlags11Bits *)&obj->sprite->mirror)->mirror = 0;
            ((struct PoseFlagsBits *)&obj->sprite->flags.byte)->mode = 0;
        }
        obj->state = obj->savedState;
        obj->savedState = 0;
    }
}

/* Starts action 5 when the actor's move mode is 2 or 4: the action's argument depends on the
 * record's slot (-1: 0x2000, otherwise 0x204D), and the pose's mode is set to 1. Then the actor
 * goes on to start_rebuild. */
void start_action_5(struct Actor *obj)
{
    u32 moveMode = obj->mode & 6;

    if (moveMode == 2 || moveMode == 4)
    {
        s32 t;

        if (((struct Rec *)obj->part)->slot == -1)
            sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
        else
            sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
        ((struct PoseFlagsBits *)&obj->sprite->flags.byte)->mode = 1;
    }
    obj->state = start_rebuild;
}

/* For an actor in move mode 2 or 4, starts action 4 (0x2000 when its record has no slot, else
   0x204D) and marks its pose as playing. The current state is saved, and start_action_6_if_posed
   takes over the actor from here. */
void start_action_4(struct Actor *obj)
{
    u32 moveMode = obj->mode & 6;

    if (moveMode == 2 || moveMode == 4)
    {
        if (((struct Rec *)obj->part)->slot == -1)
            sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
        else
            sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
        ((struct PoseFlagsBits *)&obj->sprite->flags.byte)->mode = 1;
    }
    obj->savedState = obj->state;
    obj->state = start_action_6_if_posed;
}

/* Parks the actor: remembers its current state in savedState and switches to finish_if_flagged,
   which waits for the flag (0x20) and then puts the saved state back. */
void enter_finish_flag(struct Actor *obj)
{
    obj->savedState = obj->state;
    obj->state = finish_if_flagged;
}

/* Parks the current state in savedState and switches the object to finish_rebuild_checked; the saved state is restored when that step ends. */
void enter_finish_rebuild(struct Actor *obj)
{
    obj->savedState = obj->state;
    obj->state = finish_rebuild_checked;
}

/* Once the pose's flag bit 3 is set, starts action 6 for an actor in move mode 2 or 4 (0x2000 when its record has no slot, else 0x204D),
   marks the pose's mode as 1, and hands the actor over to start_rebuild. */
void start_action_6_if_posed(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        u32 modeBits = obj->mode & 6;

        if (modeBits == 2 || modeBits == 4)
        {
            if (((struct Rec *)obj->part)->slot == -1)
                sprite_set_action((struct SpriteObj *)obj, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)obj, 6, 0x204D, 0);
            ((struct PoseFlagsBits *)&obj->sprite->flags.byte)->mode = 1;
        }
        obj->state = start_rebuild;
    }
}

/* Runs one motion step. Once the motion-done flag (0x20) is set, the actor goes back to the state it saved before the motion. */
void finish_if_flagged(struct Actor *obj)
{
    step_motion(obj);
    if (obj->flags & 0x20)
    {
        obj->state = obj->savedState;
        obj->savedState = 0;
    }
}

/* Runs one motion step. When the rebuild flag (0x20) is set, leaves the rebuild: in mode 2 or 4
 * the actor takes sprite action 0 again with its default image and its pose stops mirroring
 * and loses its mode bits. Then the saved state comes back as the actor's state. */
void finish_rebuild_checked(struct Actor *obj)
{
    step_motion(obj);
    if (obj->flags & 0x20)
    {
        u32 mode = obj->mode & 6;

        if (mode == 2 || mode == 4)
        {
            sprite_set_action((struct SpriteObj *)obj, 0, 0xFFFFFFFF, 0);
            ((struct PoseFlags11Bits *)&obj->sprite->mirror)->mirror = 0;
            ((struct PoseFlagsBits *)&obj->sprite->flags.byte)->mode = 0;
        }
        obj->state = obj->savedState;
        obj->savedState = 0;
    }
}

/*
 * Places the object at its base plus its offset (dx, dy, dh) and compares the squared distances (in 1/16
 * units, so they don't overflow) from there and from the base to the owner's target. Unless the offset
 * position is the closer one, it sets a new offset heading from the base to its own record's target at
 * speed 0x500 and goes on to snap_to_target.
 */
void approach_target(struct Actor *obj)
{
    struct Actor *owner;
    struct ActorPart *ownerRec;
    s16 *dxPtr;
    s16 *dyPtr;
    s16 *dhPtr;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    s32 x;
    s32 y;
    s32 h;
    s32 posDX;
    s32 posDY;
    s32 posDH;
    s32 baseDX;
    s32 baseDY;
    s32 baseDH;
    s32 posDistSq;
    s32 baseDistSq;
    s32 closer;

    owner = obj->owner;
    dxPtr = &obj->dx;
    x = *dxPtr + obj->baseX;
    obj->posX = x;
    dyPtr = &obj->dy;
    y = obj->baseY + *dyPtr;
    obj->posY = y;
    dhPtr = &obj->dh;
    h = obj->baseZ + *dhPtr;
    obj->posZ = h;

    ownerRec = owner->part;
    targetX = ownerRec->targetX;
    posDX = (x - targetX) / 0x10;
    targetY = ownerRec->targetY;
    posDY = (y - targetY) / 0x10;
    targetH = ownerRec->targetH;
    posDH = (h - targetH) / 0x10;
    baseDX = (obj->baseX - targetX) / 0x10;
    baseDY = (obj->baseY - targetY) / 0x10;
    baseDH = (obj->baseZ - targetH) / 0x10;

    closer = 0;
    posDistSq = posDX * posDX + posDY * posDY + posDH * posDH;
    baseDistSq = baseDX * baseDX + baseDY * baseDY + baseDH * baseDH;
    if (posDistSq < baseDistSq)
        closer = 1;
    if (!closer)
    {
        struct ActorPart *rec = obj->part;

        move_step(dxPtr, dyPtr, dhPtr, rec->targetX - obj->baseX, rec->targetY - obj->baseY, rec->targetH - obj->baseZ, 0x500);
        obj->state = snap_to_target;
    }
}

/*
 * State after approach_target: places the object at its base plus its offset (dx, dy, dh), then
 * compares the squared distances (in 1/16 units, so they don't overflow) from its record's position
 * and from the record's base to the record's target. Once the position is no longer the closer one
 * (the target is reached or overshot), the object is put on the target and on_arrive runs.
 */
void snap_to_target(struct Actor *obj)
{
    struct ActorPart *rec;
    s32 targetX;
    s32 *targetY;
    s32 *targetH;
    s32 posDX;
    s32 posDY;
    s32 posDH;
    s32 baseDX;
    s32 baseDY;
    s32 baseDH;
    s32 posDistSq;
    s32 baseDistSq;
    s32 closer;

    rec = obj->part;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    posDX = (rec->body.posX - rec->targetX) / 0x10;
    targetX = rec->targetX;
    targetY = &rec->targetY;
    posDY = (rec->body.posY - *targetY) / 0x10;
    targetH = &rec->targetH;
    posDH = (rec->body.posZ - *targetH) / 0x10;
    baseDX = (rec->body.baseX - targetX) / 0x10;
    baseDY = (rec->body.baseY - *targetY) / 0x10;
    baseDH = (rec->body.baseZ - *targetH) / 0x10;

    closer = 0;
    posDistSq = posDX * posDX + posDY * posDY + posDH * posDH;
    baseDistSq = baseDX * baseDX + baseDY * baseDY + baseDH * baseDH;
    if (posDistSq < baseDistSq)
        closer = 1;
    if (!closer)
    {
        obj->posX = targetX;
        obj->posY = *targetY;
        obj->posZ = *targetH;
        on_arrive(obj);
    }
}


/* Starts a motion toward the owner's data target at speed 0x200, with the rebuild flag set. It also sets the timer from
   unk9C, adds the object to the default list, plays action 7, clears the pose mode, stops song 0x81, sets slot 0x83 to -1,
   and then waits in timed_move_3000. */
void setup_motion_from_owner(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    obj->targetX = ((struct Rec *)owner->part)->targetX;
    obj->targetY = ((struct Rec *)owner->part)->targetY;
    obj->targetZ = obj->baseZ;
    ((struct FlagsBits *)&obj->flags)->rebuild = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->timer = obj->param9C;
    obj_list_push_default((struct SpriteObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
    ((struct PoseFlagsBits *)&obj->sprite->flags.byte)->mode = 0;
    sound_stop_song(0x81);
    set_slot_value(0x83, -1);
    obj->state = timed_move_3000;
}

/* Counts down the actor's timer while it waits at index 0. When it runs out, the actor leaves its
 * list and moves 0x3000 along X from its base position, then waits for its index. */
void timed_move_3000(struct Actor *obj)
{
    u32 index = obj->motionLeft;

    if (index == 0)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            obj_list_remove((struct SpriteObj *)obj);
            obj->targetX = obj->baseX + 0x3000;
            obj->targetY = obj->baseY;
            obj->targetZ = obj->baseZ;
            ((struct FlagsBits *)&obj->flags)->rebuild = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            ((struct PoseFlagsBits *)&obj->sprite->flags.byte)->mode = 0;
            obj->state = wait_for_index;
        }
    }
}


/*
 * Spawns object 0x4004 32 px behind and 14 px above the actor's base position (mirrored like the
 * actor's pose), hands it the actor's link, owner, flags77 bits 5/6 and parameters, and lets it
 * slide 1 px left before slide_left_cull takes over. Plays effect 0xBDA at the actor, switches it
 * to action 3 and waits in on_arrive_if_posed.
 */
void spawn_pose_child(struct Actor *obj)
{
    struct Actor *child;

    /* positions are 24.8 fixed point; spawning works in whole pixels. The 6th argument is the
       pose's mirror bit (flags11 bit 6). */
    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4004, obj->baseX / 0x100 - 0x20, obj->baseY / 0x100,
                      obj->baseZ / 0x100 + 0xE, ((u32)obj->sprite->mirror << 25) >> 31, 1);
    obj->child = child;
    ((struct Flags78Bits *)&child->flags78)->kind = 1;
    child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
    child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
    child->state = (void (*)(struct Actor *))slide_x_timed;
    child->handler68 = on_arrive;
    child->anim = obj->anim;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);
    child->handler5C = approach_contact;
    child->handler60 = approach_slot;
    child->dx = -0x100;
    child->timer = 0;
    child->param9C = obj->param9C;
    child->paramA0 = obj->paramA0;
    child->paramA4 = obj->paramA4;
    child->paramA8 = obj->paramA8;
    child->drawGroup = 0xFF;
    effect_spawn_at(0xBDA, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
    obj->anim = 0;
    obj->state = (void (*)(struct Actor *))on_arrive_if_posed;
}

/*
 * Starts the wait before the actor's walk to the owner's data target: sets the motion (speed
 * angleOfs px per frame, rebuild flag), plays action 4, sets the countdown timer to 16 and hands
 * over to countdown_then_move_2800.
 */
void begin_countdown(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    obj->state = countdown_then_move_2800;
    obj->targetX = ((struct Rec *)owner->part)->targetX;
    obj->targetY = ((struct Rec *)owner->part)->targetY;
    obj->targetZ = obj->baseZ;
    ((struct FlagsBits *)&obj->flags)->rebuild = 1;
    obj->motionSpeed = obj->paramA0 << 8;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->timer = 0x10;
    sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
    ((struct PoseFlagsBits *)&obj->sprite->flags.byte)->mode = 0;
    obj->state = countdown_then_move_2800;
}

/*
 * Once the actor is first in its index (index 0), counts timer down. When it runs out, stops song
 * 0x81, takes the actor off the object list and walks it 0x2800 along X (speed 0x400) with action 2.
 * The pose's mode is cleared and the actor waits in wait_for_index.
 */
void countdown_then_move_2800(struct Actor *obj)
{
    u32 index = obj->motionLeft;

    if (index == 0)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sound_stop_song(0x81);
            obj_list_remove((struct SpriteObj *)obj);
            obj->targetX = obj->baseX + 0x2800;
            obj->targetY = obj->baseY;
            obj->targetZ = obj->baseZ;
            ((struct FlagsBits *)&obj->flags)->rebuild = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            ((struct PoseFlagsBits *)&obj->sprite->flags.byte)->mode = 0;
            obj->state = wait_for_index;
        }
    }
}

/* Starts a jump for the first actor of a group (index 0; other indices do nothing): aims it 0x3000 to the
   right of its owner's target point, rebuilds its motion, gives it an upward speed of 0x300, plays action 5,
   stops song 0x81, sets slot 0x84 to -1, and hands over to state_stack_fall_step. */
void start_jump(struct Actor *obj)
{
    u32 index = obj->motionLeft;

    if (index == 0)
    {
        struct Actor *owner = obj->owner;

        obj->targetX = ((struct Rec *)owner->part)->targetX + 0x3000;
        obj->targetY = ((struct Rec *)owner->part)->targetY;
        obj->targetZ = obj->baseZ;
        ((struct FlagsBits *)&obj->flags)->rebuild = 1;
        obj->motionSpeed = index;
        obj->motionStart = obj->paramA4;
        start_motion((struct MotionObj *)obj);
        obj->dh = 0x300;
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        sound_stop_song(0x81);
        set_slot_value(0x84, -1);
        obj->state = state_stack_fall_step;
    }
}

/*
 * The jump started by start_jump: each frame gravity (0x5E) is taken off the vertical speed dh
 * and the height follows it, not going below the floor (data->targetH). Once the jump's move has
 * ended (index 0), the actor lands, heads back to its owner's spot at angleOfs px per frame with
 * action 4 and sound 0x81, and goes on with timed_move_3800.
 */
void state_stack_fall_step(struct Actor *obj)
{
    struct Rec *data = (struct Rec *)obj->part;
    u16 *vspeed = (u16 *)&obj->dh;
    u32 index;

    *vspeed = *vspeed - 0x5E;
    obj->posZ += obj->dh;
    if (obj->posZ < data->targetH)
        obj->posZ = data->targetH;
    index = obj->motionLeft;
    if (index == 0)
    {
        struct Actor *owner = obj->owner;

        *vspeed = index; // 0
        obj->posZ = ((struct Rec *)obj->part)->targetH;
        obj->targetX = ((struct Rec *)owner->part)->targetX;
        obj->targetY = ((struct Rec *)owner->part)->targetY;
        obj->targetZ = obj->baseZ;
        ((struct FlagsBits *)&obj->flags)->rebuild = 1;
        obj->motionSpeed = obj->paramA0 << 8;
        obj->motionStart = index; // 0
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        set_slot_value(0x81, -1); // plays sound 0x81
        obj->state = (void (*)(struct Actor *))timed_move_3800;
    }
}

/* The battle stats in an actor's part record (see code_0806F354.c), as the damage formula reads them. */
struct PartStats
{
    u8 filler0[0x102];
    s16 pow;          /* attack */
    s16 defense;      /* subtracted in the damage formula */
    u8 filler106[0x10A - 0x106];
    u16 powScale;     /* attack multiplier, 0x100 = 1.0 */
    u16 defScale;     /* defense multiplier, 0x100 = 1.0 */
    u8 filler10E[0x114 - 0x10E];
    u32 damageScale;  /* damage multiplier, 0x100 = 1.0; only used above 1.0 */
};



/* For an actor at index 0: counts its wait timer down, and when it runs out takes the actor off the
 * object list, stops song 0x81, and starts a move 56 px along x from its base (action 2), then
 * waits in wait_for_index. */
void timed_move_3800(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if ((s16)timer <= 0)
        {
            obj_list_remove((struct SpriteObj *)obj);
            sound_stop_song(0x81);
            obj->targetX = obj->baseX + 0x3800;
            obj->targetY = obj->baseY;
            obj->targetZ = obj->baseZ;
            ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            obj->sprite->flags.bits.mode = 0;
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
        }
    }
}

/* Moves toward the bros: the owner's part is one of the two bro records, which lie 0x130 bytes
   apart (slot -1 first, slot -2 second). Targets the midpoint of their targets when both have a
   slot, else the base point of the one that does, paramA4 px to the right and 2 px down, at the
   owner's part's height. Then starts the motion (speed 0x600) with action 2 and waits in
   start_motion_by_owner_slot. */
void set_target_from_records(struct Actor *obj)
{
    struct Actor *owner = obj->owner;
    struct ActorPart *part = owner->part;
    struct ActorPart *second;
    struct ActorPart *first;

    if (part->slot == -1)
    {
        first = part;
        second = (struct ActorPart *)((u8 *)part + 0x130);
    }
    else if (part->slot == -2)
    {
        first = (struct ActorPart *)((u8 *)part - 0x130);
        second = part;
    }
    if (first->slot != 0)
    {
        if (second->slot != 0)
        {
            obj->targetX = (first->targetX + second->targetX) / 2 + obj->paramA4 * 0x100;
            obj->targetY = (first->targetY + second->targetY) / 2 + 0x200;
        }
        else
        {
            obj->targetX = first->body.baseX + obj->paramA4 * 0x100;
            obj->targetY = first->body.baseY + 0x200;
        }
    }
    else
    {
        obj->targetX = second->body.baseX + obj->paramA4 * 0x100;
        obj->targetY = second->body.baseY + 0x200;
    }
    obj->targetZ = owner->part->targetH;
    *((u8 *)obj + 0x79) |= 0x20; /* flags79 bit 5 */
    obj->motionSpeed = 0x600;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = (void (*)(struct Actor *))start_motion_by_owner_slot;
}

void spawn_child_with_offsets(struct Actor *obj)
{
    struct Actor *owner;
    struct Actor *child;
    struct ActorPart *ownerPart;
    s32 spriteType;
    s32 val;
    s32 tileX;
    s32 tileY;
    s32 tileH;
    s32 len;
    s32 dx;
    s32 v1;
    s32 (*divFn)(s32, s32);

    if (obj->sprite->flags.byte & 8)
    {
        if (obj->part->slot == 0x10)
        {
            s32 neg;

            val = (obj->owner)->part->slot;
            neg = -1;
            spriteType = 0x4060;
            if (val == neg)
                spriteType--;
        }
        else
        {
            s32 neg;

            val = (obj->owner)->part->slot;
            neg = -1;
            spriteType = 0x4063;
            if (val == neg)
                spriteType--;
        }
        val = spriteType;
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, val, obj->baseX / 0x100 - 0xA, obj->baseY / 0x100,
                          obj->baseZ / 0x100 + 0xD, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
        child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
        child->state = (void (*)(struct Actor *))offset_and_move_child;
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->handler54 = hit_react;
        child->anim = (const u8 *)(s32)obj->anim;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler5C = (void (*)(struct Actor *))contact_step_79e4;
        child->handler60 = (void (*)(struct Actor *))contact_step_75bc;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        owner = obj->owner;
        child->owner = owner;
        ownerPart = owner->part;
        tileX = (ownerPart->targetX - child->baseX) / 4;
        tileY = (ownerPart->targetY - child->baseY) / 4;
        tileH = (ownerPart->targetH - child->baseZ + 0x800) / 4;
        len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(tileX * tileX + tileY * tileY + tileH * tileH);
        child->dx = obj->param9C;
        dx = child->dx;
        v1 = dx + (len << 3);
        divFn = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        child->dy = divFn(-dx * dx + v1 / 2, v1);
        set_slot_value(0x89, -1);
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->anim = 0;
        obj->state = 0;
        obj->handler68 = 0;
    }
}

/* State of the child spawned by spawn_child_with_offsets: each frame its distance (dx, 24.8)
 * changes by dy, and it is placed that far from its base along the line from its part's base
 * (5 px higher) to the owner's part's target. When dx reaches -param9C it hands unk6C and
 * on_arrive back to its spawner (the object at part + 8), which plays action 6 and waits in
 * wait_pose_then_index, and the child is released. */
void offset_and_move_child(struct Actor *obj)
{
    struct ActorPart *part = obj->part;
    struct Actor *owner = obj->owner;
    s16 stepX;
    s16 stepY;
    s16 stepH;
    s32 heightOffset = 0x500;

    obj->dx = (u16)obj->dx + (u16)obj->dy;
    move_step(&stepX, &stepY, &stepH,
              owner->part->targetX - part->body.baseX,
              owner->part->targetY - part->body.baseY,
              owner->part->targetH - (part->body.baseZ + heightOffset),
              obj->dx);
    obj->posX = obj->baseX + stepX;
    obj->posY = obj->baseY + stepY;
    obj->posZ = obj->baseZ + stepH;
    if (obj->dx <= -obj->param9C)
    {
        struct Actor *spawner = (struct Actor *)((u8 *)part + 8);

        spawner->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_pose_then_index;
        spawner->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        spawner->anim = (const u8 *)(s32)obj->anim;
        sprite_set_action((struct SpriteObj *)spawner, 6, 0, 0);
        obj->anim = 0;
        obj_release((struct PoolObj *)obj);
    }
}

/* Contact handler: when other hits body (query_contact returns 0), deals other's damage to body:
   (pow * 0.4 * powScale - defense * 0.2 * defScale) / 2, times other's damageScale when it's above
   1.0, at least 1. Then body reacts to the hit for 8 frames. Returns query_contact's result. */
s32 contact_step_79e4(struct Actor *body, struct Actor *other, s32 kind)
{
    s32 contact = query_contact(body, other, kind);

    if (contact == 0)
    {
        struct PartStats *attacker = (struct PartStats *)other->part;
        s32 damageScale = attacker->damageScale;
        s32 pow = attacker->pow;
        u16 powScale = attacker->powScale;
        struct PartStats *defender = (struct PartStats *)body->part;
        s32 defense = defender->defense;
        u16 defScale = defender->defScale;
        s32 product;
        s32 damage;
        s32 defense51;

        damage = pow * 0x66;
        product = damage * powScale;
        if (product < 0)
        {
            product += 0xFF;
        }
        damage = product >> 8;
        defense51 = defense * 3;
        defense51 = defense51 + (defense51 << 4);
        product = defScale * defense51;
        if (product < 0)
        {
            product += 0xFF;
        }
        damage -= product >> 8;
        damage /= 2;
        if (damageScale > 0x100)
        {
            s32 scaled = damageScale * damage;

            damage = scaled;
            if (damage < 0)
            {
                scaled = damage + 0xFFFF;
            }
            damage = scaled >> 16;
        }
        else
        {
            s32 scaled = damage;

            if (damage < 0)
            {
                scaled += 0xFF;
            }
            damage = scaled >> 8;
        }
        if (damage <= 1)
        {
            damage = 1;
        }
        apply_partner_effect((struct PartnerObj *)other, (struct PartnerObj *)body, damage, 0, other->posX / 0x100, other->posZ / 0x100, 0);
        hit_react(body);
        body->timer = 8;
    }
    return contact;
}

/* Contact handler: unless lookup_slot reports an existing contact, deals contact damage from other
   to obj. Damage = (other's power * 0.4 * powerScale - obj's defense * 0.2 * defenseScale) / 2 in
   8.8, times other's damageScale when that is above 1.0, at least 1. Then obj reacts to the hit
   and its timer is set to 8. Returns lookup_slot's result. */
u32 contact_step_75bc(struct Actor *obj, struct Actor *other)
{
    s32 contact = lookup_slot(obj, other);

    if (contact == 0)
    {
        struct ActorPart *attacker = other->part;
        s32 damageScale = attacker->damageScale;
        s32 power = attacker->power;
        u16 powerScale = attacker->powScale;
        struct ActorPart *target = obj->part;
        s32 defense = target->defense;
        u16 defenseScale = target->defScale;
        s32 product;
        s32 damage;
        s32 defense51;

        damage = power * 0x66; /* 0x66 / 256 = 0.4 */
        product = damage * powerScale;
        if (product < 0)
        {
            product += 0xFF;
        }
        damage = product >> 8;
        defense51 = defense * 3;
        defense51 = defense51 + (defense51 << 4); /* 51 / 256 = 0.2 */
        product = defenseScale * defense51;
        if (product < 0)
        {
            product += 0xFF;
        }
        damage -= product >> 8;
        damage /= 2;
        if (damageScale > 0x100)
        {
            s32 scaled = damageScale * damage;

            damage = scaled;
            if (damage < 0)
            {
                scaled = damage + 0xFFFF;
            }
            damage = scaled >> 16;
        }
        else
        {
            s32 scaled = damage;

            if (damage < 0)
            {
                scaled += 0xFF;
            }
            damage = scaled >> 8;
        }
        if (damage <= 1)
        {
            damage = 1;
        }
        apply_partner_effect((struct PartnerObj *)other, (struct PartnerObj *)obj, damage, 0, other->posX / 0x100, other->posZ / 0x100, 0);
        hit_react(obj);
        obj->timer = 8;
    }
    return contact;
}

/* Counts the object's timer down one frame at a time. When it runs out, and the pose's flag is clear,
 * starts the move to the side of the part (the offsets are the part's base position) and enters height_step_finish. */
void tick_timer_then_move(struct Actor *obj)
{
    u16 t = obj->timer;

    if ((s16)obj->timer != 0)
    {
        obj->timer = t - 1;
    }
    else
    {
        u8 flag = obj->sprite->anim;

        if (flag == 0)
        {
            struct ActorPart *part = obj->part;

            obj->targetX = part->body.baseX - 0xA00;
            obj->targetY = part->body.baseY;
            obj->targetZ = part->body.baseZ + 0xD00;
            ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = flag;
            start_motion((struct MotionObj *)obj);
            obj->dy = part->body.baseZ + 0x680;
            obj->dh = flag;
            obj->state = (void (*)(struct Actor *))height_step_finish;
        }
    }
}

/* Sets the object up to move to its owner's part target (height kept at its base height): starts the motion at speed
   0x200 with a 10-frame timer, installs the link, part and link-slot handlers, sets action 4, and hands over to
   timed_move_3400. */
void setup_motion_with_callbacks(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    obj->targetX = owner->part->targetX;
    obj->targetY = owner->part->targetY;
    obj->targetZ = obj->baseZ;
    ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->timer = 0xA;
    obj_list_push_default((struct SpriteObj *)obj);
    obj->handler58 = (void (*)(struct Actor *))link_pair_6c;
    obj->handler5C = (void (*)(struct Actor *))find_part_6c;
    obj->handler60 = (void (*)(struct Actor *))find_link_slot_6c;
    sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
    obj->sprite->flags.bits.mode = 0;
    obj->state = (void (*)(struct Actor *))timed_move_3400;
}

void timed_move_3400(struct Actor *obj)
{
    /* Waits for the actor's countdown, then slides it +0x3400 in X and hands over to wait_for_index. */
    s32 motionIndex = obj->motionLeft;

    if (motionIndex == 0)
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if ((s16)timer <= 0)
        {
            sound_stop_song(0x6C);
            obj_list_remove((struct SpriteObj *)obj);
            obj->targetX = obj->baseX + 0x3400;
            obj->targetY = obj->baseY;
            obj->targetZ = obj->baseZ;
            ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = motionIndex;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            obj->sprite->flags.bits.mode = 0;
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
        }
    }
}

/*
 * Flight step for a drifting part: adds the vertical velocity (dh) and gravity (acc94) and moves
 * the part by its velocity (dx, dy, dh). Once it reaches its target height it snaps to the target
 * and lands (pose 0x10, action 4, timer 0x20), then hands over to wait_then_spawn_part.
 */
void drift_step(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posX += obj->dx;
    obj->posY += obj->dy;
    obj->posZ += obj->dh;
    if (obj->targetZ >= obj->posZ)
    {
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        obj->sprite->animSpeed = 0x10;
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->timer = 0x20;
        obj->ground = 0;
        obj->state = (void (*)(struct Actor *))wait_then_spawn_part;
    }
}

/*
 * State after landing: counts the timer down, then either hops in place (while the hop
 * counter unk98 is negative; bounce_step counts it up and comes back here) or jumps to the
 * point halfway between its start and the owner's part target, playing sound 0x8D.
 */
void wait_then_spawn_part(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        if (obj->ground < 0)
        {
            s32 hopDivisor;

            /* small hop in place: rise at 0x80, gravity -0x3BC0 / 0x880 */
            obj->dh = 0x80;
            hopDivisor = 0x880;
            obj->dhStep = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(-0x3BC0, hopDivisor);
            obj->state = (void (*)(struct Actor *))bounce_step;
            set_slot_value(0x8D, -1);
        }
        else
        {
            struct Actor *owner;
            struct ActorPart *ownerPart;

            obj_list_push_default((struct SpriteObj *)obj);
            owner = obj->owner;
            obj->targetX = ((ownerPart = owner->part)->targetX + obj->baseX) / 2 + 0x100;
            obj->targetY = (ownerPart->targetY + obj->baseY) / 2;
            obj->targetZ = (ownerPart->targetH + obj->baseZ) / 2;
            obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                       obj->targetY - obj->baseY, obj->targetZ - obj->baseZ,
                                       0x400, 0x200, 0x100, 0);
            set_slot_value(0x8D, -1);
            obj->state = (void (*)(struct Actor *))drift_settle;
        }
    }
}

struct PartnerObj;



/* Flight step for a drifting part: adds its vertical speed (dh, which gravity acc94 changes each frame) and
   moves it by its X and Y speeds. Once it reaches the target height it snaps onto the target, takes action 4,
   and waits 0x20 frames before wait_then_spawn_part_short. */
void drift_settle(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posX += obj->dx;
    obj->posY += obj->dy;
    obj->posZ += obj->dh;
    if (obj->targetZ >= obj->posZ)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        obj->timer = 0x20;
        obj->state = (void (*)(struct Actor *))wait_then_spawn_part_short;
    }
}

/* Counts the timer down (set by drift_settle on landing). Then the object takes pose 3 and jumps
   from its base position to 2 px past its owner's part's target (jump_velocity arc with 0x400 and
   gravity 0x200), plays sound 0x8D and flies there in drift_settle_short. */
void wait_then_spawn_part_short(struct Actor *obj)
{
    s32 left = obj->timer - 1;

    obj->timer = left;
    if ((s16)left <= 0)
    {
        struct Actor *owner;

        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        owner = obj->owner;
        obj->targetX = owner->part->targetX + 0x200;
        obj->targetY = owner->part->targetY;
        obj->targetZ = owner->part->targetH;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                   obj->targetY - obj->baseY, obj->targetZ - obj->baseZ,
                                   0x400, 0x200, 0x100, 0);
        set_slot_value(0x8D, -1);
        obj->state = (void (*)(struct Actor *))drift_settle_short;
    }
}

void drift_settle_short(struct Actor *obj)
{
    /* One drift frame: applies gravity to the vertical speed and moves the object by
       its velocity. Once it has fallen to its target height, snaps onto the target,
       takes action 4 and counts down 0xA frames before going idle. */
    obj->dh += obj->dhStep;
    obj->posX += obj->dx;
    obj->posY += obj->dy;
    obj->posZ += obj->dh;
    if (obj->targetZ >= obj->posZ)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        obj->timer = 0xA;
        obj->state = (void (*)(struct Actor *))count_down_then_idle;
    }
}

/* Counts obj->timer down once per frame. When it reaches zero, plays action 2, clears
   the pose's mode bits and moves on to wait_for_index. */
void count_down_then_idle(struct Actor *obj)
{
    s32 timer;

    timer = obj->timer - 1;
    obj->timer = timer;
    if ((s16)timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->sprite->flags.bits.mode = 0;
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* One bounce frame: gravity (acc94) adds to the vertical speed dh, and the object rises or falls by it.
   When it comes down to its target height, it lands (action 4), counts its bounce in unk98, waits 8
   frames and then hands over to wait_then_spawn_part. */
void bounce_step(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posZ += obj->dh;
    if (obj->targetZ >= obj->posZ)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->posZ = obj->targetZ;
        obj->ground++;
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))wait_then_spawn_part;
    }
}

/* Part step: switches the object to start_drift, which sets up the drift jump on the next frame. Returns 1 (step done). */
s32 part_step_start_drift(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))start_drift;
    return 1;
}

/* Stops song 0x6C, then returns the object's link slot (lookup_link_slot). Used as an object callback. */
u32 find_link_slot_6c(struct Actor *obj, struct Actor *a, u32 b)
{
    sound_stop_song(0x6C);
    return ((u32 (*)(struct Actor *, struct Actor *, u32))lookup_link_slot)(obj, a, b);
}

/* Stops song 0x6C, then returns the part that lookup_part finds for obj with the given a and b. */
u32 find_part_6c(struct Actor *obj, struct Actor *a, u32 b)
{
    sound_stop_song(0x6C);
    return lookup_part(obj, a, b);
}

/* Stops song 0x6C, then links obj with a and b through partner_link_update. */
u32 link_pair_6c(struct Actor *obj, struct PartnerObj *a, u32 b)
{
    sound_stop_song(0x6C);
    return partner_link_update((struct PartnerObj *)obj, a, b);
}

/* Arms the state that starts the 0x3400 move (start_move_3400); returns 1 (done). */
s32 enter_start_move_3400(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))start_move_3400;
    return 1;
}

void height_step_finish(struct Actor *obj)
{
    /* Moves the object's height by its velocity (dh, with a fall correction
       from dy and baseH); when index is 0 it hands the record's partner to
       on_arrive and releases this object. */
    u16 *heightVel = (u16 *)&obj->dh;
    s32 delta;
    s32 index;

    delta = obj->dy - obj->baseZ;
    if (delta < 0)
    {
        delta += 7;
    }
    *heightVel += delta >> 3;
    obj->posZ += (s16)*heightVel;
    index = obj->motionLeft;
    if (index == 0)
    {
        struct Actor *partner = (struct Actor *)((u8 *)obj->part + 8);

        partner->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        partner->anim = (const u8 *)(s32)obj->anim;
        obj->anim = (const u8 *)index;
        if (partner->part->hp != 0)
        {
            partner->state = (void (*)(struct Actor *))wait_pose_then_index;
            sprite_set_action((struct SpriteObj *)partner, 6, 0, 0);
        }
        else
        {
            obj_stop(partner);
        }
        obj_release((struct PoolObj *)obj);
    }
}

/* Reacts to a hit: clears the object's index and timer and hands it to tick_timer_then_move. */
void hit_react(struct Actor *obj)
{
    obj->motionLeft = 0;
    obj->state = (void (*)(struct Actor *))tick_timer_then_move;
    obj->timer = 0;
}

/* Once obj's pose has finished its animation (pose flag 8), obj waits for its index. */
void wait_pose_then_index(struct Actor *obj)
{
    struct Sprite *pose = obj->sprite;
    if (pose->flags.byte & 8)
    {
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* For the first object of its owner (index 0): starts a timed motion of kind 2 - (the owner part's slot),
   runs owner_slot_actions after it, and plays sound 0x62 at the current volume. */
void start_motion_by_owner_slot(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct Actor *owner = obj->owner;

        obj->timer = obj->paramA0;
        motion_timed(obj, 2 - owner->part->slot, 0);
        obj->savedState = (void (*)(struct Actor *))owner_slot_actions;
        set_slot_value(0x62, -1);
    }
}

/* Step handler: switch the object to set_target_from_records, which picks its
 * target position from the owner's part records. Returns 1 so the step runs once. */
s32 part_step_set_target(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))set_target_from_records;
    return 1;
}

/* Part step: hands the object over to start_move_3800 (the 0x3800 offset move) and returns 1 (step done). */
s32 part_step_start_move_3800(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))start_move_3800;
    return 1;
}

/* Part step: hands the object over to start_move_2800 (the 0x2800 offset move) and returns 1 (step done). */
s32 part_step_start_move_2800(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))start_move_2800;
    return 1;
}

/* Looks up other's slot for obj. If nothing was found (0), obj starts flying: its horizontal
 * speed is halved, dy and dh are cleared, it plays action 1 and moves to fly_step_cull.
 * Returns the lookup result. */
u32 approach_slot(struct Actor *obj, struct Actor *other)
{
    u32 found = lookup_slot(obj, other);

    if (found == 0)
    {
        obj->state = (void (*)(struct Actor *))fly_step_cull;
        obj->dx /= 2;
        obj->dy = found;
        obj->dh = found;
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    }
    return found;
}

/* Contact handler: returns query_contact's result. When there is no contact (0), the object switches to
   fly_step_cull, halves its dx, stops its dy and dh, and plays sprite action 1. */
u32 approach_contact(struct Actor *obj, struct Actor *other, u32 kind)
{
    u32 contact = query_contact(obj, other, kind);

    if (contact == 0)
    {
        obj->state = (void (*)(struct Actor *))fly_step_cull;
        obj->dx /= 2;
        obj->dy = contact;
        obj->dh = contact;
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    }
    return contact;
}

/* Slides the actor's X by its dx offset from the base position, counts the timer down, and once it runs out hands over to slide_left_cull. */
void slide_x_timed(struct Actor *obj)
{
    s32 timer;

    obj->posX = obj->baseX + obj->dx;
    timer = obj->timer - 1;
    obj->timer = timer;
    if ((s16)timer <= 0)
    {
        obj->state = (void (*)(struct Actor *))slide_left_cull;
    }
}

/* Once the pose's animation is over (flags bit 3 set), runs on_arrive. Otherwise does nothing and is called again. */
void on_arrive_if_posed(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        on_arrive(obj);
    }
}

/* Starts a 16-frame timed motion (motion_timed mode 2) and saves spawn_pose_child as the state to
 * run when it ends. Returns 1 to report that the object was armed. */
s32 arm_spawn_after_motion(struct Actor *obj)
{
    obj->timer = 0x10;
    motion_timed(obj, 2, 0);
    obj->savedState = (void (*)(struct Actor *))(void (*)(struct Actor *))spawn_pose_child;
    return 1;
}

/* Part step: hands the object over to start_move_3000 (the 0x3000 offset move) and returns 1 (step done). */
s32 part_step_start_move_3000(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))start_move_3000;
    return 1;
}

/* Part step: sets the object's timer to 16 and moves it on to move_toward_owner. Returns 1 (step done). */
s32 part_step_move_toward_owner(struct Actor *obj)
{
    obj->timer = 0x10;
    obj->state = (void (*)(struct Actor *))move_toward_owner;
    return 1;
}

/* Part step: hands the object to state_clear_0808a8c8, which clears its state for good. Returns 1 (step done). */
s32 part_step_clear_state(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))state_clear_0808a8c8;
    return 1;
}

/* Part step: hands the object over to noop_state_b, which does nothing (the object idles); returns 1. */
s32 part_step_noop(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))noop_state_b;
    return 1;
}

/* Part step: switches the actor to prep_idle, the idle state that readies it for the next move; returns 1 (step done). */
s32 part_step_prep_idle(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))prep_idle;
    return 1;
}

/* Starts the drift: aims the actor at a point 0x3000 to the side of its owner's
 * part, computes the jump velocity from its base position toward that point,
 * plays sound slot 0x8D and hands over to drift_step. */
void start_drift(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    obj->targetX = owner->part->targetX + 0x3000;
    obj->targetY = owner->part->targetY;
    obj->targetZ = obj->part->targetH;
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                               obj->targetY - obj->baseY, obj->targetZ - obj->baseZ, 0x400, 0x400, 0x100, 0);
    set_slot_value(0x8D, -1);
    obj->state = (void (*)(struct Actor *))drift_step;
}

/* Starts the object moving 0x3400 to the right of its owner's part target at a speed of 0x600,
 * switches it to sprite action 2, sets slot 0x6C to -1, and waits in arm_timed_motion_art3. */
void start_move_3400(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    obj->targetX = owner->part->targetX + 0x3400;
    obj->targetY = owner->part->targetY;
    obj->targetZ = owner->part->targetH;
    ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x600;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    set_slot_value(0x6C, -1);
    obj->state = (void (*)(struct Actor *))arm_timed_motion_art3;
}

/* Saved state set by start_motion_by_owner_slot. Sets action 7 when the owner's part slot is -1 and
   action 8 when it is -2, then hands the object on to spawn_child_with_offsets. */
void owner_slot_actions(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    if (owner->part->slot == -1)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
    }
    if (owner->part->slot == -2)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
    }
    obj->state = (void (*)(struct Actor *))spawn_child_with_offsets;
}

/* Starts this actor's move to a point 0x3800 (56 px) right of its owner's part target, level with it, at speed
 * 0x400. Plays action 2 and clears slot 0x81, then hands over to arm_callbacks_then_jump. */
void start_move_3800(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    obj->targetX = owner->part->targetX + 0x3800;
    obj->targetY = owner->part->targetY;
    obj->targetZ = owner->part->targetH;
    ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    set_slot_value(0x81, -1);
    obj->state = (void (*)(struct Actor *))arm_callbacks_then_jump;
}

/*
 * Starts the move to the owner's part, offset 0x2800 along x: targets the part's position, sets the
 * motion speed (0x400), starts the motion, plays action 2, clears slot 0x81 and moves on to
 * arm_callbacks_then_countdown.
 */
void start_move_2800(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    obj->targetX = owner->part->targetX + 0x2800;
    obj->targetY = owner->part->targetY;
    obj->targetZ = owner->part->targetH;
    ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    set_slot_value(0x81, -1);
    obj->state = (void (*)(struct Actor *))arm_callbacks_then_countdown;
}

// Flight step for a flying object: move it by its speed, pull its height down
// (gravity), and release it once it leaves the camera's visible area.
void fly_step_cull(struct Actor *obj)
{
    s32 camPos[3];
    s32 coord;

    obj->posX = obj->baseX + obj->dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;
    coord = obj->posX;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    camPos[0] = coord >> 8;
    coord = obj->posY;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    camPos[1] = coord >> 8;
    coord = obj->posZ;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    camPos[2] = coord >> 8;
    offset_three_words_camera(&camPos[0], &camPos[1], &camPos[2], 0);
    if (camPos[1] > 0x110)
    {
        obj_release((struct PoolObj *)obj);
    }
    else if (camPos[0] < -16)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Slides the object 8 units left per frame (dx), converts its position to screen pixels
   (rounding negatives up before the shift by 8), and releases it once it is past the left edge. */
void slide_left_cull(struct Actor *obj)
{
    s32 screen[3];
    s32 pos;

    obj->dx -= 8;
    pos = obj->baseX + obj->dx;
    obj->posX = pos;
    if (pos < 0)
    {
        pos += 0xFF;
    }
    screen[0] = pos >> 8;
    pos = obj->posY;
    if (pos < 0)
    {
        pos += 0xFF;
    }
    screen[1] = pos >> 8;
    pos = obj->posZ;
    if (pos < 0)
    {
        pos += 0xFF;
    }
    screen[2] = pos >> 8;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    if (screen[0] < -16)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Starts the object moving 0x3000 to the right of its owner's part target at a speed of 0x200,
 * switches it to sprite action 2, sets slot 0x81 to -1, and waits in arm_timed_motion_art6. */
void start_move_3000(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    obj->targetX = owner->part->targetX + 0x3000;
    obj->targetY = owner->part->targetY;
    obj->targetZ = owner->part->targetH;
    ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    set_slot_value(0x81, -1);
    obj->state = (void (*)(struct Actor *))arm_timed_motion_art6;
}

/* Sets the object's height from its part's target, then steps it at speed 0x300 toward its
   owner's position relative to the object's base. It then plays sprite action 2, joins the
   default object list and moves on to approach_target. */
void move_toward_owner(struct Actor *obj)
{
    struct ActorPart *part = obj->part;
    struct Actor *owner = obj->owner;

    obj->posZ = part->targetH;
    move_step(&obj->dx, &obj->dy, &obj->dh, owner->posX - obj->baseX, owner->posY - obj->baseY,
              owner->posZ - obj->baseZ, 0x300);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj_list_push_default((struct SpriteObj *)obj);
    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))approach_target;
}

/* Clears the object's state for good: with no state set, the object's per-frame step does nothing. */
void state_clear_0808a8c8(struct Actor *obj)
{
    obj->state = 0;
}

/* Idle state, the second copy: does nothing each frame, so the object stays put until its next state is set. */
void noop_state_b(struct Actor *obj)
{
}

/* Adds the object to the default object list and sets its state to noop_state (it does nothing until the next state is set). */
void prep_idle(struct Actor *obj)
{
    obj_list_push_default((struct SpriteObj *)obj);
    obj->state = (void (*)(struct Actor *))noop_state;
}

/* For the index-zero object: sets the timer to 30, starts sprite action 3 with no timed motion, and saves setup_motion_with_callbacks as the next state. */
void arm_timed_motion_art3(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x1E;
        motion_timed(obj, 3, 0);
        obj->savedState = (void (*)(struct Actor *))setup_motion_with_callbacks;
    }
}

/* Arms the actor's three callbacks (link, part lookup, link-slot lookup) and then starts its jump,
 * but only for actor index 0: it puts the actor on the active list, sets a zero-duration timed motion
 * (action 3), and leaves prepare_jump as the next state. */
void arm_callbacks_then_jump(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))link_pair_81;
        obj->handler5C = (void (*)(struct Actor *))find_part_81;
        obj->handler60 = (void (*)(struct Actor *))find_link_slot_81;
        obj->timer = obj->param9C;
        motion_timed(obj, 3, 0);
        obj->savedState = (void (*)(struct Actor *))prepare_jump;
    }
}

/* Once the object is at its place (index 0): pushes it to the default object list, installs the link,
   part and link-slot handlers (each stops song 0x81), starts a 3-step timed motion with the object's
   param9C as its timer, and moves on to begin_countdown. */
void arm_callbacks_then_countdown(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))link_pair_81;
        obj->handler5C = (void (*)(struct Actor *))find_part_81;
        obj->handler60 = (void (*)(struct Actor *))find_link_slot_81;
        obj->timer = obj->param9C;
        motion_timed(obj, 3, 0);
        obj->savedState = (void (*)(struct Actor *))(void (*)(struct Actor *))begin_countdown;
    }
}

/* Stops song 0x81, then looks up the link slot for obj with lookup_link_slot. */
u32 find_link_slot_81(struct Actor *obj, struct Actor *a, u32 b)
{
    sound_stop_song(0x81);
    return ((u32 (*)(struct Actor *, struct Actor *, u32))lookup_link_slot)(obj, a, b);
}

/* Stops song 0x81, then looks up obj's part for a and b through lookup_part. */
u32 find_part_81(struct Actor *obj, struct Actor *a, u32 b)
{
    sound_stop_song(0x81);
    return lookup_part(obj, a, b);
}

/* Stops song 0x81, then links the object with its partner (partner_link_update). Used as an object callback. */
u32 link_pair_81(struct Actor *obj, struct PartnerObj *a, u32 b)
{
    sound_stop_song(0x81);
    return partner_link_update((struct PartnerObj *)obj, a, b);
}

/* For index-0 actors: plays sprite action 6 and arms a 24-frame timer. When the timer runs out
 * (timed_motion_done), the actor goes to setup_motion_from_owner. */
void arm_timed_motion_art6(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x18;
        motion_timed(obj, 6, 0);
        obj->savedState = (void (*)(struct Actor *))(void (*)(struct Actor *))setup_motion_from_owner;
    }
}

/* Idle state: does nothing each frame. An object parks here until its next state is set. */
void noop_state(struct Actor *obj)
{
}

/* Readies the object's jump: its target becomes an offset of 0x3400 (8.8) from its owner's part target,
   at the owner's Y and the object's base height. The motion runs for paramA0 frames, the object takes action 4,
   and the jump itself begins in start_jump. */
void prepare_jump(struct Actor *obj)
{
    struct Actor *owner = obj->owner;

    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))start_jump;
    obj->targetX = owner->part->targetX + 0x3400;
    obj->targetY = owner->part->targetY;
    obj->targetZ = obj->baseZ;
    ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = obj->paramA0 << 8;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
    obj->sprite->flags.bits.mode = 0;
    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))start_jump;
}
