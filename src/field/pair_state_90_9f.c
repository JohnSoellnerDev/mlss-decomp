/* Pair linked-part setup and the B-part sequence for states 0x90 to 0x9F. */

#include "global.h"
#include "struct/room.h"
#include "struct/lo3_bits.h"
#include "struct/bits12.h"
#include "struct/pair_sprite.h"
#include "struct/pair_frames.h"
#include "struct/bit1.h"
#include "structs.h"
#include "field/obj_motion.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "field/pair_state_90_9f.h"
#include "struct/pair_vtbl.h"

struct PairSub
{
    u8 filler0;
    s8 unk1;
          u8 dir2; /* bits 5-7: facing/cell direction */
      u8 filler3;
      s16 state4;
    u8 filler6[0xC - 6];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 cell24;
    u8 filler25[0x2C - 0x25];
    s16 prevState2C; /* state4 of the previous state slot */
    u8 filler2E[0x54 - 0x2E];
    u8 broIndex; /* which bro this part is (0 or 1) */
    u8 filler55[0x20D - 0x55];
    u8 flags20D;
          u8 filler20E[0x20F - 0x20E];
      u8 flags20F;
    u8 flags210;
    u8 filler211[0x214 - 0x211];
    u8 state214;
    u8 filler215[0x230 - 0x215];
    s32 field230;
    s32 field234;
    u8 filler238[0x239 - 0x238];
    u8 field239;
    u8 filler23A[0x23E - 0x23A];
    u16 speed23E;
    u8 filler240[0x242 - 0x240];
    u16 field242;
    u16 field244;
          u8 filler246[0x258 - 0x246];
      s32 field258;
    s32 field25C;
    u16 field260;
          u8 filler262[0x270 - 0x262];
      s16 field270;
      u8 filler272[0x278 - 0x272];
      u16 field278;
      u8 filler27A[0x27C - 0x27A];
      u16 field27C;
      u8 filler27E[0x294 - 0x27E];
      u8 *sprite;
          u8 filler298[0x2B5 - 0x298];
      u8 flags2B5;
      u8 flags2B6;
      u8 filler2B7[0x338 - 0x2B7];
    struct PairVtbl *vt;
    u8 entryIdx;
    u8 filler33D[0x351 - 0x33D];
    u8 flags351;
    u8 filler352[0x358 - 0x352];
    u8 flags358;
    u8 filler359[0x35A - 0x359];
    u8 flags35A;
    u8 filler35B[0x368 - 0x35B];
    u8 *frames;
    u8 *rec; /* record object (obj_load_record) */
};


/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct Room *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        obj_shift_state_slots((struct Obj *)obj->subA);
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
    }
    if ((which & 2) != 0)
    {
        obj_shift_state_slots((struct Obj *)obj->subB);
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

void pair_state_90_start(struct Room *obj)
{
    struct PairSub **pa;
    struct PairSub **pb;
    struct PairSub *a;
    u8 *fa;
    u8 *fb;
    u8 *spr;
    u16 zero;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    pb = &obj->subB;
    fb = (*pb)->frames;
    pa = &obj->subA;
    fa = (*pa)->frames;
    zero = 0;
    fa[0] = 0x10;
    fb[0] = 0x10;
    {
        struct PairSub *b = *pb;
        (*pa)->state4 = 0x90;
        b->state4 = 0x90;
    }
    {
        struct PairSub *b = *pb;
        ((struct Bits8 *)&(*pa)->flags351)->b6 = 1;
        ((struct Bits8 *)&b->flags351)->b6 = 1;
    }
    {
        struct PairSub *b = *pb;
        ((struct Bits8 *)&(*pa)->flags358)->b3 = 1;
        ((struct Bits8 *)&b->flags358)->b3 = 1;
    }
    ((struct Bits8 *)&(*pb)->flags20D)->b5 = 1;
    ((struct Bits8 *)&(*pb)->flags35A)->b1 = 1;
    obj_setup_aux_sprite((struct UnitObj *)(*pb), 2);

    obj->timer26E = zero;
    ((struct Bit1 *)&obj->flags208)->bit0 = 0;
    ((struct Bits8 *)&obj->flags20B)->b7 = 1;
    ((struct Lo3Bits *)&(*pa)->state214)->lo3 = 4;
    obj_set_id((struct UnitObj *)(*pa), 0x104D);
    ((struct Lo3Bits *)&(*pb)->state214)->lo3 = 4;
    obj_set_id((struct UnitObj *)(*pb), 0x1026);
    a = *pa;
    spr = &a->sprite[0x20];
    {
        u32 prio = 8;
        *spr = prio;
        a->field239 = prio;
    }
    set_slot_value(0x157, -1);
}

/* Sets up a pair of linked parts (obj->subA left, obj->subB right) when the pair
   starts: both show frame 0x11 and the same state, get the same flags, the right part
   gets its aux sprite, flags208 bit 0 is cleared, both parts get their object
   ids (0x1034 left, 0x1040 right), and slot 0x87 is set to -1. */
void pair_start_linked_parts(struct Room *obj)
{
    struct PairSub **left;
    struct PairSub **right;
    u8 *leftFrames;
    u8 *rightFrames;
    u16 zero;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    right = &obj->subB;
    rightFrames = (*right)->frames;
    left = &obj->subA;
    leftFrames = (*left)->frames;
    zero = 0;
    leftFrames[0] = 0x11;
    rightFrames[0] = 0x11;
    {
        struct PairSub *b = *right;
        (*left)->state4 = 0x98;
        b->state4 = 0x98;
    }
    {
        struct PairSub *b = *right;
        ((struct Bits8 *)&(*left)->flags351)->b6 = 1;
        ((struct Bits8 *)&b->flags351)->b6 = 1;
    }
    {
        struct PairSub *b = *right;
        ((struct Bits8 *)&(*left)->flags358)->b3 = 1;
        ((struct Bits8 *)&b->flags358)->b3 = 1;
    }
    ((struct Bits8 *)&(*right)->flags20D)->b5 = 1;
    ((struct Bits8 *)&(*right)->flags35A)->b1 = 1;
    obj_setup_aux_sprite((struct UnitObj *)(*right), 2);

    obj->timer26E = zero;
    ((struct Bit1 *)&obj->flags208)->bit0 = 0;
    ((struct Bits8 *)&obj->flags20B)->b7 = 1;
    ((struct Lo3Bits *)&(*left)->state214)->lo3 = 4;
    obj_set_id((struct UnitObj *)(*left), 0x1034);
    ((struct Lo3Bits *)&(*right)->state214)->lo3 = 4;
    obj_set_id((struct UnitObj *)(*right), 0x1040);
    set_slot_value(0x87, -1);
}

extern const u16 gTableEntries90[];
extern const u16 gTableEntries98[];
/* One frame of the pair's sequence for states 0x90-0x9F. SubA and subB are the two bros.
 * States 0x90/0x98 play the timed table steps (field26E counts to 60 ticks) and end on a held key
 * or the timeout; the other states wait for each part's sprite or motion to finish, then move on. */
void pair_b_state_90_9f_step(struct Room *obj)
{
    s32 finished = 0;

    pair_call_entry_routine(obj, obj->subA);
    pair_call_entry_routine(obj, obj->subB);
    switch (obj->subB->state4)
    {
    case 0x90:
    case 0x98:
    {
        struct PairSub **slotB;

        if (obj->timer26E < 0x3C)
        {
            const u16 *entry;
            s32 i;
            s32 count;

            obj->timer26E++;
            count = 4;
            if (obj->subB->state4 == 0x90)
                entry = gTableEntries90;
            else
                entry = gTableEntries98;
            for (i = 0; i < count; i++, entry += 3)
            {
                if (entry[0] == obj->timer26E)
                {
                    struct PairSub **slot = &obj->subB;
                    struct PairSub *partA;

                    obj_load_record((struct RecObj *)(*slot)->rec, entry[1], 0, (void (*)(void *, s32))0, 0);
                    partA = obj->subA;
                    partA->field239 = ((struct PairSprite *)partA->sprite)->prio20 = entry[2];
                    if (obj->timer26E == 0x3B)
                    {
                        sound_stop_song((*slot)->broIndex == 0 ? 0x157 : 0x87);
                        set_slot_value((*slot)->broIndex == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        if (*obj->keys & ((struct PairFrames *)obj->subB->frames)->keys)
            break;
        slotB = &obj->subB;
        if (obj->timer26E < 0x3C)
        {
            sound_stop_song((*slotB)->broIndex == 0 ? 0x157 : 0x87);
            finished = 1;
        }
        else
        {
            sound_stop_song((*slotB)->broIndex == 0 ? 0x158 : 0x156);
            (*slotB)->state4++;
            obj->subA->state4++;
            (*slotB)->vt->step38.fn((u8 *)*slotB + (*slotB)->vt->step38.offset, 1);
            ((struct Bits12 *)&(*slotB)->sprite[0x12])->b12 = 1;
            set_slot_value((*slotB)->broIndex == 0 ? 0x9C : 0x9A, -1);
        }
        break;
    }
    case 0x91:
    case 0x99:
    {
        struct PairSub **slotB = &obj->subB;

        if ((*slotB)->sprite[0x12] & 8)
        {
            ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 0;
            (*slotB)->state4++;
            obj->subA->state4++;
            obj_load_record((struct RecObj *)(*slotB)->rec, 5, 0, (void (*)(void *, s32))0, 0);
            ((struct Bits12 *)&(*slotB)->rec[0x12])->b12 = 1;
        }
        break;
    }
    case 0x92:
    case 0x9A:
    {
        struct PairSub **slotB = &obj->subB;
        u8 *rec = (*slotB)->rec;
        struct PairSub **slotA;
        struct PairSub *partA;

        if (rec[0x21] != 5 || !(rec[0x12] & 8))
            break;
        slotA = &obj->subA;
        (*slotA)->state4++;
        (*slotB)->state4++;
        obj_set_id((struct UnitObj *)(*slotA), (*slotA)->broIndex == 0 ? 0x1035 : 0x104E);
        unlink_d54((struct ObjNode *)(*slotB)->rec);
        partA = *slotA;
        partA->field239 = ((struct PairSprite *)partA->sprite)->prio20 = obj->flagsFB >> 3;
        obj_init_motion((struct FieldObj *)(*slotA), 0x52C, 0x75, -1);
        set_slot_value((*slotA)->broIndex == 0 ? 0x11 : 0x23, -1);
        break;
    }
    case 0x93:
    case 0x9B:
    {
        struct PairSub **slotA = &obj->subA;
        struct PairSub **slotB;
        struct PairSub *partA;

        motion_obj_step_motion((struct FieldObj *)(*slotA));
        obj_advance_motion((struct FieldObj *)(*slotA));
        update_linked_pos((struct Obj *)(*slotA), (struct Obj **)obj->entries, 0, 0);
        partA = *slotA;
        if (partA->field25C == -1)
        {
            partA->state4++;
            slotB = &obj->subB;
            (*slotB)->state4++;
            ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 3;
            ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 3;
            partA = *slotA;
            if (partA->broIndex == 0)
            {
                obj_set_id((struct UnitObj *)partA, 0x1001);
                obj_set_id((struct UnitObj *)(*slotB), 0x1002);
            }
            else
            {
                obj_set_id((struct UnitObj *)partA, 0x1002);
                obj_set_id((struct UnitObj *)(*slotB), 0x1001);
            }
            obj->timer26E = 8;
        }
        break;
    }
    case 0x94:
    case 0x9C:
        if (--obj->timer26E == 0)
        {
            struct PairSub **slotA = &obj->subA;

            ((struct Lo3BitsP *)&(*slotA)->cell24)->lo3 += 4;
            obj_init_motion((struct FieldObj *)(*slotA), 0x27A, 0x75, -1);
            ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 1;
            (*slotA)->state4++;
            obj->subB->state4++;
        }
        break;
    case 0x95:
    case 0x9D:
    {
        struct PairSub **slotA = &obj->subA;
        struct PairSub **slotB;
        struct PairSub *partA;

        motion_obj_step_motion((struct FieldObj *)(*slotA));
        obj_advance_motion((struct FieldObj *)(*slotA));
        update_linked_pos((struct Obj *)(*slotA), (struct Obj **)obj->entries, 0, 0);
        partA = *slotA;
        if (partA->field25C == -1)
        {
            obj_set_id((struct UnitObj *)partA, partA->broIndex == 0 ? 0x1066 : 0x1084);
            (*slotA)->state4++;
            slotB = &obj->subB;
            (*slotB)->state4++;
            obj->timer26E = 0x3C;
            sound_stop_song((*slotB)->broIndex == 0 ? 0x9C : 0x9A);
            set_slot_value((*slotA)->broIndex == 0 ? 0xF0 : 0xFE, -1);
        }
        break;
    }
    case 0x96:
    case 0x9E:
        if (--obj->timer26E == 0)
            finished = 1;
        break;
    case 0x97:
    case 0x9F:
    {
        struct PairSub **slotB = &obj->subB;

        if ((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slotB)) == 0 && ((*slotB)->unk18 == 0 || (*slotB)->unk1 != -1))
            || obj_flags_2b5_07_set((struct FieldObj *)(*slotB)) == 0)
        {
            struct PairSub **slotA;
            struct PairSub **slotB2;
            struct PairSub *subA;
            struct PairSub *subB;
            struct PairSub *subA2;
            struct PairSub *subB2;
            struct PairSub *subA3;
            struct PairSub *subB3;
            struct PairFrames *framesA;
            struct PairFrames *framesB;

            slotB2 = &obj->subB;
            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB2)) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_finish_move_step((struct FieldObj *)(*slotB2));
            framesB = (struct PairFrames *)(*slotB2)->frames;
            slotA = &obj->subA;
            framesA = (struct PairFrames *)(*slotA)->frames;
            framesA->count = 0;
            framesB->count = 0;
            subB = *slotB2;
            subA = *slotA;
            subA->state4 = 0;
            subB->state4 = 0;
            subB2 = *slotB2;
            subA2 = *slotA;
            ((struct Bits8 *)&subA2->flags358)->b3 = 0;
            ((struct Bits8 *)&subB2->flags358)->b3 = 0;
            subB3 = *slotB2;
            subA3 = *slotA;
            ((struct Bits8 *)&subA3->flags351)->b6 = 0;
            ((struct Bits8 *)&subB3->flags351)->b6 = 0;
            ((struct Bits8 *)&(*slotB2)->flags20D)->b5 = 0;
            ((struct Bits8 *)&(*slotB2)->flags20D)->b6 = 1;
            ((struct Bits8 *)&(*slotB2)->flags35A)->b1 = 0;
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

    if (finished)
    {
        struct PairSub *subA;
        struct PairSub *subA2;
        struct PairSub *subA3;

        ((struct Bits8 *)&obj->flags208)->b0 = 1;
        ((struct Bits8 *)&obj->flags20B)->b7 = 0;
        subA = obj->subA;
        if (subA->broIndex == 0)
            subA->state4 = obj->subB->state4 = 0x9F;
        else
            subA->state4 = obj->subB->state4 = 0x97;
        ((struct Lo3Bits *)&obj->subB->state214)->lo3 = 3;
        ((struct Lo3Bits *)&obj->subA->state214)->lo3 = 3;
        subA2 = obj->subA;
        if (subA2->broIndex == 0)
        {
            obj_set_id((struct UnitObj *)subA2, 0x1001);
            obj_set_id((struct UnitObj *)obj->subB, 0x1002);
        }
        else
        {
            obj_set_id((struct UnitObj *)subA2, 0x1002);
            obj_set_id((struct UnitObj *)obj->subB, 0x1001);
        }
        unlink_d54((struct ObjNode *)obj->subB->rec);
        subA3 = obj->subA;
        subA3->field239 = ((struct PairSprite *)subA3->sprite)->prio20 = obj->flagsFB >> 3;
        ((struct Bits8 *)&obj->subB->flags20D)->b6 = 0;
        if (!(obj->flags209 & 0x40))
            contacts_obj_start_move((struct MoveObj *)obj->subB, 1, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100,
                obj->subA->posZ / 0x100, obj->move100);
    }
}
