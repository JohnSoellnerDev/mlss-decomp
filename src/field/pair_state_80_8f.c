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
#include "struct/field_obj.h"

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
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if (which > 1)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, ((obj->flags208 << 27) >> 31), 0);
    }
}

/* Starts the pair's state 0x88 (bro 0 in front) or 0x80: both parts show frame 0x0F or 0x0E and
   get the busy flags, B gets its id (0x1025 or 0x103F) and jumps onto A, slot 0x3C is set and
   delay272 starts at 30. */
void pair_state_80_start(struct Room *obj)
{
    struct FieldObj **slotA;
    struct FieldObj **slotB;
    struct FieldObj **pa;
    struct FieldObj **pb;
    struct FieldObj *a;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    slotA = &obj->subA;
    a = *slotA;
    if (a->index == 0)
    {
        u8 *fb;
        struct FieldObj *b;

        slotB = &obj->subB;
        fb = ((u8 *)(*slotB)->u.bro.slot);
        ((u8 *)a->u.bro.slot)[0] = 0xF;
        fb[0] = 0xF;
        b = *slotB;
        (*slotA)->action = 0x88;
        b->action = 0x88;
    }
    else
    {
        u8 *fb;
        struct FieldObj *b;

        slotB = &obj->subB;
        fb = ((u8 *)(*slotB)->u.bro.slot);
        ((u8 *)a->u.bro.slot)[0] = 0xE;
        fb[0] = 0xE;
        b = *slotB;
        (*slotA)->action = 0x80;
        b->action = 0x80;
    }
    pb = &obj->subB;
    {
        struct FieldObj *b = *pb;
        pa = &obj->subA;
        ((struct Bits8 *)&(*pa)->u.bro.touch.bytes.b351)->b6 = 1;
        ((struct Bits8 *)&b->u.bro.touch.bytes.b351)->b6 = 1;
    }
    {
        struct FieldObj *b = *pb;
        ((struct Bits8 *)&(*pa)->u.bro.flags.bytes.b358)->b3 = 1;
        ((struct Bits8 *)&b->u.bro.flags.bytes.b358)->b3 = 1;
    }
    ((struct Bits8 *)&(*pb)->flags.bytes.b212)->b6 = 1;
    (*pb)->flags.bits.airborne = 1;
    (*pb)->u.bro.flags.bits.onTileCorners = 1;
    ((struct Bits8 *)&obj->flags208)->b0 = 0;
    ((struct Bits8 *)&obj->flags20B)->b7 = 1;
    ((struct Lo3Bits *)&(*pb)->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)(*pb), (*pb)->index == 0 ? 0x1025 : 0x103F);
    motion_obj_set_move_target((struct FieldObj *)(*pb),
                               ((*pa)->posZ + (*pa)->zOffset - ((*pb)->posZ + (*pb)->zOffset)) / 0x100 + 0x10,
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
    u16 state = obj->subB->action;

    if ((u16)(state - 0x80) <= 3 || (u16)(state - 0x88) <= 3)
    {
        struct FieldObj **slotA = &obj->subA;
        struct FieldObj *a = *slotA;
        u8 group = a->index;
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
        spr = ((struct PairSprite *)(*slotA)->sprite);
        spr->half6 = (table[obj->timer26E].scale6 << 8) / divisor;
        a = *slotA;
        a->spriteOfsY = ((struct PairSprite *)a->sprite)->half6 > 0xFF ? 0 : -1;
        t = obj->timer26E;
        if (t < rampEnd)
            obj->timer26E++;
    }

    switch ((s16)obj->subB->action)
    {
    case 0x80:
    case 0x88:
    {
        struct FieldObj **slotB = &obj->subB;

        motion_obj_step_motion((struct FieldObj *)(*slotB));
        if (!(obj->flags209 & 0x40))
        {
            struct FieldObj *b = *slotB;
            s32 z = b->posZ;
            s32 topA;

            if (z + b->zOffset < (topA = obj->subA->posZ + obj->subA->zOffset))
                b->zOffset = topA - z;
        }
        {
            struct FieldObj **slot = &obj->subB;

            if (!(((struct PairSprite *)(*slot)->sprite)->flags12.byte & 8))
                break;
            obj->subA->action++;
            (*slot)->action++;
            obj->count270 = 0x10;
            ((struct Lo3Bits *)&(*slot)->flags.bytes.b214)->lo3 = 0;
            ((struct PairSprite *)(*slot)->sprite)->flags12.bits.mode = 1;
        }
        break;
    }
    case 0x81:
    case 0x89:
        if (--obj->count270 == 0)
        {
            struct FieldObj **slotB;

            obj->subA->action++;
            slotB = &obj->subB;
            (*slotB)->action++;
            ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 0;
        }
        break;
    case 0x82:
    case 0x8A:
    {
        struct FieldObj **slotB = &obj->subB;

        (*slotB)->zOffset += 0x400;
        if ((obj->count270 += 0x400) > 0x11FF)
        {
            obj->subA->action++;
            (*slotB)->action++;
            ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 1;
            ((struct PairSprite *)(*slotB)->sprite)->prio20 = 0xF0;
        }
        break;
    }
    case 0x83:
    case 0x8B:
    {
        struct FieldObj **slotB = &obj->subB;
        struct FieldObj *b = *slotB;
        u8 *st = &b->flags.bytes.b214;
        struct FieldObj **slotA;
        struct FieldObj **slotB2;

        if ((*st & 7) == 0)
        {
            motion_obj_step_motion((struct FieldObj *)b);
            if (!(obj->flags209 & 0x40))
            {
                s32 z = obj->subB->posZ;
                s32 topA;

                if (z + obj->subB->zOffset < (topA = obj->subA->posZ + obj->subA->zOffset))
                {
                    obj->subB->zOffset = topA - z;
                    obj->subB->jumpFrame = -1;
                }
            }
        }
        else if (((struct PairSprite *)b->sprite)->unk23 == 0)
        {
            ((struct Lo3Bits *)st)->lo3 = 0;
            obj_set_id((struct FieldObj *)(*slotB), (*slotB)->index == 0 ? 0x1001 : 0x1002);
            ((struct Bits8 *)&(*slotB)->flags.bytes.b212)->b6 = 0;
            obj_init_motion((struct FieldObj *)(*slotB), 0, -1, -1);
            (*slotB)->jumpStartZ = obj->subA->posZ;
        }

        if (obj->timer26E != 0x30)
            break;
        slotB2 = &obj->subB;
        if ((*slotB2)->jumpFrame != -1)
            break;
        slotA = &obj->subA;
        (*slotA)->action++;
        (*slotB2)->action++;
        ((struct Bits8 *)&(*slotB2)->flags.bytes.b212)->b6 = 0;
        ((struct Bits8 *)&obj->flags208)->b0 = 1;
        ((struct PairSprite *)(*slotA)->sprite)->half4 = 0x100;
        ((struct PairSprite *)(*slotA)->sprite)->half6 = 0x100;
        (*slotA)->spriteOfsY = 0;
        ((struct Lo3Bits *)&(*slotB2)->flags.bytes.b214)->lo3 = 3;
        ((struct Lo3Bits *)&(*slotA)->flags.bytes.b214)->lo3 = 3;
        {
            struct FieldObj *mover = *slotB2;

            if (mover->index == 0)
            {
                obj_set_id((struct FieldObj *)mover, 0x1001);
                obj_set_id((struct FieldObj *)(*slotA), 0x1002);
            }
            else
            {
                obj_set_id((struct FieldObj *)mover, 0x1002);
                obj_set_id((struct FieldObj *)(*slotA), 0x1001);
            }
        }
        obj->timer26E = 8;
        break;
    }
    case 0x84:
    case 0x8C:
        if (--obj->timer26E == 0)
        {
            struct FieldObj **slotA = &obj->subA;

            (*slotA)->action++;
            obj->subB->action++;
            (*slotA)->touch.bits.dir += 4;
            obj_init_motion((struct FieldObj *)(*slotA), 0x27A, 0x75, -1);
            ((struct Lo3Bits *)&(*slotA)->flags.bytes.b214)->lo3 = 1;
        }
        break;
    case 0x85:
    case 0x8D:
    {
        struct FieldObj **slotA = &obj->subA;
        struct FieldObj *a;
        s32 entry;

        motion_obj_step_motion((struct FieldObj *)(*slotA));
        obj_advance_motion((struct FieldObj *)(*slotA));
        update_linked_pos((*slotA), obj->entries, 0, 0);
        a = *slotA;
        if ((entry = a->jumpFrame) != -1)
            break;
        a->action++;
        obj->subB->action++;
        {
            struct FieldObj *a2 = *slotA;
            obj_set_id((struct FieldObj *)a2, a2->index == 0 ? 0x1066 : 0x1084);
        }
        obj->timer26E = 0x3C;
        set_slot_value((*slotA)->index == 0 ? 0xF0 : 0xFE, entry);
        break;
    }
    case 0x86:
    case 0x8E:
        if (--obj->timer26E == 0)
        {
            struct FieldObj **slotB = &obj->subB;
            struct FieldObj **slotA;
            struct FieldObj **slot;

            struct FieldObj *b;

            {
                struct FieldObj *b2 = *slotB;
                slotA = &obj->subA;
                ((struct Lo3Bits *)&(*slotA)->flags.bytes.b214)->lo3 = 3;
                ((struct Lo3Bits *)&b2->flags.bytes.b214)->lo3 = 3;
            }

            b = *slotB;
            if (b->index == 0)
            {
                obj_set_id((struct FieldObj *)b, 0x1001);
                obj_set_id((struct FieldObj *)(*slotA), 0x1002);
            }
            else
            {
                obj_set_id((struct FieldObj *)b, 0x1002);
                obj_set_id((struct FieldObj *)(*slotA), 0x1001);
            }
            slot = &obj->subB;
            (*slot)->flags.bits.unk20D_6 = 0;
            if (!(obj->flags209 & 0x40))
            {
                struct FieldObj *a;
                struct FieldObj *mover = *slot;

                a = obj->subA;
                contacts_obj_start_move((struct MoveObj *)mover, 1, 0, a->posX / 0x100, a->posY / 0x100,
                                        a->posZ / 0x100, mover->moveSpeed);
            }
            obj->subA->action++;
            obj->subB->action++;
        }
        break;
    case 0x87:
    case 0x8F:
    {
        struct FieldObj **slotB = &obj->subB;

        if (!((overlaps_entry_lists(obj, (*slotB)) ||
               ((*slotB)->zOffset != 0 && (*slotB)->standingOn == -1)) &&
              obj_flags_2b5_07_set((struct FieldObj *)(*slotB))))
        {
            struct FieldObj **slotB2 = &obj->subB;
            struct FieldObj **slotA;
            u8 *fa;
            u8 *fb;
            u16 zero;

            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB2)) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_finish_move_step((struct FieldObj *)(*slotB2));
            fb = ((u8 *)(*slotB2)->u.bro.slot);
            slotA = &obj->subA;
            fa = ((u8 *)(*slotA)->u.bro.slot);
            zero = 0;
            fa[0] = zero;
            fb[0] = zero;
            {
                struct FieldObj *b = *slotB2;
                (*slotA)->action = zero;
                b->action = zero;
            }
            {
                struct FieldObj *b = *slotB2;
                ((struct Bits8 *)&(*slotA)->u.bro.flags.bytes.b358)->b3 = 0;
                ((struct Bits8 *)&b->u.bro.flags.bytes.b358)->b3 = 0;
            }
            {
                struct FieldObj *b = *slotB2;
                ((struct Bits8 *)&(*slotA)->u.bro.touch.bytes.b351)->b6 = 0;
                ((struct Bits8 *)&b->u.bro.touch.bytes.b351)->b6 = 0;
            }
            (*slotB2)->flags.bits.airborne = 0;
            (*slotB2)->flags.bits.unk20D_6 = 1;
            (*slotB2)->u.bro.flags.bits.onTileCorners = 0;
            ((struct Bits8 *)&obj->flags20B)->b7 = 0;
            ((struct Bits8 *)&obj->flags20A)->b3 = 0;
            pair_turn_and_sample(obj, 0);
        }
        else
        {
            advance_obj_motion((struct FieldObj *)(*slotB), (struct ShapeRef **)obj->entries);
            obj_advance_motion((struct FieldObj *)(*slotB));
            update_linked_pos((*slotB), obj->entries, 0, 0);
        }
        break;
    }
    }

    if (--obj->timer272 == 0)
        set_slot_value(0xD6, -1);
}
