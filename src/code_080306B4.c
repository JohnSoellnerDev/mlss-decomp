#include "global.h"
#include "structs.h"
#include "struct/bit5.h"
#include "struct/pair_spr.h"
#include "field/obj_collision.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "system/agb_main.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_tile_collide.h"
#include "scene/entity_update.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"

struct PairSub
{
    u8 filler0[4];
    u16 state4;
    u8 filler6[0x0C - 0x06];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler18[0x24 - 0x18];
    struct DirByte dir24;
    u8 filler25;
    struct
    {
        u8 b0 : 1;
        u8 b1 : 1;
        u8 rest : 6;
    } __attribute__((packed)) bits26;
    u8 filler27[0x20D - 0x27];
    u8 flags20D;
    u8 filler20E[0x212 - 0x20E];
    u8 flags212;
    u8 filler213;
    u8 stateBits214;
    u8 filler215[0x238 - 0x215];
    u8 field238;
    u8 field239;
    u8 filler23A;
    u8 field23B;
    u8 filler23C[0x23E - 0x23C];
    u16 move23E;
    u16 move240;
    u16 ofsX242;
    u16 ofsY244;
    u8 filler246[0x260 - 0x246];
    u16 move260;
    u8 filler262[0x294 - 0x262];
    struct PairSpr *sprite;
    u8 filler298[0x351 - 0x298];
    u8 flags351;
    u8 filler352[0x354 - 0x352];
    u8 field354;
    u8 field355;
    u8 filler356[0x358 - 0x356];
    u8 flags358;
    u8 filler359;
    u8 flags35A;
};

struct PairObj
{
    u8 filler0[0x28];
    u8 *entries[0x20];
    void *slots[8];
    u8 filler0C8[0xFB - 0xC8];
    u8 flagsFB;
    u8 filler0FC[0x100 - 0xFC];
    s16 move100;
    u8 filler102[0x200 - 0x102];
    struct PairSub *subA;
    struct PairSub *subB;
    u8 flags208;
    u8 flags209;
    u8 flags20A;
    u8 select20B;
    u8 filler20C[0x246 - 0x20C];
    u8 state246;
    u8 filler247[0x248 - 0x247];
    s16 pixX;
    s16 pixY;
    u8 filler24C[0x250 - 0x24C];
    s8 step250;
    u8 filler251[0x26B - 0x251];
    u8 flags26B;
    u8 filler26C[0x26E - 0x26C];
    s16 field26E;
    u8 filler270[0x272 - 0x270];
    u16 timer272;
};

struct Bit1Clear
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct Bit3Set
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct Mid3
{
    u8 lo2 : 2;
    u8 mid3 : 3;
    u8 hi3 : 3;
} __attribute__((packed));

struct Hi3
{
    u8 lo5 : 5;
    u8 hi3 : 3;
} __attribute__((packed));

/* Byte views copied bit by bit between the two subs. */
struct PackedBit1
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
} __attribute__((packed));

struct PackedLo3
{
    u8 lo3 : 3;
    u8 rest : 5;
} __attribute__((packed));

/* An entry of a PairSub's method table (+0x338): call fn on the sub plus off. */
struct VtSlot68
{
    s16 off;
    u16 filler2;
    void (*fn)(void *);
};


enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* PairObj.flagsFB bit 2: half gravity, slower jumps */
#define PAIR_SLOW_JUMP 4
/* the gravity of a pair jump, halved by PAIR_SLOW_JUMP */
#define PAIR_JUMP_GRAVITY 0xEE

/* Facing, slot shift and animation step for A at the start of a pair state. */
static inline void pair_start_anim(struct PairObj *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    obj_shift_state_slots((struct Obj *)obj->subA);
    advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
}

/* Same start, then clears bit 1 of +0x246. */
static inline void pair_start_begin(struct PairObj *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    obj_shift_state_slots((struct Obj *)obj->subA);
    advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
    ((struct Bit1Clear *)&obj->state246)->b1 = 0;
}

extern const s8 gHopCurveHeights[];
extern const s16 gDirVectors[];
void pair_b_state_10_1c(struct PairObj *obj)
{
    s32 h;
    u16 frames;
    s32 x;
    s32 y;
    s32 dy;
    u32 dir;
    u32 turn;
    struct PairSub **pb;

    switch ((s16)(obj->subB->state4 - 0x10))
    {
    case 0:
    case 1:
    case 2:
    case 3:
    case 7:
    case 8:
    case 11:
    case 12:
        motion_obj_step_motion((struct FieldObj *)obj->subB);
        advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)((u8 *)obj + 0x28));
        if (((u8 *)obj)[0x20A] & 2)
        {
            motion_obj_step_motion((struct FieldObj *)obj->subB);
            advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)((u8 *)obj + 0x28));
        }
        break;
    case 4:
    case 5:
    case 6:
        h = gHopCurveHeights[(s8)((u8 *)obj)[0x250]] << 8;
        *(s32 *)((u8 *)obj->subB + 0x14) = *(s32 *)((u8 *)obj->subA + 0x14);
        *(s32 *)((u8 *)obj->subB + 0x18) = *(s32 *)((u8 *)obj->subA + 0x18) + h - 0x400;
        *(s16 *)((u8 *)obj->subA->sprite + 6) = h / 32;
        break;
    case 9:
    case 10:
        follow_obj_move_step((struct FollowObj *)obj, (u16 *)(*(u32 *)((u8 *)obj + 0xD0)));
        child_forward_obj_step_motion((struct Obj *)obj->subA, (struct CtObj **)((u8 *)obj + 0x28));
        break;
    }
    pair_call_entry_routine(obj, obj->subA);
    obj_advance_motion((struct FieldObj *)obj->subA);
    {
        struct VtSlot68 *slot = (struct VtSlot68 *)(*(u8 **)((u8 *)obj->subA + 0x338) + 0x68);

        slot->fn((u8 *)obj->subA + slot->off);
    }
    update_linked_pos((struct Obj *)obj->subA, (struct Obj **)((u8 *)obj + 0x28), 0, 0);
    if ((u16)(obj->subB->state4 - 0x19) <= 1)
    {
        obj->subB->bits26.b1 = obj->subA->bits26.b1;
        ((u8 *)obj->subB)[2] = ((u8 *)obj->subA)[2];
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
        obj->subB->posZ = obj->subA->posZ;
        *(s32 *)((u8 *)obj->subB + 0x18) = *(s32 *)((u8 *)obj->subA + 0x18) + 0x1C00;
        *(u32 *)((u8 *)obj->subB + 0x230) = *(u32 *)((u8 *)obj->subA + 0x230);
        *(u32 *)((u8 *)obj->subB + 0x234) = *(u32 *)((u8 *)obj->subA + 0x234);
    }
    else
    {
        pair_call_entry_routine(obj, obj->subB);
        obj_advance_motion((struct FieldObj *)obj->subB);
        {
            struct VtSlot68 *slot = (struct VtSlot68 *)(*(u8 **)((u8 *)obj->subB + 0x338) + 0x68);

            slot->fn((u8 *)obj->subB + slot->off);
        }
        update_linked_pos((struct Obj *)obj->subB, (struct Obj **)((u8 *)obj + 0x28), 0, 0);
    }
    switch ((s16)(obj->subB->state4 - 0x10))
    {
    case 0:
        if (*(s32 *)((u8 *)obj->subB + 0x258) < 0)
        {
            if (((((u32)*(u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1
                || ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
            {
                {
                    struct PairSub *b = obj->subB;
                    obj->subA->state4 = 0x13;
                    b->state4 = 0x13;
                }
                frames = *(u16 *)((u8 *)obj->subB + 0x2DE);
                obj_finish_move_step((struct FieldObj *)obj->subB);
                contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0, frames);
                ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
            }
            else
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x11;
                b->state4 = 0x11;
            }
        }
        if ((s16)obj->subB->state4 == 0x13)
            break;
        if (!(*(u16 *)((u8 *)obj->subB + 0x24) & 0x7878))
            break;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x12;
            b->state4 = 0x12;
        }
        obj_finish_move_step((struct FieldObj *)obj->subB);
        break;
    case 1:
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB))
            break;
        if (!obj_tile_corners_check((struct TileObj *)obj->subB))
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x14;
            b->state4 = 0x14;
        }
        else
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x16;
            b->state4 = 0x16;
        }
        ((u8 *)obj->subA)[0x23B] = 0xFF;
        *(u32 *)((u8 *)obj->subB + 0x20C) &= 0xFFFC7FFF;
        ((u8 *)obj)[0x250] = 0;
        ((u8 *)obj->subB)[2] = ((u8 *)obj->subA)[2];
        obj->subB->dir24.dir = obj->subA->dir24.dir;
        obj->subB->bits26.b1 = obj->subA->bits26.b1;
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
        break;
    case 4:
        if ((((u8 *)obj)[0x20A] & 2) || obj_test_mode((struct Obj *)obj, 0)
            || ((((u32)*(u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1
            || ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x16;
            b->state4 = 0x16;
        }
        else if (obj_test_mode((struct Obj *)obj, 1))
        {
            if ((u8)(((u8 *)obj)[0x250] - 4) <= 0x11)
            {
                struct PairSpr *sprite;
                u16 zero;

                *(s32 *)((u8 *)obj->subB + 0x18) = *(s32 *)((u8 *)obj->subA + 0x18) + 0x1C00;
                sprite = obj->subA->sprite;
                zero = 0;
                sprite->unk6 = 0x100;
                ((u8 *)obj->subA)[0x23B] = zero;
                {
                    struct PairSub *b = obj->subB;
                    ((struct Bits352 *)&obj->subA->flags351)->bit6 = 0;
                    ((struct Bits352 *)&b->flags351)->bit6 = 0;
                }
                obj->subA->posX &= 0xFFFFFF00;
                obj->subA->posY &= 0xFFFFFF00;
                *(s32 *)((u8 *)obj->subA + 0x34) = obj->subA->posX;
                *(s32 *)((u8 *)obj->subA + 0x38) = obj->subA->posY;
                if (obj->flagsFB & PAIR_SLOW_JUMP)
                {
                    obj_init_motion((struct FieldObj *)obj->subA, 0x3E8, 0x20, -1);
                    *(u16 *)((u8 *)obj->subA + 0x23E) = 0x80;
                }
                else
                {
                    obj_init_motion((struct FieldObj *)obj->subA, 0x75E, 0x75, -1);
                    *(u16 *)((u8 *)obj->subA + 0x23E) = 0x100;
                }
                *(u16 *)((u8 *)obj->subA + 0x274) = *(u16 *)((u8 *)obj->subA + 0x274) + *(u16 *)((u8 *)obj->subB + 0x274) - 0x800;
                *(u16 *)((u8 *)obj->subA + 0x27A) = *(u16 *)((u8 *)obj->subA + 0x27A) + *(u16 *)((u8 *)obj->subB + 0x27A) - 0x800;
                obj->subA->sprite->unk4 = 0x100;
                {
                    struct PairSub *b = obj->subB;
                    obj->subA->state4 = 0x19;
                    b->state4 = 0x19;
                }
                set_slot_value(0xAC, -1);
            }
            else
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x15;
                b->state4 = 0x15;
            }
        }
    case 5:
    case 6:
        if (++((u8 *)obj)[0x250] != 0x19)
            break;
        if ((s16)obj->subB->state4 == 0x16)
        {
            motion_obj_set_move_target((struct FieldObj *)obj->subB, 4, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
                obj->move100);
            contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
            ((u8 *)obj->subA)[0x23B] = 0;
            *(u32 *)((u8 *)obj->subB + 0x20C) = (*(u32 *)((u8 *)obj->subB + 0x20C) & 0xFFFC7FFF) | 0x8000;
            ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x1B;
                b->state4 = 0x1B;
            }
            set_slot_value(0x2B, -1);
        }
        else
        {
            if (obj->flagsFB & PAIR_SLOW_JUMP)
                obj_init_motion((struct FieldObj *)obj->subB, 0x387, 0x35, -1);
            else
                obj_init_motion((struct FieldObj *)obj->subB, 0x52C, 0x75, -1);
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x17;
                b->state4 = 0x17;
            }
            set_slot_value(0x2B, -1);
        }
        break;
    case 7:
        if (*(s32 *)((u8 *)obj->subB + 0x258) > 0)
            break;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x18;
            b->state4 = 0x18;
        }
        break;
    case 8:
        {
            struct PairSub *b = obj->subB;
            struct PairSub *a = obj->subA;

            if (*(s32 *)((u8 *)b + 0x18) > *(s32 *)((u8 *)a + 0x18) + 0x1C00)
                break;
            a->state4 = 0x14;
            b->state4 = 0x14;
            ((u8 *)obj)[0x250] = 0;
        }
        break;
    case 9:
        if (((((u32)*(u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1
            || ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
        {
            *(s32 *)((u8 *)obj->subA + 0x18) = *(s32 *)((u8 *)obj->subB + 0x18) - 0x1C00;
            *(s32 *)((u8 *)obj->subA + 0x258) = -*(s32 *)((u8 *)obj->subA + 0x258);
        }
        if (*(s32 *)((u8 *)obj->subA + 0x258) < 0)
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x1A;
            b->state4 = 0x1A;
        }
    case 10:
        if (*(s32 *)((u8 *)obj->subA + 0x25C) != -1)
            break;
        {
            s8 c = ((s8 *)obj->subA)[1];

            if (c != -1 && (obj->entries[c][0x20E] & 0x38) == 0x18)
                break;
        }
        obj->subA->posX &= 0xFFFFFF00;
        obj->subA->posY &= 0xFFFFFF00;
        obj->subB->posX &= 0xFFFFFF00;
        obj->subB->posY &= 0xFFFFFF00;
        x = obj->subB->posX / 0x100 + gDirVectors[(dir = obj->subB->dir24.dir, dir ^= 4) * 2] / 16;
        dy = gDirVectors[dir * 2 + 1];
        y = obj->subB->posY / 0x100 + ((((u8 *)obj->subA)[0x353] & 0x30) ? dy / 32 : dy / 16);
        {
            struct PairSub *b = obj->subB;
            ((struct Bits352 *)&obj->subA->flags351)->bit6 = 1;
            ((struct Bits352 *)&b->flags351)->bit6 = 1;
        }
        {
            struct PairSub *b = obj->subB;

            b->ofsY244 = 0;
            b->ofsX242 = 0;
        }
        {
            struct PairSub *a = obj->subA;

            a->ofsY244 = 0;
            a->ofsX242 = 0;
        }
        obj->subA->move23E = obj->move100;
        motion_obj_set_move_target((struct FieldObj *)obj->subB, 4, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
            obj->move100);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, x, y, 0, (obj->flagsFB & PAIR_SLOW_JUMP) ? 14 : 8);
        *(u32 *)((u8 *)obj->subB + 0x20C) = (*(u32 *)((u8 *)obj->subB + 0x20C) & 0xFFFC7FFF) | 0x8000;
        ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
        *(u16 *)((u8 *)obj->subA + 0x274) = *(u16 *)((u8 *)obj->subA + 0x274) - *(u16 *)((u8 *)obj->subB + 0x274) + 0x800;
        *(u16 *)((u8 *)obj->subA + 0x27A) = *(u16 *)((u8 *)obj->subA + 0x27A) - *(u16 *)((u8 *)obj->subB + 0x27A) + 0x800;
        obj->subB->field238 = obj->subA->field238;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x1B;
            b->state4 = 0x1B;
        }
        set_slot_value(0x2B, -1);
        break;
    case 2:
        if (*(s32 *)((u8 *)obj->subB + 0x258) >= 0)
            goto settle;
        obj_finish_move_step((struct FieldObj *)obj->subB);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
            (obj->flagsFB & PAIR_SLOW_JUMP) ? 14 : 8);
        ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
    case 11:
        if (*(s32 *)((u8 *)obj->subB + 0x258) < 0)
        {
            obj->subB->state4++;
            obj->subA->state4++;
        }
    case 3:
    case 12:
    settle:
        if (!(obj->state246 & 2) && obj_compare_depth((struct FieldObj *)obj->subB, (struct FieldObj *)obj->subA))
        {
            obj->subB->posX = *(s32 *)((u8 *)obj->subB + 0x34) & 0xFFFFFF00;
            obj->subB->posY = *(s32 *)((u8 *)obj->subB + 0x38) & 0xFFFFFF00;
            *(s32 *)((u8 *)obj->subB + 0x18) += obj->subB->posZ;
            obj->subB->posZ = *(s32 *)((u8 *)obj->subB + 0x3C);
            *(s32 *)((u8 *)obj->subB + 0x18) -= obj->subB->posZ;
            obj_finish_move_step((struct FieldObj *)obj->subB);
            obj->subB->field238 = obj->subB->field354;
            ((struct Bit1Clear *)&obj->state246)->b1 = 1;
        }
        pb = &obj->subB;
        if (*(s32 *)((u8 *)*pb + 0x25C) != -1)
            break;
        turn = 0;
        if ((s16)(*pb)->state4 == 0x1C)
            turn = 1;
        {
            u8 *bState = *(u8 **)((u8 *)*pb + 0x368);
            s32 zero;

            **(u8 **)((u8 *)obj->subA + 0x368) = zero = 0;
            *bState = zero;
            {
                struct PairSub *b = *pb;
                obj->subA->state4 = zero;
                b->state4 = zero;
            }
        }
        {
            struct PairSub *b = *pb;
            ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 0;
            ((struct Bit3Set *)&b->flags358)->bit3 = 0;
        }
        {
            struct PairSub *b = *pb;
            ((struct Bits352 *)&obj->subA->flags351)->bit6 = 0;
            ((struct Bits352 *)&b->flags351)->bit6 = 0;
        }
        ((struct StateLo3 *)&(*pb)->stateBits214)->lo3 = 3;
        obj_finish_move_step((struct FieldObj *)(*pb));
        ((u8 *)*pb)[2] = ((u8 *)*pb)[0x24] << 5;
        ((struct Bit7 *)&obj->select20B)->bit7 = 0;
        if (turn)
            pair_turn_and_sample((struct SceneObj *)obj, 0);
        break;
    }
}

/*
 * A and B start state 0x2E (B jumps onto A): the pair keeps B's pixel spot, B jumps 32 pixels plus
 * the height A stands above it, landing on A's spot in MOVE_BY_FRAMES (10 frames, 16 when slow),
 * and both sprites' +0x20 (and the subs' +0x239) take flagsFB bits 3-7.
 */
void pair_start_state_2e(struct PairObj *obj)
{
    pair_start_begin(obj);
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    {
        struct PairSub *b = obj->subB;
        obj->subA->state4 = 0x2E;
        b->state4 = 0x2E;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bits352 *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bits352 *)&b->flags351)->bit6 = 1;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 1;
        ((struct Bit3Set *)&b->flags358)->bit3 = 1;
    }
    motion_obj_set_move_target((struct FieldObj *)obj->subB, (obj->subA->posZ - obj->subB->posZ) / 0x100 + 32,
        PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100, 0,
        (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
    {
        struct PairSub *a;
        struct PairSpr *aSprite;
        struct PairSub *b;
        struct PairSpr *bSprite;
        u8 value;

        a = obj->subA;
        aSprite = a->sprite;
        b = obj->subB;
        bSprite = b->sprite;
        value = obj->flagsFB >> 3;
        bSprite->value20 = value;
        b->field239 = value;
        aSprite->value20 = value;
        a->field239 = value;
    }
    ((struct Bit7 *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x2B, -1);
}

/*
 * A and B start state 0x37 (pair mode 4, B's entry 1): B gets object id 0x103F and jumps 16 pixels
 * (PAIR_JUMP_GRAVITY, halved when PAIR_SLOW_JUMP is set), both sprites' +0x20 (and the subs' +0x239)
 * take flagsFB bits 3-7, B's sprite mode becomes 1 and slot 0x3C is set.
 */
void pair_start_state_37(struct PairObj *obj)
{
    pair_start_anim(obj);
    ((struct Bits352 *)&obj->subB->flags212)->bit6 = 1;
    {
        struct PairSub *b = obj->subB;
        obj->subA->state4 = 0x37;
        b->state4 = 0x37;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bits352 *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bits352 *)&b->flags351)->bit6 = 1;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 1;
        ((struct Bit3Set *)&b->flags358)->bit3 = 1;
    }
    ((struct Bit5 *)&obj->subB->flags20D)->bit5 = 1;
    ((struct Bit1Clear *)&obj->subB->flags35A)->b1 = 0;
    ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)obj->subB, 0x103F);
    motion_obj_set_move_target((struct FieldObj *)obj->subB, 16, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
        obj->move100);
    {
        struct PairSub *a;
        struct PairSpr *aSprite;
        struct PairSub *b;
        struct PairSpr *bSprite;
        u8 value;

        a = obj->subA;
        aSprite = a->sprite;
        b = obj->subB;
        bSprite = b->sprite;
        value = obj->flagsFB >> 3;
        bSprite->value20 = value;
        b->field239 = value;
        aSprite->value20 = value;
        a->field239 = value;
    }
    ((struct ModeBits12 *)&obj->subB->sprite->flags12)->mode = 1;
    ((struct Bit7 *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x3C, -1);
}

/*
 * A and B start state 0x3A: both get sprite mode 4, B object id 0x1041 and A 0x1030, both sprites'
 * +0x20 (and the subs' +0x239) take flagsFB bits 3-7, A is set up from slot 0's table, +0x26E is set
 * to 70 and slot 0x56 is set.
 */
void pair_start_state_3a(struct PairObj *obj)
{
    pair_start_anim(obj);
    {
        struct PairSub *b = obj->subB;
        obj->subA->state4 = 0x3A;
        b->state4 = 0x3A;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bits352 *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bits352 *)&b->flags351)->bit6 = 1;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 1;
        ((struct Bit3Set *)&b->flags358)->bit3 = 1;
    }
    ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)obj->subB, 0x1041);
    ((struct StateLo3 *)&obj->subA->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)obj->subA, 0x1030);
    {
        struct PairSub *a;
        struct PairSpr *aSprite;
        struct PairSub *b;
        struct PairSpr *bSprite;
        u8 value;

        a = obj->subA;
        aSprite = a->sprite;
        b = obj->subB;
        bSprite = b->sprite;
        value = obj->flagsFB >> 3;
        bSprite->value20 = value;
        b->field239 = value;
        aSprite->value20 = value;
        a->field239 = value;
    }
    obj_init_from_table(obj->slots[0], 4, (struct TileObj *)obj->subA, 0);
    obj->field26E = 70;
    ((struct Bit7 *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x56, -1);
}

/*
 * One brother (sub) starts state 0x3A on his own, like pair_start_state_3a does for both: sprite
 * mode 4 and object id 0x1030, his sprite's +0x20 (and his +0x239) take flagsFB bits 3-7, A is set
 * up from slot 0's table, +0x355 is set to 70 and sound 0x56 plays (set_slot_value queues it).
 */
void pair_sub_state_3a(struct PairObj *pair, struct PairSub *sub)
{
    struct PairSpr *sprite;
    u8 value;

    update_pair_facing((struct FollowObj *)pair, 1, 1);
    sub->state4 = 0x3A;
    ((struct Bits352 *)&sub->flags351)->bit6 = 1;
    sub->field23B = 0;
    ((struct StateLo3 *)&sub->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)sub, 0x1030);
    sprite = sub->sprite;
    value = pair->flagsFB >> 3;
    sprite->value20 = value;
    sub->field239 = value;
    obj_init_from_table(pair->slots[0], 4, (struct TileObj *)pair->subA, 0);
    sub->field355 = 70;
    ((struct Bit7 *)&pair->select20B)->bit7 = 1;
    set_slot_value(0x56, -1);
}

/* Kind of the pair's first active slot (flag 0x40 of its first byte), from the slot's kind bits 3-5:
 * 0x10 gives 2, 0x18 gives 3, anything else 4. With no active slot, 1 if the pair's action is 4, else 0. */
u32 pair_slot_kind(struct PairObj *pair)
{
    s32 slot;
    u8 *entry;

    for (slot = 0; slot < 8; slot++)
    {
        entry = pair->slots[slot];
        if (*entry & 0x40)
            return (*entry & 0x38) == 0x10 ? 2 : (*entry & 0x38) == 0x18 ? 3 : 4;
    }
    return (pair->state246 & 0x1C) == 4;
}

extern const u16 gSpriteAnimTable2e3a[];
extern const u16 gStepTable2e3a[];
void pair_state_2e_3a(struct PairObj *obj)
{
    s32 h;

    if ((s16)obj->subB->state4 == 0x3A)
    {
        if (--obj->field26E != 0)
            return;
        {
            u8 *bState = *(u8 **)((u8 *)obj->subB + 0x368);

            **(u8 **)((u8 *)obj->subA + 0x368) = 0;
            *bState = 0;
        }
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0;
            b->state4 = 0;
        }
        {
            struct PairSub *b = obj->subB;
            struct PairSub *a = obj->subA;

            a->move23E = obj->move100;
            b->move23E = obj->move100;
            a->move260 = obj->move100;
            b->move260 = obj->move100;
        }
        {
            struct PairSub *b = obj->subB;
            ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 0;
            ((struct Bit3Set *)&b->flags358)->bit3 = 0;
        }
        {
            struct PairSub *b = obj->subB;
            ((struct Bits352 *)&obj->subA->flags351)->bit6 = 0;
            ((struct Bits352 *)&b->flags351)->bit6 = 0;
        }
        ((struct Bit5 *)((u8 *)obj->subA + 0x35B))->bit5 = 0;
        ((struct Mid3 *)&obj->state246)->mid3 = 0;
        ((struct Bit1Clear *)&obj->flags208)->b0 = 1;
        ((struct Bit7 *)&obj->select20B)->bit7 = 0;
        ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 3;
        obj_set_id((struct UnitObj *)obj->subB, 0x1002);
        ((struct StateLo3 *)&obj->subA->stateBits214)->lo3 = 3;
        obj_set_id((struct UnitObj *)obj->subA, 0x1001);
        (*(u8 **)((u8 *)obj->subA + 0x368))[0x10] = (*(u8 **)((u8 *)obj->subA + 0x368))[0x12];
        (*(u8 **)((u8 *)obj->subA + 0x368))[0x12] = 0xFF;
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
        obj_release_oam(obj->slots[0]);
        pair_turn_and_sample((struct SceneObj *)obj, 0);
        return;
    }
    if ((u16)(obj->subB->state4 - 0x37) <= 2)
    {
        obj_advance_motion((struct FieldObj *)obj->subA);
        switch ((s16)obj->subB->state4)
        {
        case 0x37:
            motion_obj_step_motion((struct FieldObj *)obj->subB);
            if (obj->flags20A & 2)
                motion_obj_step_motion((struct FieldObj *)obj->subB);
            if (!(obj->flags209 & 0x40))
            {
                struct PairSub *b = obj->subB;

                if (b->posZ + *(s32 *)((u8 *)b + 0x18) < obj->subA->posZ + *(s32 *)((u8 *)obj->subA + 0x18))
                    *(s32 *)((u8 *)b + 0x18) = obj->subA->posZ + *(s32 *)((u8 *)obj->subA + 0x18) - b->posZ;
            }
            {
                u8 *bSprite = (u8 *)obj->subB->sprite;

                if (*(s16 *)(bSprite + 0x2A) <= (u32)(obj->flagsFB >> 3))
                {
                    obj->subA->sprite->unk6 = gSpriteAnimTable2e3a[bSprite[0x23]];
                    if (((u8 *)obj->subB->sprite)[0x23] == 4)
                    {
                        ((struct Hi3 *)&obj->flags26B)->hi3--;
                        obj_init_from_table(obj->slots[((struct Hi3 *)&obj->flags26B)->hi3], 3, (struct TileObj *)obj->subA, 0);
                        set_slot_value(0x57, -1);
                    }
                }
            }
            if (!(obj->subB->sprite->flags12 & 8))
                return;
            obj->field26E = 0x14;
            {
                u8 *bSprite = (u8 *)obj->subB->sprite;

                obj_load_record((struct RecObj *)bSprite, bSprite[0x21] + 5, 0, (void (*)(void *, s32))0, 0);
            }
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x38;
                b->state4 = 0x38;
            }
            return;
        case 0x38:
            if ((obj->field26E -= 1 << ((struct PackedBit1 *)&obj->flags20A)->b1) > 0)
                return;
            obj->field26E = 0;
            obj->subA->sprite->unk6 = 0x100;
            ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 3;
            obj_set_id((struct UnitObj *)obj->subB, 0x1002);
            if (!(obj->flags209 & 0x40))
                contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_SPEED, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100,
                    obj->subA->posZ / 0x100, (u16)obj->move100);
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x39;
                b->state4 = 0x39;
            }
            ((struct Bits352 *)&obj->subB->flags212)->bit6 = 0;
            if (((struct Hi3 *)&obj->flags26B)->hi3 != 0)
                return;
            obj_set_id((struct UnitObj *)obj->subA, 0x1001);
            obj->subA->sprite->unk6 = 0x100;
            return;
        case 0x39:
        {
            struct PairSub **slot = &obj->subB;

            if ((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slot)) == 0 && *(s32 *)((u8 *)*slot + 0x18) == 0)
                || obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
            {
                if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB) == 1)
                {
                    obj->subB->posX &= 0xFFFFFF00;
                    obj->subB->posY &= 0xFFFFFF00;
                }
                obj_finish_move_step((struct FieldObj *)obj->subB);
                {
                    struct PairSub *b = obj->subB;
                    obj->subA->state4 = 0;
                    b->state4 = 0;
                }
                {
                    struct PairSub *b = obj->subB;
                    ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 0;
                    ((struct Bit3Set *)&b->flags358)->bit3 = 0;
                }
                {
                    struct PairSub *b = obj->subB;
                    ((struct Bits352 *)&obj->subA->flags351)->bit6 = 0;
                    ((struct Bits352 *)&b->flags351)->bit6 = 0;
                }
                ((struct Bit5 *)&obj->subB->flags20D)->bit5 = 0;
                ((struct Bits352 *)&obj->subB->flags20D)->bit6 = 1;
                ((struct Bit1Clear *)&obj->subB->flags35A)->b1 = 0;
                pair_turn_and_sample((struct SceneObj *)obj, 0);
                ((struct Bit7 *)&obj->select20B)->bit7 = 0;
                if (((struct Hi3 *)&obj->flags26B)->hi3 == 0)
                {
                    {
                        u8 *bState = *(u8 **)((u8 *)obj->subB + 0x368);

                        **(u8 **)((u8 *)obj->subA + 0x368) = 0;
                        *bState = 0;
                    }
                    {
                        struct PairSub *b = obj->subB;
                        struct PairSub *a = obj->subA;

                        a->move240 = obj->move100;
                        b->move240 = obj->move100;
                        a->move23E = obj->move100;
                        b->move23E = obj->move100;
                        a->move260 = obj->move100;
                        b->move260 = obj->move100;
                    }
                    ((struct Bit5 *)((u8 *)obj->subA + 0x35B))->bit5 = 0;
                    (*(u8 **)((u8 *)obj->subA + 0x368))[0x10] = (*(u8 **)((u8 *)obj->subA + 0x368))[0x12];
                    (*(u8 **)((u8 *)obj->subA + 0x368))[0x12] = 0xFF;
                    advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
                    ((struct Bit1Clear *)&obj->flags208)->b0 = 1;
                    ((struct Mid3 *)&obj->state246)->mid3 = 0;
                }
                else if (obj->flags20A & 2)
                    pair_sub_state_3a(obj, obj->subA);
            }
            else
            {
                advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)((u8 *)obj + 0x28));
                obj_advance_motion((struct FieldObj *)(*slot));
                update_linked_pos((struct Obj *)(*slot), (struct Obj **)((u8 *)obj + 0x28), 0, 0);
            }
            return;
        }
        }
        return;
    }
    switch ((s16)(obj->subB->state4 - 0x2E))
    {
    case 0:
    case 1:
    case 2:
    case 3:
    case 7:
    case 8:
        motion_obj_step_motion((struct FieldObj *)obj->subB);
        advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)((u8 *)obj + 0x28));
        if (obj->flags20A & 2)
        {
            motion_obj_step_motion((struct FieldObj *)obj->subB);
            advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)((u8 *)obj + 0x28));
        }
        break;
    case 4:
        obj->step250--;
        obj->field26E--;
        if (obj->step250 >= 0)
        {
            h = gStepTable2e3a[(8 - obj->step250) * 2] << 8;
            *(s32 *)((u8 *)obj->subB + 0x18) = h - 0x400;
            obj->subA->sprite->unk6 = h / 32;
            obj->subA->sprite->unk4 = gStepTable2e3a[(8 - obj->step250) * 2 + 1];
        }
        break;
    case 5:
        obj->field26E--;
        break;
    case 6:
        obj->step250++;
        h = gStepTable2e3a[(8 - obj->step250) * 2] << 8;
        *(s32 *)((u8 *)obj->subB + 0x18) = h - 0x400;
        obj->subA->sprite->unk6 = h / 32;
        obj->subA->sprite->unk4 = gStepTable2e3a[(8 - obj->step250) * 2 + 1];
        break;
    }
    pair_call_entry_routine(obj, obj->subA);
    obj_advance_motion((struct FieldObj *)obj->subA);
    {
        struct VtSlot68 *slot = (struct VtSlot68 *)(*(u8 **)((u8 *)obj->subA + 0x338) + 0x68);

        slot->fn((u8 *)obj->subA + slot->off);
    }
    update_linked_pos((struct Obj *)obj->subA, (struct Obj **)((u8 *)obj + 0x28), 0, 0);
    pair_call_entry_routine(obj, obj->subB);
    obj_advance_motion((struct FieldObj *)obj->subB);
    {
        struct VtSlot68 *slot = (struct VtSlot68 *)(*(u8 **)((u8 *)obj->subB + 0x338) + 0x68);

        slot->fn((u8 *)obj->subB + slot->off);
    }
    update_linked_pos((struct Obj *)obj->subB, (struct Obj **)((u8 *)obj + 0x28), 0, 0);
    switch ((s16)(obj->subB->state4 - 0x2E))
    {
    case 0:
        if (*(s32 *)((u8 *)obj->subB + 0x258) < 0)
        {
            if (((((u32)*(u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1
                || ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
            {
                u16 frames;

                {
                    struct PairSub *b = obj->subB;
                    obj->subA->state4 = 0x31;
                    b->state4 = 0x31;
                }
                frames = *(u16 *)((u8 *)obj->subB + 0x2DE);
                obj_finish_move_step((struct FieldObj *)obj->subB);
                contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0, frames);
                ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
            }
            else
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x2F;
                b->state4 = 0x2F;
            }
        }
        if ((s16)obj->subB->state4 == 0x31)
            break;
        if (!(*(u16 *)((u8 *)obj->subB + 0x24) & 0x7878))
            break;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x30;
            b->state4 = 0x30;
        }
        obj_finish_move_step((struct FieldObj *)obj->subB);
        break;
    case 1:
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB))
            break;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x32;
            b->state4 = 0x32;
        }
        obj->step250 = 8;
        ((u8 *)obj->subB)[2] = ((u8 *)obj->subA)[2];
        obj->subB->dir24.dir = obj->subA->dir24.dir;
        obj->timer272 = 4;
        break;
    case 4:
        if (--obj->timer272 == 0)
            set_slot_value(0x56, -1);
        if (obj->step250 >= 0)
            break;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x33;
            b->state4 = 0x33;
        }
        ((struct Hi3 *)&obj->flags26B)->hi3 = 0;
        obj->field26E = 0x3C;
        break;
    case 5:
        if (obj->field26E < 0)
        {
            ((struct Bit1Clear *)&obj->flags208)->b0 = 1;
            obj_set_id((struct UnitObj *)obj->subA, 0x1001);
            *(u16 *)((u8 *)obj->subA + 0x218) = 0x1001;
            ((struct Bit7 *)&obj->subA->stateBits214)->bit7 = 0;
            ((struct Bits352 *)&obj->subA->stateBits214)->bit6 = 0;
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x34;
                b->state4 = 0x34;
            }
            break;
        }
        obj_init_from_table(obj->slots[((struct Hi3 *)&obj->flags26B)->hi3], 2, (struct TileObj *)obj->subA, obj->field26E / 4);
        ((struct Hi3 *)&obj->flags26B)->hi3++;
        break;
    case 6:
        if (obj->step250 != 8)
            break;
        motion_obj_set_move_target((struct FieldObj *)obj->subB, 4, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
            obj->move100);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
            (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
        ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x35;
            b->state4 = 0x35;
        }
        break;
    case 2:
        if (*(s32 *)((u8 *)obj->subB + 0x258) >= 0)
            goto settle;
        obj_finish_move_step((struct FieldObj *)obj->subB);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
            (obj->flagsFB & PAIR_SLOW_JUMP) ? 14 : 8);
        ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
    case 7:
        if (*(s32 *)((u8 *)obj->subB + 0x258) < 0)
        {
            obj->subB->state4++;
            obj->subA->state4++;
        }
    case 3:
    case 8:
    settle:
        if (!(obj->state246 & 2) && obj_compare_depth((struct FieldObj *)obj->subB, (struct FieldObj *)obj->subA))
        {
            obj->subB->posX = *(s32 *)((u8 *)obj->subB + 0x34);
            obj->subB->posY = *(s32 *)((u8 *)obj->subB + 0x38);
            obj->subB->posZ = *(s32 *)((u8 *)obj->subB + 0x3C);
            *(s32 *)((u8 *)obj->subB + 0x18) = *(s32 *)((u8 *)obj->subB + 0x40);
            obj_finish_move_step((struct FieldObj *)obj->subB);
            ((struct Bit1Clear *)&obj->state246)->b1 = 1;
        }
        if (*(s32 *)((u8 *)obj->subB + 0x25C) != -1)
            break;
        {
            u32 turn;

            if ((s16)obj->subB->state4 == 0x36)
            {
                {
                    u8 *bState = *(u8 **)((u8 *)obj->subB + 0x368);

                    **(u8 **)((u8 *)obj->subA + 0x368) = 0;
                    *bState = 0;
                }
                {
                    struct PairSub *b = obj->subB;
                    struct PairSub *a = obj->subA;

                    a->move23E = obj->move100;
                    b->move23E = obj->move100;
                    a->move260 = obj->move100;
                    b->move260 = obj->move100;
                }
                ((struct Bit5 *)((u8 *)obj->subA + 0x35B))->bit5 = 0;
                (*(u8 **)((u8 *)obj->subA + 0x368))[0x10] = (*(u8 **)((u8 *)obj->subA + 0x368))[0x12];
                (*(u8 **)((u8 *)obj->subA + 0x368))[0x12] = 0xFF;
                advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
                ((struct Hi3 *)&obj->flags26B)->hi3 = 0;
                ((struct Mid3 *)&obj->state246)->mid3 = 0;
                turn = 1;
            }
            else
                turn = 0;
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0;
                b->state4 = 0;
            }
            {
                struct PairSub *b = obj->subB;
                ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 0;
                ((struct Bit3Set *)&b->flags358)->bit3 = 0;
            }
            {
                struct PairSub *b = obj->subB;
                ((struct Bits352 *)&obj->subA->flags351)->bit6 = 0;
                ((struct Bits352 *)&b->flags351)->bit6 = 0;
            }
            ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 3;
            obj_finish_move_step((struct FieldObj *)obj->subB);
            ((u8 *)obj->subB)[2] = ((u8 *)obj->subB)[0x24] << 5;
            ((struct Bit7 *)&obj->select20B)->bit7 = 0;
            if (turn)
                pair_turn_and_sample((struct SceneObj *)obj, 0);
        }
        if (obj->flags20A & 2)
            pair_sub_state_3a(obj, obj->subA);
        break;
    }
}
