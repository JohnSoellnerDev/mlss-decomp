/* Pair starts for states 0x80 and 0x88 and the B-part ramp steps for states 0x80 to 0x8F. */

#include "global.h"
#include "struct/room.h"
#include "struct/lo3_bits.h"
#include "struct/pair_sprite.h"
#include "structs.h"
#include "hero/hero_follow.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "field/pair_state_80_8f.h"
#include "struct/pair_vtbl.h"
#include "struct/pair_sub.h"


/* Per tick of timer26E: A's sprite scale (half4 = entry << 4, half6 = (entry << 8) / divisor). */
struct RampEntry
{
    s8 scale4;
    s8 scale6;
} __attribute__((packed));

extern struct RampEntry gRampTableGroupNonzero[];
extern struct RampEntry gRampTableGroupZero[];

/* Steps the state slots and the animation of A (which bit 0) and/or B (which 2 or 3). */
static inline void pair_shift_advance(struct Room *obj, u8 which)
{
    if (which & 1)
    {
        obj_shift_state_slots((struct Obj *)obj->subA);
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
    }
    if (which > 1)
    {
        obj_shift_state_slots((struct Obj *)obj->subB);
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

/* Starts the pair's state 0x88 (bro 0 in front) or 0x80: both parts show frame 0x0F or 0x0E and
   get the busy flags, B gets its id (0x1025 or 0x103F) and jumps onto A, slot 0x3C is set and
   delay272 starts at 30. */
void pair_state_80_start(struct Room *obj)
{
    struct PairSub **slotA;
    struct PairSub **slotB;
    struct PairSub **pa;
    struct PairSub **pb;
    struct PairSub *a;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    slotA = &obj->subA;
    a = *slotA;
    if (a->byte54 == 0)
    {
        u8 *fb;
        struct PairSub *b;

        slotB = &obj->subB;
        fb = (*slotB)->frames;
        a->frames[0] = 0xF;
        fb[0] = 0xF;
        b = *slotB;
        (*slotA)->state4 = 0x88;
        b->state4 = 0x88;
    }
    else
    {
        u8 *fb;
        struct PairSub *b;

        slotB = &obj->subB;
        fb = (*slotB)->frames;
        a->frames[0] = 0xE;
        fb[0] = 0xE;
        b = *slotB;
        (*slotA)->state4 = 0x80;
        b->state4 = 0x80;
    }
    pb = &obj->subB;
    {
        struct PairSub *b = *pb;
        pa = &obj->subA;
        ((struct Bits8 *)&(*pa)->flags351)->b6 = 1;
        ((struct Bits8 *)&b->flags351)->b6 = 1;
    }
    {
        struct PairSub *b = *pb;
        ((struct Bits8 *)&(*pa)->flags358)->b3 = 1;
        ((struct Bits8 *)&b->flags358)->b3 = 1;
    }
    ((struct Bits8 *)&(*pb)->flags212)->b6 = 1;
    ((struct Bits8 *)&(*pb)->flags20D)->b5 = 1;
    ((struct Bits8 *)&(*pb)->flags35A)->b1 = 1;
    ((struct Bits8 *)&obj->flags208)->b0 = 0;
    ((struct Bits8 *)&obj->flags20B)->b7 = 1;
    ((struct Lo3Bits *)&(*pb)->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)(*pb), (*pb)->byte54 == 0 ? 0x1025 : 0x103F);
    motion_obj_set_move_target((struct FieldObj *)(*pb), ((*pa)->posZ + (*pa)->posZB - ((*pb)->posZ + (*pb)->posZB)) / 0x100 + 0x10,
        0xEE >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    ((struct PairSprite *)(*pb)->sprite)->flags12.bits.mode = 1;
    obj->timer26E = 0;
    obj->timer272 = 0x1E;
    set_slot_value(0x3C, -1);
}

/* One frame of B's states 0x80-0x8F (0x80-0x87 and 0x88-0x8F run the same steps): in the first
   four states A's sprite is scaled from a ramp table while timer26E counts up to 48. Then B lifts
   onto A, waits, rises, settles on A and both bros get their ids; A jumps off and B follows
   until the pair stops. delay272 counts down and sets slot 0xD6 when it runs out. */
void pair_b_state_80_8f(struct Room *obj)
{
    u16 state = obj->subB->state4;

    if ((u16)(state - 0x80) <= 3 || (u16)(state - 0x88) <= 3)
    {
        struct PairSub **slotA = &obj->subA;
        struct PairSub *a = *slotA;
        u8 group = a->byte54;
        struct RampEntry *table;
        s32 divisor;
        struct PairSprite *spr;
        s32 t;
        s32 rampEnd = 0x30;

        table = gRampTableGroupNonzero;
        if (group == 0)
            table = gRampTableGroupZero;
        divisor = 0x24;
        if (group == 0)
            divisor = 0x20;
        ((struct PairSprite *)a->sprite)->half4 = table[obj->timer26E].scale4 << 4;
        spr = (struct PairSprite *)(*slotA)->sprite;
        spr->half6 = (table[obj->timer26E].scale6 << 8) / divisor;
        a = *slotA;
        a->field23B = (s16)((struct PairSprite *)a->sprite)->half6 > 0xFF ? 0 : -1;
        t = obj->timer26E;
        if (t < rampEnd)
            obj->timer26E++;
    }

    switch ((s16)obj->subB->state4)
    {
    case 0x80:
    case 0x88:
    {
        struct PairSub **slotB = &obj->subB;

        motion_obj_step_motion((struct FieldObj *)(*slotB));
        if (!(obj->flags209 & 0x40))
        {
            struct PairSub *b = *slotB;
            s32 z = b->posZ;
            s32 topA;

            if (z + b->posZB < (topA = obj->subA->posZ + obj->subA->posZB))
                b->posZB = topA - z;
        }
        {
            struct PairSub **slot = &obj->subB;

            if (!(((struct PairSprite *)(*slot)->sprite)->flags12.byte & 8))
                break;
            obj->subA->state4++;
            (*slot)->state4++;
            obj->count270 = 0x10;
            ((struct Lo3Bits *)&(*slot)->stateBits214)->lo3 = 0;
            ((struct PairSprite *)(*slot)->sprite)->flags12.bits.mode = 1;
        }
        break;
    }
    case 0x81:
    case 0x89:
        if (--obj->count270 == 0)
        {
            struct PairSub **slotB;

            obj->subA->state4++;
            slotB = &obj->subB;
            (*slotB)->state4++;
            ((struct Lo3Bits *)&(*slotB)->stateBits214)->lo3 = 0;
        }
        break;
    case 0x82:
    case 0x8A:
    {
        struct PairSub **slotB = &obj->subB;

        (*slotB)->posZB += 0x400;
        if ((s16)(obj->count270 += 0x400) > 0x11FF)
        {
            obj->subA->state4++;
            (*slotB)->state4++;
            ((struct Lo3Bits *)&(*slotB)->stateBits214)->lo3 = 1;
            ((struct PairSprite *)(*slotB)->sprite)->prio20 = 0xF0;
        }
        break;
    }
    case 0x83:
    case 0x8B:
    {
        struct PairSub **slotB = &obj->subB;
        struct PairSub *b = *slotB;
        u8 *st = &b->stateBits214;
        struct PairSub **slotA;
        struct PairSub **slotB2;

        if ((*st & 7) == 0)
        {
            motion_obj_step_motion((struct FieldObj *)b);
            if (!(obj->flags209 & 0x40))
            {
                s32 z = obj->subB->posZ;
                s32 topA;

                if (z + obj->subB->posZB < (topA = obj->subA->posZ + obj->subA->posZB))
                {
                    obj->subB->posZB = topA - z;
                    obj->subB->path25C = -1;
                }
            }
        }
        else if (((struct PairSprite *)b->sprite)->unk23 == 0)
        {
            ((struct Lo3Bits *)st)->lo3 = 0;
            obj_set_id((struct UnitObj *)(*slotB), (*slotB)->byte54 == 0 ? 0x1001 : 0x1002);
            ((struct Bits8 *)&(*slotB)->flags212)->b6 = 0;
            obj_init_motion((struct FieldObj *)(*slotB), 0, -1, -1);
            (*slotB)->baseZ24C = obj->subA->posZ;
        }

        if (obj->timer26E != 0x30)
            break;
        slotB2 = &obj->subB;
        if ((*slotB2)->path25C != -1)
            break;
        slotA = &obj->subA;
        (*slotA)->state4++;
        (*slotB2)->state4++;
        ((struct Bits8 *)&(*slotB2)->flags212)->b6 = 0;
        ((struct Bits8 *)&obj->flags208)->b0 = 1;
        ((struct PairSprite *)(*slotA)->sprite)->half4 = 0x100;
        ((struct PairSprite *)(*slotA)->sprite)->half6 = 0x100;
        (*slotA)->field23B = 0;
        ((struct Lo3Bits *)&(*slotB2)->stateBits214)->lo3 = 3;
        ((struct Lo3Bits *)&(*slotA)->stateBits214)->lo3 = 3;
        {
            struct PairSub *mover = *slotB2;

            if (mover->byte54 == 0)
            {
                obj_set_id((struct UnitObj *)mover, 0x1001);
                obj_set_id((struct UnitObj *)(*slotA), 0x1002);
            }
            else
            {
                obj_set_id((struct UnitObj *)mover, 0x1002);
                obj_set_id((struct UnitObj *)(*slotA), 0x1001);
            }
        }
        obj->timer26E = 8;
        break;
    }
    case 0x84:
    case 0x8C:
        if (--obj->timer26E == 0)
        {
            struct PairSub **slotA = &obj->subA;

            (*slotA)->state4++;
            obj->subB->state4++;
            ((struct Lo3BitsP *)&(*slotA)->dir24)->lo3 += 4;
            obj_init_motion((struct FieldObj *)(*slotA), 0x27A, 0x75, -1);
            ((struct Lo3Bits *)&(*slotA)->stateBits214)->lo3 = 1;
        }
        break;
    case 0x85:
    case 0x8D:
    {
        struct PairSub **slotA = &obj->subA;
        struct PairSub *a;
        s32 entry;

        motion_obj_step_motion((struct FieldObj *)(*slotA));
        obj_advance_motion((struct FieldObj *)(*slotA));
        update_linked_pos((struct Obj *)(*slotA), (struct Obj **)obj->entries, 0, 0);
        a = *slotA;
        if ((entry = a->path25C) != -1)
            break;
        a->state4++;
        obj->subB->state4++;
        {
            struct PairSub *a2 = *slotA;
            obj_set_id((struct UnitObj *)a2, a2->byte54 == 0 ? 0x1066 : 0x1084);
        }
        obj->timer26E = 0x3C;
        set_slot_value((*slotA)->byte54 == 0 ? 0xF0 : 0xFE, entry);
        break;
    }
    case 0x86:
    case 0x8E:
        if (--obj->timer26E == 0)
        {
            struct PairSub **slotB = &obj->subB;
            struct PairSub **slotA;
            struct PairSub **slot;
            struct PairSub *b;

            {
                struct PairSub *b2 = *slotB;
                slotA = &obj->subA;
                ((struct Lo3Bits *)&(*slotA)->stateBits214)->lo3 = 3;
                ((struct Lo3Bits *)&b2->stateBits214)->lo3 = 3;
            }
            b = *slotB;
            if (b->byte54 == 0)
            {
                obj_set_id((struct UnitObj *)b, 0x1001);
                obj_set_id((struct UnitObj *)(*slotA), 0x1002);
            }
            else
            {
                obj_set_id((struct UnitObj *)b, 0x1002);
                obj_set_id((struct UnitObj *)(*slotA), 0x1001);
            }
            slot = &obj->subB;
            ((struct Bits8 *)&(*slot)->flags20D)->b6 = 0;
            if (!(obj->flags209 & 0x40))
            {
                struct PairSub *a;
                struct PairSub *mover = *slot;

                a = obj->subA;
                contacts_obj_start_move((struct MoveObj *)mover, 1, 0, a->posX / 0x100, a->posY / 0x100, a->posZ / 0x100,
                    mover->move23E);
            }
            obj->subA->state4++;
            obj->subB->state4++;
        }
        break;
    case 0x87:
    case 0x8F:
    {
        struct PairSub **slotB = &obj->subB;

        if (!((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slotB)) || ((*slotB)->posZB != 0 && (*slotB)->unk01 == -1))
            && obj_flags_2b5_07_set((struct FieldObj *)(*slotB))))
        {
            struct PairSub **slotB2 = &obj->subB;
            struct PairSub **slotA;
            u8 *fa;
            u8 *fb;
            u16 zero;

            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB2)) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_finish_move_step((struct FieldObj *)(*slotB2));
            fb = (*slotB2)->frames;
            slotA = &obj->subA;
            fa = (*slotA)->frames;
            zero = 0;
            fa[0] = zero;
            fb[0] = zero;
            {
                struct PairSub *b = *slotB2;
                (*slotA)->state4 = zero;
                b->state4 = zero;
            }
            {
                struct PairSub *b = *slotB2;
                ((struct Bits8 *)&(*slotA)->flags358)->b3 = 0;
                ((struct Bits8 *)&b->flags358)->b3 = 0;
            }
            {
                struct PairSub *b = *slotB2;
                ((struct Bits8 *)&(*slotA)->flags351)->b6 = 0;
                ((struct Bits8 *)&b->flags351)->b6 = 0;
            }
            ((struct Bits8 *)&(*slotB2)->flags20D)->b5 = 0;
            ((struct Bits8 *)&(*slotB2)->flags20D)->b6 = 1;
            ((struct Bits8 *)&(*slotB2)->flags35A)->b1 = 0;
            ((struct Bits8 *)&obj->flags20B)->b7 = 0;
            ((struct Bits8 *)&obj->flags20A)->b3 = 0;
            pair_turn_and_sample((struct SceneObj *)obj, 0);
        }
        else
        {
            advance_obj_motion((struct FieldObj *)(*slotB), (struct ShapeRef **)obj->entries);
            obj_advance_motion((struct FieldObj *)(*slotB));
            update_linked_pos((struct Obj *)(*slotB), (struct Obj **)obj->entries, 0, 0);
        }
        break;
    }
    }

    if (--obj->timer272 == 0)
        set_slot_value(0xD6, -1);
}
