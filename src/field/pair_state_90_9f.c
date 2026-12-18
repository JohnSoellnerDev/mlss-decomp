/* Pair linked-part setup and the B-part sequence for states 0x90 to 0x9F. */

#include "global.h"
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

/* Method slot 7 of a part's class table (part->vt): the callee gets the part plus thisOff. */
struct PairVt
{
    u8 filler0[0x38];
    s16 thisOff38;
    u16 pad3A;
          void (*fn3C)(void *self, s32 arg);
      u8 filler40[0x68 - 0x40];
      s16 thisOff68;
      u16 pad6A;
      u8 (*fn6C)(void *self);
  };

struct PairPart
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
    struct PairVt *vt;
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

struct PairObj
{
    u8 filler0[0x28];
    void *entries[(0xD0 - 0x28) / 4];
    u16 *keys; /* points at the held keys in gSys */
          u8 fillerD4[0xE4 - 0xD4];
      void *ptrE4;
      u8 fillerE8[0xFB - 0xE8];
    u8 flagsFB; /* bits 3-7: sprite priority for A */
    u8 fillerFC[0x100 - 0xFC];
    u16 field100;
          u8 filler102[0x124 - 0x102];
      u16 field124;
      u8 filler126[0x12A - 0x126];
      u8 state12A;
      u8 filler12B[0x200 - 0x12B];
    struct PairPart *subs[2];
    u8 flags208;
    u8 flags209;
    u8 flags20A;
    u8 flags20B;
          u8 filler20C[0x240 - 0x20C];
      s16 field240;
      u8 filler242[0x246 - 0x242];
    u8 flags246;
          u8 filler247[0x260 - 0x247];
      u8 field260;
    u8 field261;
    u8 filler262[0x264 - 0x262];
    u32 field264;
    u16 field268;
    u8 flags26A;
    u8 filler26B[0x26E - 0x26B];
          s16 field26E;
      u8 filler270[0x2B8 - 0x270];
      u8 flags2B8;
  };

/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct PairObj *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        obj_shift_state_slots((struct Obj *)obj->subs[0]);
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subs[0], 0, 0);
    }
    if ((which & 2) != 0)
    {
        obj_shift_state_slots((struct Obj *)obj->subs[1]);
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subs[1], (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

void pair_state_90_start(struct PairObj *obj)
{
    struct PairPart **pa;
    struct PairPart **pb;
    struct PairPart *a;
    u8 *fa;
    u8 *fb;
    u8 *spr;
    u16 zero;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    pb = &obj->subs[1];
    fb = (*pb)->frames;
    pa = &obj->subs[0];
    fa = (*pa)->frames;
    zero = 0;
    fa[0] = 0x10;
    fb[0] = 0x10;
    {
        struct PairPart *b = *pb;
        (*pa)->state4 = 0x90;
        b->state4 = 0x90;
    }
    {
        struct PairPart *b = *pb;
        ((struct Bits8 *)&(*pa)->flags351)->b6 = 1;
        ((struct Bits8 *)&b->flags351)->b6 = 1;
    }
    {
        struct PairPart *b = *pb;
        ((struct Bits8 *)&(*pa)->flags358)->b3 = 1;
        ((struct Bits8 *)&b->flags358)->b3 = 1;
    }
    ((struct Bits8 *)&(*pb)->flags20D)->b5 = 1;
    ((struct Bits8 *)&(*pb)->flags35A)->b1 = 1;
    obj_setup_aux_sprite((struct UnitObj *)(*pb), 2);

    obj->field26E = zero;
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

/* Sets up a pair of linked parts (obj->subs[0] left, obj->subs[1] right) when the pair
   starts: both show frame 0x11 and the same state, get the same flags, the right part
   gets its aux sprite, flags208 bit 0 is cleared, both parts get their object
   ids (0x1034 left, 0x1040 right), and slot 0x87 is set to -1. */
void pair_start_linked_parts(struct PairObj *obj)
{
    struct PairPart **left;
    struct PairPart **right;
    u8 *leftFrames;
    u8 *rightFrames;
    u16 zero;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    right = &obj->subs[1];
    rightFrames = (*right)->frames;
    left = &obj->subs[0];
    leftFrames = (*left)->frames;
    zero = 0;
    leftFrames[0] = 0x11;
    rightFrames[0] = 0x11;
    {
        struct PairPart *b = *right;
        (*left)->state4 = 0x98;
        b->state4 = 0x98;
    }
    {
        struct PairPart *b = *right;
        ((struct Bits8 *)&(*left)->flags351)->b6 = 1;
        ((struct Bits8 *)&b->flags351)->b6 = 1;
    }
    {
        struct PairPart *b = *right;
        ((struct Bits8 *)&(*left)->flags358)->b3 = 1;
        ((struct Bits8 *)&b->flags358)->b3 = 1;
    }
    ((struct Bits8 *)&(*right)->flags20D)->b5 = 1;
    ((struct Bits8 *)&(*right)->flags35A)->b1 = 1;
    obj_setup_aux_sprite((struct UnitObj *)(*right), 2);

    obj->field26E = zero;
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
/* One frame of the pair's sequence for states 0x90-0x9F. Subs[0] and subs[1] are the two bros.
 * States 0x90/0x98 play the timed table steps (field26E counts to 60 ticks) and end on a held key
 * or the timeout; the other states wait for each part's sprite or motion to finish, then move on. */
void pair_b_state_90_9f_step(struct PairObj *obj)
{
    s32 finished = 0;

    pair_call_entry_routine(obj, (struct PairSub *)obj->subs[0]);
    pair_call_entry_routine(obj, (struct PairSub *)obj->subs[1]);
    switch (obj->subs[1]->state4)
    {
    case 0x90:
    case 0x98:
    {
        struct PairPart **slotB;

        if (obj->field26E < 0x3C)
        {
            const u16 *entry;
            s32 i;
            s32 count;

            obj->field26E++;
            count = 4;
            if (obj->subs[1]->state4 == 0x90)
                entry = gTableEntries90;
            else
                entry = gTableEntries98;
            for (i = 0; i < count; i++, entry += 3)
            {
                if (entry[0] == obj->field26E)
                {
                    struct PairPart **slot = &obj->subs[1];
                    struct PairPart *partA;

                    obj_load_record((struct RecObj *)(*slot)->rec, entry[1], 0, (void (*)(void *, s32))0, 0);
                    partA = obj->subs[0];
                    partA->field239 = ((struct PairSprite *)partA->sprite)->prio20 = entry[2];
                    if (obj->field26E == 0x3B)
                    {
                        sound_stop_song((*slot)->broIndex == 0 ? 0x157 : 0x87);
                        set_slot_value((*slot)->broIndex == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        if (*obj->keys & ((struct PairFrames *)obj->subs[1]->frames)->half4)
            break;
        slotB = &obj->subs[1];
        if (obj->field26E < 0x3C)
        {
            sound_stop_song((*slotB)->broIndex == 0 ? 0x157 : 0x87);
            finished = 1;
        }
        else
        {
            sound_stop_song((*slotB)->broIndex == 0 ? 0x158 : 0x156);
            (*slotB)->state4++;
            obj->subs[0]->state4++;
            (*slotB)->vt->fn3C((u8 *)*slotB + (*slotB)->vt->thisOff38, 1);
            ((struct Bits12 *)&(*slotB)->sprite[0x12])->b12 = 1;
            set_slot_value((*slotB)->broIndex == 0 ? 0x9C : 0x9A, -1);
        }
        break;
    }
    case 0x91:
    case 0x99:
    {
        struct PairPart **slotB = &obj->subs[1];

        if ((*slotB)->sprite[0x12] & 8)
        {
            ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 0;
            (*slotB)->state4++;
            obj->subs[0]->state4++;
            obj_load_record((struct RecObj *)(*slotB)->rec, 5, 0, (void (*)(void *, s32))0, 0);
            ((struct Bits12 *)&(*slotB)->rec[0x12])->b12 = 1;
        }
        break;
    }
    case 0x92:
    case 0x9A:
    {
        struct PairPart **slotB = &obj->subs[1];
        u8 *rec = (*slotB)->rec;
        struct PairPart **slotA;
        struct PairPart *partA;

        if (rec[0x21] != 5 || !(rec[0x12] & 8))
            break;
        slotA = &obj->subs[0];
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
        struct PairPart **slotA = &obj->subs[0];
        struct PairPart **slotB;
        struct PairPart *partA;

        motion_obj_step_motion((struct FieldObj *)(*slotA));
        obj_advance_motion((struct FieldObj *)(*slotA));
        update_linked_pos((struct Obj *)(*slotA), (struct Obj **)obj->entries, 0, 0);
        partA = *slotA;
        if (partA->field25C == -1)
        {
            partA->state4++;
            slotB = &obj->subs[1];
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
            obj->field26E = 8;
        }
        break;
    }
    case 0x94:
    case 0x9C:
        if (--obj->field26E == 0)
        {
            struct PairPart **slotA = &obj->subs[0];

            ((struct Lo3BitsP *)&(*slotA)->cell24)->lo3 += 4;
            obj_init_motion((struct FieldObj *)(*slotA), 0x27A, 0x75, -1);
            ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 1;
            (*slotA)->state4++;
            obj->subs[1]->state4++;
        }
        break;
    case 0x95:
    case 0x9D:
    {
        struct PairPart **slotA = &obj->subs[0];
        struct PairPart **slotB;
        struct PairPart *partA;

        motion_obj_step_motion((struct FieldObj *)(*slotA));
        obj_advance_motion((struct FieldObj *)(*slotA));
        update_linked_pos((struct Obj *)(*slotA), (struct Obj **)obj->entries, 0, 0);
        partA = *slotA;
        if (partA->field25C == -1)
        {
            obj_set_id((struct UnitObj *)partA, partA->broIndex == 0 ? 0x1066 : 0x1084);
            (*slotA)->state4++;
            slotB = &obj->subs[1];
            (*slotB)->state4++;
            obj->field26E = 0x3C;
            sound_stop_song((*slotB)->broIndex == 0 ? 0x9C : 0x9A);
            set_slot_value((*slotA)->broIndex == 0 ? 0xF0 : 0xFE, -1);
        }
        break;
    }
    case 0x96:
    case 0x9E:
        if (--obj->field26E == 0)
            finished = 1;
        break;
    case 0x97:
    case 0x9F:
    {
        struct PairPart **slotB = &obj->subs[1];

        if ((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slotB)) == 0 && ((*slotB)->unk18 == 0 || (*slotB)->unk1 != -1))
            || obj_flags_2b5_07_set((struct FieldObj *)(*slotB)) == 0)
        {
            struct PairPart **slotA;
            struct PairPart **slotB2;
            struct PairPart *subA;
            struct PairPart *subB;
            struct PairPart *subA2;
            struct PairPart *subB2;
            struct PairPart *subA3;
            struct PairPart *subB3;
            struct PairFrames *framesA;
            struct PairFrames *framesB;

            slotB2 = &obj->subs[1];
            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB2)) == 1)
            {
                obj->subs[1]->posX &= ~0xFF;
                obj->subs[1]->posY &= ~0xFF;
            }
            obj_finish_move_step((struct FieldObj *)(*slotB2));
            framesB = (struct PairFrames *)(*slotB2)->frames;
            slotA = &obj->subs[0];
            framesA = (struct PairFrames *)(*slotA)->frames;
            framesA->byte0 = 0;
            framesB->byte0 = 0;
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
        struct PairPart *subA;
        struct PairPart *subA2;
        struct PairPart *subA3;

        ((struct Bits8 *)&obj->flags208)->b0 = 1;
        ((struct Bits8 *)&obj->flags20B)->b7 = 0;
        subA = obj->subs[0];
        if (subA->broIndex == 0)
            subA->state4 = obj->subs[1]->state4 = 0x9F;
        else
            subA->state4 = obj->subs[1]->state4 = 0x97;
        ((struct Lo3Bits *)&obj->subs[1]->state214)->lo3 = 3;
        ((struct Lo3Bits *)&obj->subs[0]->state214)->lo3 = 3;
        subA2 = obj->subs[0];
        if (subA2->broIndex == 0)
        {
            obj_set_id((struct UnitObj *)subA2, 0x1001);
            obj_set_id((struct UnitObj *)obj->subs[1], 0x1002);
        }
        else
        {
            obj_set_id((struct UnitObj *)subA2, 0x1002);
            obj_set_id((struct UnitObj *)obj->subs[1], 0x1001);
        }
        unlink_d54((struct ObjNode *)obj->subs[1]->rec);
        subA3 = obj->subs[0];
        subA3->field239 = ((struct PairSprite *)subA3->sprite)->prio20 = obj->flagsFB >> 3;
        ((struct Bits8 *)&obj->subs[1]->flags20D)->b6 = 0;
        if (!(obj->flags209 & 0x40))
            contacts_obj_start_move((struct MoveObj *)obj->subs[1], 1, 0, obj->subs[0]->posX / 0x100, obj->subs[0]->posY / 0x100,
                obj->subs[0]->posZ / 0x100, obj->field100);
    }
}
