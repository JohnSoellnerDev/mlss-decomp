/* Reset, frame shift and target probe for the pair's sub-parts, and the A1/B2 state step. */

#include "global.h"
#include "struct/room.h"
#include "struct/lo3_bits.h"
#include "struct/bits12.h"
#include "struct/pair_vt_slot.h"
#include "struct/bit1.h"
#include "struct/bits246.h"
#include "structs.h"
#include "field/map_loader.h"
#include "field/obj_motion.h"
#include "field/pair_setup.h"
#include "hero/hero_follow.h"
#include "scene/scene_modes.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"
#include "struct/pair_vtbl.h"
#include "globals.h"
#include "struct/field_obj.h"

struct Lo3BitsU
{
    u32 lo3 : 3;
    u32 rest : 5;
} __attribute__((packed));

/* PairSub's flag bytes seen as bitfields. */
struct PairPartBits
{
    u8 filler0[0x24];
    struct Lo3BitsP cell24;
    u8 filler25[0x4C - 0x25];
    struct Lo3BitsP prevCell4C; /* cell24 of the previous state slot */
    u8 filler4D[0x20D - 0x4D];
    struct Bits8P flags20D;
    u8 filler20E;
    struct Bits8P flags20F;
    struct Bits8P flags210;
    u8 filler211[0x214 - 0x211];
    struct Lo3BitsP state214;
    u8 filler215[0x2B6 - 0x215];
    struct Bits8P flags2B6;
};

#define PART_BITS(p) ((struct PairPartBits *)(p))

struct PairFlags2B8
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

static inline void set_bit1_26A(struct Room *obj, u32 v)
{
    ((struct Bit1 *)&obj->slotUse.bytes[0])->b1 = v;
}

/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct Room *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((which & 2) != 0)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

/* Resets the pair object's two sub-objects (subA and subB) to their starting animations, ids, flags and
 * positions, and clears the pair's own state. */
void reset_sub_pair(struct Room *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    {
        u8 *sub1Frames = (u8 *)obj->subB->u.bro.slot;
        ((u8 *)obj->subA->u.bro.slot)[0] = 0x13;
        sub1Frames[0] = 0x13;
    }
    {
        struct FieldObj *sub1 = obj->subB;
        obj->subA->action = 0xA1;
        sub1->action = 0xA1;
    }
    {
        struct FieldObj *sub1 = obj->subB;
        ((struct Bits8 *)&obj->subA->u.bro.flags.bytes.b358)->b3 = 1;
        ((struct Bits8 *)&sub1->u.bro.flags.bytes.b358)->b3 = 1;
    }
    {
        struct FieldObj *sub1 = obj->subB;
        ((struct Lo3Bits *)&obj->subA->flags.bytes.b214)->lo3 = 1;
        ((struct Lo3Bits *)&sub1->flags.bytes.b214)->lo3 = 1;
    }
    obj_set_id((struct FieldObj *)obj->subB, 0x1037);
    obj_set_id((struct FieldObj *)obj->subA, 0x104F);
    obj_refresh_anim_state((struct FieldObj *)obj->subB, 1, 1, -1);
    obj_refresh_anim_state((struct FieldObj *)obj->subA, 1, 2, -1);
    {
        struct FieldObj *sub1 = obj->subB;
        obj->subA->flags.bits.stoppedByTiles = 0;
        sub1->flags.bits.stoppedByTiles = 0;
    }
    obj->subA->speedX = 0x99;
    obj->subA->speedY = 0;
    obj->subA->cellX = obj->subA->cellY = obj->subB->cellX = obj->subB->cellY = -1;
    *(u32 *)&obj->subB->flags.bytes.b214 = (*(u32 *)&obj->subB->flags.bytes.b214 & 0xFFFE1FFF) | 0x1C000;
    obj->timer26E = 0;
    obj->field264 = 0;
    obj->field268 = 0;
    obj->field261 = 0;
    ((struct Bits8 *)&obj->slotUse.bytes[0])->b2 = 0;
    *(u32 *)&obj->flags208 = (*(u32 *)&obj->flags208 & 0xFFFE7FFF) | 0x10000;
    obj->state246.bits.mode = 7;
    set_slot_value(0x59, -1);
}

/* Sets the pair into its shifted-frame pose: updates facing and advances the pair, sets frame 0x12 and state
 * 0xA0 on both sub-parts, sets flag bit 3 on each, moves their frames 0x10/0x11 up to 0x12/0x15 and clears
 * the old slots, then sets the pair's mode bits. */
void shift_sub_pair_frames(struct Room *obj)
{
    struct FieldObj **partA;
    struct FieldObj **partB;
    u8 *flags;
    u8 *framesA;
    u8 *framesB;
    u8 zero;

    flags = &obj->flags208;
    *flags |= 0x10;
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 3);
    partB = &obj->subB;
    framesB = ((u8 *)(*partB)->u.bro.slot);
    partA = &obj->subA;
    framesA = ((u8 *)(*partA)->u.bro.slot);
    framesA[0] = 0x12;
    framesB[0] = 0x12;
    {
        struct FieldObj *part = *partB;
        zero = 0;
        (*partA)->action = 0xA0;
        part->action = 0xA0;
    }
    {
        struct FieldObj *part = *partB;
        ((struct Bits8 *)&(*partA)->u.bro.flags.bytes.b358)->b3 = 1;
        ((struct Bits8 *)&part->u.bro.flags.bytes.b358)->b3 = 1;
    }
    ((u8 *)(*partA)->u.bro.slot)[0x12] = ((u8 *)(*partA)->u.bro.slot)[0x10];
    ((u8 *)(*partA)->u.bro.slot)[0x10] = zero;
    ((u8 *)(*partB)->u.bro.slot)[0x15] = ((u8 *)(*partB)->u.bro.slot)[0x11];
    ((u8 *)(*partB)->u.bro.slot)[0x11] = zero;

    ((struct Bit1 *)flags)->bit0 = 0;
    *(u32 *)flags = (*(u32 *)flags & 0xFFFE7FFF) | 0x10000;
    obj->state246.bits.mode = 7;
}

/* Sends the pair's first sub toward the target entry its entryIdx picks: both subs get state4 0xA8, the first
   sub moves to that entry's position (whole pixels, speed 0x200), flags26A bit 1 takes flag, and flags20B bit 7
   is set. */
void probe_sub_pair_target(struct Room *obj, u8 flag)
{
    struct FieldObj *sub0;
    struct FieldObj *sub1;
    struct PairEntry *entry;
    u8 *base;
    u32 flags20B;
    s32 entryOffset;
    s32 targetX;
    s32 targetY;

    sub1 = obj->subB;
    obj->subA->action = 0xA8;
    sub1->action = 0xA8;
    sub0 = obj->subA;
    entryOffset = (sub0->u.bro.contact.byte << 25) >> 23;
    base = (u8 *)obj + 0x28;
    entry = *(struct PairEntry **)(base + entryOffset);
    targetX = entry->posX / 0x100;
    targetY = entry->posY / 0x100;
    contacts_obj_start_move((struct MoveObj *)sub0, 1, 0, targetX, targetY, 0, 0x200);
    set_bit1_26A(obj, flag);
    flags20B = obj->flags20B;
    obj->flags20B = flags20B | 0x80;
}

/* Resets a pair of sub-parts (subA and subB) for a new start: clears their frame and state
   flags, sets their speed and parked positions, and gives them their object ids before the pair
   is anchored to obj again (follow_anchor). */
void clear_sub_pair(struct Room *obj)
{
    struct FieldObj **subA;
    struct FieldObj **subB;
    struct FieldObj *partA;
    u8 *flags;
    u8 *frameA;
    u8 *frameB;
    u16 zero;

    flags = &obj->flags208;
    ((struct Bits8 *)flags)->b4 = 0;
    subB = &obj->subB;
    frameB = ((u8 *)(*subB)->u.bro.slot);
    subA = &obj->subA;
    frameA = ((u8 *)(*subA)->u.bro.slot);
    zero = 0;
    frameA[0] = zero;
    frameB[0] = zero;
    {
        struct FieldObj *partB = *subB;
        (*subA)->action = zero;
        partB->action = zero;
    }
    {
        struct FieldObj *partB = *subB;
        ((struct Bits8 *)&(*subA)->u.bro.touch.bytes.b351)->b6 = 0;
        ((struct Bits8 *)&partB->u.bro.touch.bytes.b351)->b6 = 0;
    }
    {
        struct FieldObj *partB = *subB;
        ((struct Bits8 *)&(*subA)->u.bro.flags.bytes.b358)->b3 = 0;
        ((struct Bits8 *)&partB->u.bro.flags.bytes.b358)->b3 = 0;
    }
    {
        struct FieldObj *partB = *subB;
        ((struct Bits8 *)(union PairSubFlags210Byte *)&(*subA)->flags.bytes.b210)->b3 = 1;
        ((struct Bits8 *)(union PairSubFlags210Byte *)&partB->flags.bytes.b210)->b3 = 1;
    }
    {
        struct FieldObj *partB = *subB;
        (*subA)->flags.bits.airborne = 0;
        partB->flags.bits.airborne = 0;
    }
    partA = *subA;
    partA->moveSpeed = obj->move100;
    partA->walkSpeed = obj->move100;
    *flags |= 1;
    ((struct Lo3Bits *)&(*subB)->flags.bytes.b214)->lo3 = 3;
    ((struct Lo3Bits *)&(*subA)->flags.bytes.b214)->lo3 = 3;
    *(u32 *)flags &= 0xFFFE7FFF;
    obj->state246.bits.mode = 0;

    ((u8 *)(*subA)->u.bro.slot)[0x10] = ((u8 *)(*subA)->u.bro.slot)[0x12];
    ((u8 *)(*subA)->u.bro.slot)[0x12] = 0xFF;
    ((u8 *)(*subB)->u.bro.slot)[0x11] = ((u8 *)(*subB)->u.bro.slot)[0x15];
    ((u8 *)(*subB)->u.bro.slot)[0x15] = zero - 1;
    obj_set_id((struct FieldObj *)(*subB), 0x1001);
    obj_set_id((struct FieldObj *)(*subA), 0x1002);
    follow_anchor(obj, 1);
}

extern s8 gCellStepTable[];
extern u16 gCellPatternKeyTable[];
extern u16 gCellSpeedKeyTable[];
extern u16 gCellPatternByKey[];
u8 try_engage_pair(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);

void pair_state_a1_b2_step(struct Room *obj)
{
    s32 i;
    s32 saved18;
    s32 oldTurn;
    u8 f;
    u8 one;

    if (*((u8 *)obj->subB->u.bro.slot) == 0x12)
    {
        if (obj->subB->jumpFrame < 0)
            goto L_adv;
        ((struct PairVtbl *)((u8 *)obj->subB->klass))
            ->step38.fn((u8 *)obj->subB + ((struct PairVtbl *)((u8 *)obj->subB->klass))->step38.offset, 1);
        goto L_adv;
    }

    if (obj->phase12A != 0 && (obj->flags2B8 & 0x10) != 0)
    {
        obj->subA->flags.bits.stoppedByTiles = 0;
        advance_obj_motion((struct FieldObj *)obj->subA, (struct ShapeRef **)((u8 *)obj + 0x28));
        obj_advance_motion((struct FieldObj *)obj->subA);
        ((struct PairFlags2B8 *)&obj->flags2B8)->bit4 = obj_flags_2b5_07_set((struct FieldObj *)obj->subA);
        if (((struct PairFlags2B8 *)&obj->flags2B8)->bit4 == 0)
        {
            obj->subA->flags.bits.stoppedByTiles = 1;
            obj->subA->flags.bits.unk20D_6 = 1;
            obj->subA->flags.bits.airborne = 0;
            PART_BITS(obj->subB)->flags20F.b2 = PART_BITS(obj->subA)->flags20F.b2 = 1;
        }
    }

    if (obj->phase12A < 2)
        goto L_post;

    switch ((s16)(obj->subB->action - 0xA1))
    {
    case 0:
        child_forward_obj_step_motion(obj->subA, (struct CtObj **)((u8 *)obj + 0x28));
        obj->timer26E += obj->subA->speedX;
        if (obj->timer26E <= 0x1FFF)
            goto L_post;
        PART_BITS(obj->subB)->flags20D.b3 = PART_BITS(obj->subA)->flags20D.b3 = 1;
        PART_BITS(obj->subB)->flags20D.b5 = PART_BITS(obj->subA)->flags20D.b5 = 1;
        PART_BITS(obj->subB)->flags210.b3 = PART_BITS(obj->subA)->flags210.b3 = 0;
        obj->subA->moveSpeed = obj->subA->walkSpeed = 0;
        obj->subB->action = obj->subA->action = 0xA2;
        ((struct PairVtbl *)((u8 *)obj->subB->klass))
            ->step38.fn((u8 *)obj->subB + ((struct PairVtbl *)((u8 *)obj->subB->klass))->step38.offset, 1);
        ((struct Bits12 *)((u8 *)((struct PairSprite *)obj->subB->sprite) + 0x12))->b12 = 1;
        obj->timer26E = 0;
        goto L_post;

    case 1:
        if ((((u8 *)((struct PairSprite *)obj->subA->sprite))[0x12] & 8) == 0)
            goto L_post;
        obj->subB->action = obj->subA->action = 0xA3;
        ((struct PairVtbl *)((u8 *)obj->subB->klass))
            ->step38.fn((u8 *)obj->subB + ((struct PairVtbl *)((u8 *)obj->subB->klass))->step38.offset, 1);
        ((struct Bits12 *)((u8 *)((struct PairSprite *)obj->subB->sprite) + 0x12))->b12 = 1;
        set_slot_value(0x58, -1);
        goto L_post;

    case 2:
        if ((((u8 *)((struct PairSprite *)obj->subA->sprite))[0x12] & 8) == 0)
            goto L_post;
        obj_set_id((struct FieldObj *)obj->subB, 0x1038);
        obj_set_id((struct FieldObj *)obj->subA, 0x1050);
        PART_BITS(obj->subB)->flags20D.b5 = PART_BITS(obj->subA)->flags20D.b5 = 0;
        obj->subB->action = obj->subA->action = 0xA4;
        /* fall through */
    case 3:
        if (obj->phase12A == 2)
        {
            if (obj->subA->zOffset == 0 && obj_test_mode(obj, 0))
            {
                if ((obj->slotUse.bytes[0] & 4) != 0)
                {
                    obj_init_motion((struct FieldObj *)obj->subA, 0x200, 0x3F, obj->subA->moveSpeed);
                    ((struct Bits8 *)&obj->slotUse.bytes[0])->b3 = 1;
                }
                else
                {
                    obj_init_motion((struct FieldObj *)obj->subA, 0x3F8, 0x3F, obj->subA->moveSpeed);
                    ((struct Bits8 *)&obj->slotUse.bytes[0])->b3 = 0;
                }
                set_slot_value(0x2B, -1);
            }
            if (obj_test_mode(obj, 4) || obj_test_mode(obj, 1))
                reset_slot_50(obj);
        }
        if (obj->subA->jumpFrame != -1)
            obj->subB->action = obj->subA->action = 0xA5;
        /* fall through */
    case 4:
    case 5:
    case 6:
        if ((s16)obj->subB->action == 0xA7)
        {
            s32 spd = obj->subA->moveSpeed;
            s32 slowed;

            if (((struct Lo3BitsU *)(struct DirByte *)&obj->subA->touch)->lo3 == (obj->subA->heading >> 5))
                slowed = spd - 0xC;
            else
                slowed = spd - 0x80;
            obj->subA->moveSpeed = slowed;
            if (obj->subA->moveSpeed < 0)
                obj->subA->moveSpeed = 0;
        }
        if (obj->timer26E > 0)
            obj->timer26E--;
        if (obj->phase12A != 2)
            goto L_668;
        if ((obj->subA->move.bytes.b2B5 & 0xF) != 0)
            goto L_668;
        if (obj->timer26E != 0)
            goto L_54e;
        if (obj->subA->moveSpeed <= 0x18)
            goto L_54e;
        if ((s16)obj->subA->action == 0xA4)
        {
            u16 *row = &gCellPatternKeyTable[obj->subA->touch.bits.dir * 4];
            s32 j;

            for (j = 0; j < 4; j++, row++)
            {
                if ((*obj->keys & 0xF0) == *row)
                {
                    ((struct Lo3BitsU *)(struct DirByte *)&obj->subA->touch)->lo3 += gCellStepTable[j] / 32;
                    break;
                }
            }
            goto L_54e;
        }
        if ((u16)(obj->subA->action - 0xA5) <= 1)
        {
            u8 dirv = *(gNibbleDirTable + ((*obj->keys & 0xF0) >> 4));

            if (dirv != 0xFF)
                obj->subA->touch.bits.dir = dirv >> 5;
        }
    L_54e:
        if ((s16)obj->subA->action == 0xA4 && (s8)obj->field261 == 0)
            obj->subA->heading = *(u8 *)(struct DirByte *)&obj->subA->touch << 5;
        ((struct Bits8 *)&obj->slotUse.bytes[0])->b2 = 0;
        if (obj->subA->moveSpeed > 0xFF && (s8)obj->field261 == 0)
        {
            u16 *row = &gCellSpeedKeyTable[obj->subA->touch.bits.dir * 3];
            s32 j;

            for (j = 0; j < 3; j++, row++)
            {
                if ((*obj->keys & 0xF0) == *row)
                {
                    ((struct Bits8 *)&obj->slotUse.bytes[0])->b2 = 1;
                    obj->subA->moveSpeed -= 12;
                    if (obj->subA->moveSpeed <= 0xFF)
                        obj->subA->moveSpeed = 0x100;
                    break;
                }
            }
        }
        if ((s16)obj->subA->action != 0xA4)
            goto L_668;
        if ((obj->slotUse.bytes[0] & 4) != 0)
            goto L_668;
        obj->subA->moveSpeed += 0x19;
        if (obj->subA->moveSpeed > 0x300)
            obj->subA->moveSpeed = 0x300;
    L_668:
        if ((s8)obj->field261 == 0)
            goto L_7ca;
        obj->field268 = arc_tan2(obj->subA->moveSpeed, 0x1D);
        if ((s8)obj->field261 < 0)
            obj->field268 = -obj->field268;
        oldTurn = obj->field264;
        obj->field264 = oldTurn + (s16)obj->field268;
        obj->subA->heading = obj->field260 + (s32)obj->field264 / 256;
        if ((s8)obj->field261 > 0)
        {
            if (oldTurn <= 0x1554)
            {
                if ((s32)obj->field264 > 0x1554)
                    PART_BITS(obj->subA)->cell24.lo3 = obj->field260 / 32 + 1;
            }
            else if (oldTurn <= 0x3554 && (s32)obj->field264 > 0x3554)
                PART_BITS(obj->subA)->cell24.lo3 = obj->field260 / 32 + 2;
        }
        else
        {
            if (oldTurn > -0x1555)
            {
                if ((s32)obj->field264 <= -0x1555)
                    PART_BITS(obj->subA)->cell24.lo3 = obj->field260 / 32 - 1;
            }
            else if (oldTurn > -0x3555 && (s32)obj->field264 <= -0x3555)
                PART_BITS(obj->subA)->cell24.lo3 = obj->field260 / 32 - 2;
        }
        if ((s8)obj->field261 > 0 && ((s8)obj->field261 << 8) <= (s32)obj->field264)
            goto L_788;
        if ((s8)obj->field261 < 0 && ((s8)obj->field261 << 8) >= (s32)obj->field264)
            goto L_788;
        goto L_7ca;
    L_788:
        obj->subA->heading = obj->field260 + obj->field261;
        PART_BITS(obj->subA)->cell24.lo3 = obj->subA->heading >> 5;
        obj->field261 = 0;
        obj->field268 = 0;
        obj->field264 = 0;
    L_7ca:
        obj->subA->speedX = obj->subA->moveSpeed * gSineTable[obj->subA->heading] / 0x4000;
        obj->subA->speedY = -obj->subA->moveSpeed * gCosineTable[obj->subA->heading] / 0x4000;
        child_forward_obj_step_motion(obj->subA, (struct CtObj **)((u8 *)obj + 0x28));
        switch ((s16)obj->subB->action)
        {
        case 0xA5:
            if (obj->subA->speedZ < 0)
                obj->subB->action = obj->subA->action = 0xA6;
            break;
        case 0xA6:
            if (obj->subA->jumpFrame == -1)
            {
                obj->subB->action = obj->subA->action = 0xA7;
                set_slot_value(0x57, -1);
            }
            else if (obj->subA->speedZ > 0)
                obj->subB->action = obj->subA->action = 0xA5;
            break;
        case 0xA7:
            if (((u8 *)((struct PairSprite *)obj->subA->sprite))[0x12] & 8)
                obj->subB->action = obj->subA->action = 0xA4;
            else if (obj->subA->speedZ > 0)
                obj->subB->action = obj->subA->action = 0xA5;
            break;
        }
        if ((s16)obj->subA->action == obj->subA->prev.action &&
            PART_BITS(obj->subA)->cell24.lo3 == PART_BITS(obj->subA)->prevCell4C.lo3)
            goto L_post;
        ((struct PairVtbl *)((u8 *)obj->subA->klass))
            ->step38.fn((u8 *)obj->subA + ((struct PairVtbl *)((u8 *)obj->subA->klass))->step38.offset, 1);
        ((struct PairVtbl *)((u8 *)obj->subB->klass))
            ->step38.fn((u8 *)obj->subB + ((struct PairVtbl *)((u8 *)obj->subB->klass))->step38.offset, 1);
        if ((s16)obj->subA->action != 0xA7)
            goto L_post;
        ((struct Bits12 *)((u8 *)((struct PairSprite *)obj->subA->sprite) + 0x12))->b12 = 1;
        ((struct Bits12 *)((u8 *)((struct PairSprite *)obj->subB->sprite) + 0x12))->b12 = 1;
        goto L_post;

    case 7:
        advance_obj_motion((struct FieldObj *)obj->subA, (struct ShapeRef **)((u8 *)obj + 0x28));
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subA))
            goto L_post;
        obj->timer26E = 0x3C;
        obj->subB->action = obj->subA->action = 0xA9;
        goto L_post;

    case 8:
        if ((obj->timer26E % 2) == 0)
            obj->subA->touch.bits.dir += 1;
        if (obj->timer26E > 0)
            obj->timer26E--;
        if (obj->timer26E != 0)
            goto L_post;
        obj->subB->action = obj->subA->action = 0xAA;
        obj_set_id((struct FieldObj *)obj->subB, 0x1039);
        obj_set_id((struct FieldObj *)obj->subA, 0x1051);
        obj_refresh_anim_state((struct FieldObj *)obj->subB, 1, -1, -1);
        obj_refresh_anim_state((struct FieldObj *)obj->subA, 1, -1, -1);
        ((struct Bits12 *)((u8 *)((struct PairSprite *)obj->subB->sprite) + 0x12))->b12 = 1;
        ((struct Bits12 *)((u8 *)((struct PairSprite *)obj->subA->sprite) + 0x12))->b12 = 1;
        goto L_post;

    case 9:
        if (((u8 *)((struct PairSprite *)obj->subA->sprite))[0x12] & 8)
        {
            obj_set_sprite_link((struct FieldObj *)obj->subA, 0);
            obj_set_active((struct FieldObj *)obj->subA, 0);
        }
        if (((u8 *)((struct PairSprite *)obj->subB->sprite))[0x12] & 8)
        {
            obj_set_sprite_link((struct FieldObj *)obj->subB, 0);
            obj_set_active((struct FieldObj *)obj->subB, 0);
        }
        if (obj->subA->flags.bytes.b20F & 2)
            goto L_post;
        if (obj->subB->flags.bytes.b20F & 2)
            goto L_post;
        if ((obj->slotUse.bytes[0] & 2) == 0)
            goto L_post;
        {
            u16 *p = gCellPatternByKey;

            while (*p != obj->room)
                p += 8;
            *(u8 **)((u8 *)obj + 0xE4) = (u8 *)p + 4;
        }
        clear_sub_pair(obj);
        set_object_mode(obj, 2, 0x10, 0, 0xFFFF, 0xFFFF);
        ((struct Bits8 *)&obj->subA->u.bro.touch.bytes.b351)->b6 = 1;
        ((struct Bits8 *)&obj->subB->u.bro.touch.bytes.b351)->b6 = 1;
        ((struct Bits8 *)&obj->flags20B)->b7 = 0;
        obj->phase12A = 8;
        goto L_post;

    case 10:
        if (obj->timer26E > 0xFFF)
        {
            obj->subA->moveSpeed -= 8;
            if (obj->subA->moveSpeed <= 7)
                obj->subA->moveSpeed = 8;
            obj->subA->speedX = obj->subA->moveSpeed * gSineTable[obj->subA->heading] / 0x4000;
            obj->subA->speedY = -obj->subA->moveSpeed * gCosineTable[obj->subA->heading] / 0x4000;
        }
        obj->timer26E += obj->subA->moveSpeed;
        child_forward_obj_step_motion(obj->subA, (struct CtObj **)((u8 *)obj + 0x28));
        if (obj->timer26E > 0x4FFF)
        {
            PART_BITS(obj->subB)->flags210.b3 = PART_BITS(obj->subA)->flags210.b3 = 1;
            PART_BITS(obj->subB)->flags20D.b5 = PART_BITS(obj->subA)->flags20D.b5 = 0;
            ((struct Lo3Bits *)&obj->subA->flags.bytes.b214)->lo3 = 3;
            obj_set_id((struct FieldObj *)obj->subB, 0x1001);
            contacts_obj_start_move((struct MoveObj *)obj->subB, 2, 1,
                                    -(gSineTable[obj->subA->heading] * 24) / 0x4000,
                                    gCosineTable[obj->subA->heading] * 24 / 0x4000, 0, 0x19);
            obj_set_move((struct FieldObj *)obj->subB, 1, 0x20);
            obj->subB->action = obj->subA->action = 0xAC;
            ((struct PairVtbl *)((u8 *)obj->subB->klass))
                ->step38.fn((u8 *)obj->subB + ((struct PairVtbl *)((u8 *)obj->subB->klass))->step38.offset,
                            1);
            set_slot_value(0x2B, -1);
        }
        goto L_post;

    case 11:
        if (obj->subB->speedZ >= 0)
            goto L_bd3e;
        obj->subB->action = obj->subA->action = 0xAD;
        ((struct PairVtbl *)((u8 *)obj->subB->klass))
            ->step38.fn((u8 *)obj->subB + ((struct PairVtbl *)((u8 *)obj->subB->klass))->step38.offset, 1);
        /* fall through */
    case 12:
    L_bd3e:
        advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)((u8 *)obj + 0x28));
        obj_advance_motion((struct FieldObj *)obj->subB);
        update_linked_pos(obj->subB, (void **)((u8 *)obj + 0x28), 0, 0);
        if (obj->subB->jumpFrame != -1)
            goto L_post;
        obj_finish_move_step((struct FieldObj *)obj->subB);
        obj->subB->heading = *(u8 *)(struct DirByte *)&obj->subB->touch << 5;
        ((struct Lo3Bits *)&obj->subB->flags.bytes.b214)->lo3 = 3;
        ((struct Lo3Bits *)&obj->subA->flags.bytes.b214)->lo3 = 1;
        obj->subB->action = obj->subA->action = 0xAE;
        ((struct PairVtbl *)((u8 *)obj->subA->klass))
            ->step38.fn((u8 *)obj->subA + ((struct PairVtbl *)((u8 *)obj->subA->klass))->step38.offset, 1);
        ((struct Bits12 *)((u8 *)((struct PairSprite *)obj->subA->sprite) + 0x12))->b12 = 1;
        goto L_post;

    case 13:
        if ((((u8 *)((struct PairSprite *)obj->subA->sprite))[0x12] & 8) == 0)
            goto L_post;
        ((struct Lo3Bits *)&obj->subB->flags.bytes.b214)->lo3 = 1;
        ((struct Lo3Bits *)&obj->subA->flags.bytes.b214)->lo3 = 0;
        obj->subB->action = obj->subA->action = 0xAF;
        obj_set_id((struct FieldObj *)obj->subB, 0x1038);
        ((struct PairVtbl *)((u8 *)obj->subB->klass))
            ->step38.fn((u8 *)obj->subB + ((struct PairVtbl *)((u8 *)obj->subB->klass))->step38.offset, 1);
        ((struct Bits12 *)((u8 *)((struct PairSprite *)obj->subB->sprite) + 0x12))->b12 = 1;
        goto L_post;

    case 14:
        if ((((u8 *)((struct PairSprite *)obj->subB->sprite))[0x12] & 8) == 0)
            goto L_post;
        ((struct Lo3Bits *)&obj->subB->flags.bytes.b214)->lo3 = 1;
        ((struct Lo3Bits *)&obj->subA->flags.bytes.b214)->lo3 = 1;
        obj->subB->action = obj->subA->action = 0xB0;
        ((struct PairVtbl *)((u8 *)obj->subB->klass))
            ->step38.fn((u8 *)obj->subB + ((struct PairVtbl *)((u8 *)obj->subB->klass))->step38.offset, 1);
        ((struct PairVtbl *)((u8 *)obj->subA->klass))
            ->step38.fn((u8 *)obj->subA + ((struct PairVtbl *)((u8 *)obj->subA->klass))->step38.offset, 1);
        ((struct Bits12 *)((u8 *)((struct PairSprite *)obj->subA->sprite) + 0x12))->b12 = 1;
        set_slot_value(0xD7, -1);
        goto L_post;

    case 15:
        if ((((u8 *)((struct PairSprite *)obj->subA->sprite))[0x12] & 8) == 0)
            goto L_post;
        ((struct Lo3Bits *)&obj->subB->flags.bytes.b214)->lo3 = 3;
        ((struct Lo3Bits *)&obj->subA->flags.bytes.b214)->lo3 = 3;
        obj->subA->touch.bits.dir += 4;
        obj->subA->heading = *(u8 *)(struct DirByte *)&obj->subA->touch << 5;
        obj_set_id((struct FieldObj *)obj->subB, 0x1001);
        obj_set_id((struct FieldObj *)obj->subA, 0x1002);
        sound_stop_song(0xD7);
        {
            s32 px = obj->subA->posX;
            s32 py = obj->subA->posY;
            u8 dir = (obj->subA->touch.bits.dir ^ 4) << 5;
            s32 spd = obj->speed240;

            px += gSineTable[dir] * spd / 0x4000;
            py -= gCosineTable[dir] * spd / 0x4000;
            contacts_obj_start_move((struct MoveObj *)obj->subB, 1, 0, px / 256, py / 256, 0,
                                    obj->subB->moveSpeed);
        }
        {
            struct PairPartBits *bits = PART_BITS(obj->subB);

            bits->flags2B6.b7 = 1;
            bits->flags2B6.b6 = 1;
        }
        ((struct Bits8 *)&obj->subA->u.bro.touch.bytes.b351)->b6 = 1;
        obj->subA->speedX = obj->subA->speedY = 0;
        obj->subB->action = obj->subA->action = 0xB1;
        goto L_post;

    case 16:
        advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)((u8 *)obj + 0x28));
        obj_advance_motion((struct FieldObj *)obj->subB);
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB))
            goto L_post;
        obj_finish_move_step((struct FieldObj *)obj->subB);
        clear_sub_pair(obj);
        return;

    case 17:
    default:
        goto L_post;
    }

L_post:
    if (!(obj->phase12A <= 2 || obj->phase12A == 7 || obj->phase12A == 0xB))
        goto L_3b4;
    if ((obj->flags2B8 & 0x10) != 0)
        goto L_3b4;
    if ((s16)obj->subB->action <= 0xA3)
        goto L_3b4;
    if ((s16)obj->subB->action > 0xA7)
        goto L_3b4;
    saved18 = obj->subA->zOffset;
    obj->subA->zOffset = 0;
    {
        struct PairVtSlot *slot = &((struct PairVtbl *)((u8 *)obj->subA->klass))->step68;

        f = slot->fn((u8 *)obj->subA + slot->offset);
    }
    obj->subA->zOffset = saved18;
    if ((s16)obj->subB->action == 0xA4 && f != 0)
    {
        if (((obj->subA->touch.bits.dir ^ 1) & 1) != 0)
        {
            if (((f >> (obj->subA->touch.bits.dir >> 1)) & 1) != 0)
            {
                s32 ok;

                if (obj->subA->touch.bits.dir == 0 || obj->subA->touch.bits.dir == 6 ||
                    obj->subA->touch.bits.dir == 2)
                {
                    s32 nx, ny;
                    s32 px = obj->subA->posX;

                    nx = px + (obj->subA->touch.bits.dir == 2 ? obj->subA->tileBoxWidth
                                                              : -obj->subA->tileBoxWidth) /
                                  2;
                    ny = obj->subA->posY + obj->subA->boxOfsY - obj->subA->tileBoxDepth;
                    switch ((u32)obj->subA->touch.bits.dir)
                    {
                    case 0:
                        ny -= 0x100;
                        break;
                    case 6:
                        nx -= 0x100;
                        break;
                    case 2:
                        nx += 0x100;
                        break;
                    }
                    ok = TRUE;
                    nx = (nx + 0xFF) & ~0xFF;
                    ny = (ny + 0xFF) & ~0xFF;
                    for (i = 2; i != 0; i--)
                    {
                        u8 *tile = (u8 *)tile_ptr_at(obj->map304, nx / 0x1000, ny / 0x1000);

                        if ((*tile & 0x78) != 0x10 || (obj->subA->touch.bits.dir == 0 && (*tile & 7) != 6) ||
                            (obj->subA->touch.bits.dir == 6 && (*tile & 7) != 5) ||
                            (obj->subA->touch.bits.dir == 2 && (*tile & 7) != 4))
                        {
                            ok = FALSE;
                            break;
                        }
                        if (obj->subA->touch.bits.dir == 0)
                            nx += obj->subA->tileBoxWidth;
                        else
                            ny += obj->subA->tileBoxDepth;
                    }
                }
                else
                    ok = FALSE;
                if (ok)
                {
                    obj->timer26E = 0;
                    obj->subA->heading = *(u8 *)(struct DirByte *)&obj->subA->touch << 5;
                    obj->subA->speedX = gSineTable[obj->subA->heading] * 0x200 / 0x4000;
                    obj->subA->speedY = -(gCosineTable[obj->subA->heading] * 0x200) / 0x4000;
                    obj->subA->walkSpeed = obj->subA->moveSpeed = 0x200;
                    obj->subB->action = obj->subA->action = 0xAB;
                    ((struct PairVtbl *)((u8 *)obj->subB->klass))
                        ->step38.fn((u8 *)obj->subB +
                                        ((struct PairVtbl *)((u8 *)obj->subB->klass))->step38.offset,
                                    1);
                    ((struct PairVtbl *)((u8 *)obj->subA->klass))
                        ->step38.fn((u8 *)obj->subA +
                                        ((struct PairVtbl *)((u8 *)obj->subA->klass))->step38.offset,
                                    1);
                    set_slot_value(0x8A, -1);
                }
                else
                    obj->subA->moveSpeed = 0x19;
            }
            else
                obj->subA->moveSpeed = 0x19;
        }
        else
            obj->subA->moveSpeed = 0x19;
    }
    one = 1;
    if (obj->subA->zOffset < 0)
        obj->subA->zOffset = 0;
    if ((s16)obj->subA->action == 0xA4)
        try_engage_pair(obj, obj->subA, 1, 1, one);
L_3b4:
    if ((s16)obj->subB->action > 0xAB)
        goto L_adv;
    obj->subB->posX = obj->subA->posX;
    obj->subB->posY = obj->subA->posY;
    obj->subB->posZ = obj->subA->posZ;
    obj->subB->zOffset = obj->subA->zOffset;
    PART_BITS(obj->subB)->cell24.lo3 = PART_BITS(obj->subA)->cell24.lo3;
    obj->subB->heading = obj->subA->heading;
L_adv:
    obj_advance_motion((struct FieldObj *)obj->subA);
    obj_advance_motion((struct FieldObj *)obj->subB);
}
