/* Pair starts for states 0x61 and 0x4D and the timed join of B onto A. */

#include "global.h"
#include "struct/room.h"
#include "struct/lo3_bits.h"
#include "struct/bits12.h"
#include "struct/pair_sprite.h"
#include "structs.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "field/pair_state_4d_64.h"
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

/* Starts the pair's state 0x61 (bro 0 leads) or 0x4D (bro 1 leads) for both bros: steps A's
   animation, marks both parts busy, attaches B's aux sprite, copies B's low cell bits to A, then
   gives B its animation id and plays the leading bro's sound (0x157 or 0x87). */
void init_sub_pair(struct Room *obj)
{
    struct PairSub **partA;
    struct PairSub **partB;
    u16 zero = 0;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    if (obj->subA->broIndex == 0)
    {
        struct PairSub *b = obj->subB;
        obj->subA->state4 = 0x61;
        b->state4 = 0x61;
    }
    else
    {
        struct PairSub *b = obj->subB;
        obj->subA->state4 = 0x4D;
        b->state4 = 0x4D;
    }

    partB = &obj->subB;
    {
        struct PairSub *b = *partB;
        partA = &obj->subA;
        (*partA)->flags351 |= 0x40;
        b->flags351 |= 0x40;
    }
    {
        struct PairSub *b = *partB;
        (*partA)->flags358 |= 0x08;
        b->flags358 |= 0x08;
    }
    ((struct Bits8 *)&(*partB)->flags20D)->b5 = 1;
    ((struct Bits8 *)&(*partB)->flags35A)->b1 = 1;
    obj_setup_aux_sprite((struct UnitObj *)(*partB), 2);
    obj->timer26E = zero;
    ((struct Bits8 *)&obj->flags20B)->b7 = 1;
    ((struct Bits8 *)&obj->flags20A)->b3 = 1;

    ((struct Lo3Bits *)&(*partA)->cell24)->lo3 = ((u32)(*partB)->cell24 << 29) >> 29;
    ((struct Lo3Bits *)&(*partB)->state214)->lo3 = 4;

    obj_set_id((struct UnitObj *)(*partB), (*partA)->broIndex == 0 ? 0x1040 : 0x1026);
    set_slot_value((*partB)->broIndex == 0 ? 0x157 : 0x87, -1); /* plays a sound */
}

extern const u16 gTableEntriesOther4d[];
extern const u16 gTableEntries904d[];
/* Pair states 0x4D-0x50 (and 0x61-0x64): the timed join of part B onto part A. While the
   timer (field26E) runs it plays the table of effects, then moves B onto A and, once B has
   arrived, finishes the join and hands the pair back to the normal states. */
void pair_b_state_4d_64_step(struct Room *pair)
{
    switch (pair->subB->state4)
    {
    case 0x4D:
    case 0x61:
    {
        struct PairSub **slotB;

        if (pair->timer26E < 0x3C)
        {
            const u16 *entry;
            s32 i;
            s32 count;

            pair->timer26E++;
            count = 4;
            if (pair->subB->state4 == 0x90)
                entry = gTableEntries904d;
            else
                entry = gTableEntriesOther4d;
            for (i = 0; i < count; i++, entry += 3)
            {
                if (entry[0] == pair->timer26E)
                {
                    struct PairSub **slot = &pair->subB;
                    struct PairSub *partA;

                    obj_load_record((struct RecObj *)(*slot)->rec, entry[1], 0, (void (*)(void *, s32))0, 0);
                    partA = pair->subA;
                    partA->field239 = ((struct PairSprite *)partA->sprite)->prio20 = entry[2];
                    if (pair->timer26E == 0x3B)
                    {
                        sound_stop_song((*slot)->broIndex == 0 ? 0x157 : 0x87);
                        set_slot_value((*slot)->broIndex == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        if (*pair->keys & *(u16 *)(pair->subB->frames + 4))
            break;
        slotB = &pair->subB;
        if (pair->timer26E < 0x3C)
        {
            sound_stop_song((*slotB)->broIndex == 0 ? 0x157 : 0x87);
            unlink_d54((struct ObjNode *)(*slotB)->rec);
            ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 3;
            obj_set_id((struct UnitObj *)(*slotB), pair->subA->broIndex == 0 ? 0x1002 : 0x1001);
            ((struct Bits8 *)&(*slotB)->flags20D)->b6 = 0;
            contacts_obj_start_move((struct MoveObj *)(*slotB), 1, 0, pair->subA->posX / 0x100, pair->subA->posY / 0x100,
                pair->subA->posZ / 0x100, (*slotB)->speed23E);
            (*slotB)->state4 += 3;
            pair->subA->state4 += 3;
        }
        else
        {
            sound_stop_song((*slotB)->broIndex == 0 ? 0x158 : 0x156);
            (*slotB)->state4++;
            pair->subA->state4++;
            (*slotB)->vt->step38.fn((u8 *)*slotB + (*slotB)->vt->step38.offset, 1);
            ((struct Bits12 *)&(*slotB)->sprite[0x12])->b12 = 1;
            set_slot_value((*slotB)->broIndex == 0 ? 0x9C : 0x9A, -1);
        }
        break;
    }
    case 0x4E:
    case 0x62:
    {
        struct PairSub **slot = &pair->subB;

        if ((*slot)->sprite[0x12] & 8)
        {
            pair->timer26E = 0x28;
            ((struct Lo3Bits *)&(*slot)->state214)->lo3 = 0;
            (*slot)->state4++;
            pair->subA->state4++;
            obj_load_record((struct RecObj *)(*slot)->rec, 5, 0, (void (*)(void *, s32))0, 0);
            ((struct Bits12 *)&(*slot)->rec[0x12])->b12 = 1;
        }
        break;
    }
    case 0x4F:
    case 0x63:
    {
        u8 *rec = pair->subB->rec;
        struct PairSub **slotB;

        if (rec[0x21] == 5 && (rec[0x12] & 8))
            obj_load_record((struct RecObj *)rec, 6, 0, (void (*)(void *, s32))0, 0);
        if (pair->timer26E != 0 && --pair->timer26E == 0)
        {
            slotB = &pair->subB;
            unlink_d54((struct ObjNode *)(*slotB)->rec);
            ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 3;
            obj_set_id((struct UnitObj *)(*slotB), pair->subA->broIndex == 0 ? 0x1002 : 0x1001);
            contacts_obj_start_move((struct MoveObj *)(*slotB), 1, 0, pair->subA->posX / 0x100, pair->subA->posY / 0x100, 0,
                (*slotB)->speed23E);
            (*slotB)->state4++;
            pair->subA->state4++;
            sound_stop_song((*slotB)->broIndex == 0 ? 0x157 : 0x87);
        }
        break;
    }
    case 0x50:
    case 0x64:
    {
        struct PairSub **slot = &pair->subB;

        if ((overlaps_entry_lists((struct SceneObj *)pair, (struct SubPart *)(*slot)) == 0 && ((*slot)->unk18 == 0 || (*slot)->unk1 != -1))
            || obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
        {
            struct PairSub **slotA;
            struct PairSub **slotB;
            struct PairSub *partA;
            struct PairSub *partB;
            struct PairSub *partA2;
            struct PairSub *partB2;
            struct PairSub *partA3;
            struct PairSub *partB3;

            slotB = &pair->subB;
            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB)) == 1)
            {
                pair->subB->posX &= ~0xFF;
                pair->subB->posY &= ~0xFF;
            }
            obj_finish_move_step((struct FieldObj *)(*slotB));
            partB = *slotB;
            slotA = &pair->subA;
            partA = *slotA;
            partA->state4 = 0;
            partB->state4 = 0;
            partB2 = *slotB;
            partA2 = *slotA;
            ((struct Bits8 *)&partA2->flags351)->b6 = 0;
            ((struct Bits8 *)&partB2->flags351)->b6 = 0;
            partB3 = *slotB;
            partA3 = *slotA;
            ((struct Bits8 *)&partA3->flags358)->b3 = 0;
            ((struct Bits8 *)&partB3->flags358)->b3 = 0;
            ((struct Bits8 *)&(*slotB)->flags20D)->b5 = 0;
            ((struct Bits8 *)&(*slotB)->flags20D)->b6 = 1;
            ((struct Bits8 *)&(*slotB)->flags35A)->b1 = 0;
            ((struct Bits8 *)&pair->flags20B)->b7 = 0;
            ((struct Bits8 *)&pair->flags20A)->b3 = 0;
            pair_turn_and_sample((struct SceneObj *)pair, 0);
        }
        else
        {
            advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)pair->entries);
            obj_advance_motion((struct FieldObj *)(*slot));
            update_linked_pos((struct Obj *)(*slot), (struct Obj **)pair->entries, 0, 0);
        }
        break;
    }
    }
}
