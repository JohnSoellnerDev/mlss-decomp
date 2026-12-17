#include "global.h"
#include "structs.h"
#include "struct/lo3_bits.h"
#include "struct/bits12.h"
#include "struct/pair_sprite.h"
#include "struct/pair_frames.h"
#include "struct/pair_vt_slot.h"
#include "struct/bit1.h"
#include "struct/bits246.h"
#include "field/map_loader.h"
#include "field/obj_motion.h"
#include "field/pair_setup.h"
#include "field/pair_state_4d_64.h"
#include "field/pair_state_90_9f.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "scene/scene_modes.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "field/obj_move.h"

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

struct Lo3BitsU
{
    u32 lo3 : 3;
    u32 rest : 5;
} __attribute__((packed));

/* PairPart's flag bytes seen as bitfields. */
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

  struct PairFlags2B8
  {
      u8 lo4 : 4;
      u8 bit4 : 1;
      u8 rest : 3;
  };


static inline void set_bit1_26A(struct PairObj *obj, u32 v)
{
    ((struct Bit1 *)&obj->flags26A)->b1 = v;
}

/* Facing, slot shift and animation step for A at the start of a pair state. */
static inline void pair_start_anim(struct PairObj *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    obj_shift_state_slots((struct Obj *)obj->subs[0]);
    advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subs[0], 0, 0);
}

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

void sub_08039A14(struct PairObj *obj)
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
void sub_08039B70(struct PairObj *obj)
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

/* Starts the pair's state 0x61 (bro 0 leads) or 0x4D (bro 1 leads) for both bros: steps A's
   animation, marks both parts busy, attaches B's aux sprite, copies B's low cell bits to A, then
   gives B its animation id and plays the leading bro's sound (0x157 or 0x87). */
void init_sub_pair(struct PairObj *obj)
{
    struct PairPart **partA;
    struct PairPart **partB;
    u16 zero = 0;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    if (obj->subs[0]->broIndex == 0)
    {
        struct PairPart *b = obj->subs[1];
        obj->subs[0]->state4 = 0x61;
        b->state4 = 0x61;
    }
    else
    {
        struct PairPart *b = obj->subs[1];
        obj->subs[0]->state4 = 0x4D;
        b->state4 = 0x4D;
    }

    partB = &obj->subs[1];
    {
        struct PairPart *b = *partB;
        partA = &obj->subs[0];
        (*partA)->flags351 |= 0x40;
        b->flags351 |= 0x40;
    }
    {
        struct PairPart *b = *partB;
        (*partA)->flags358 |= 0x08;
        b->flags358 |= 0x08;
    }
    ((struct Bits8 *)&(*partB)->flags20D)->b5 = 1;
    ((struct Bits8 *)&(*partB)->flags35A)->b1 = 1;
    obj_setup_aux_sprite((struct UnitObj *)(*partB), 2);
    obj->field26E = zero;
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
void pair_b_state_4d_64_step(struct PairObj *pair)
{
    switch (pair->subs[1]->state4)
    {
    case 0x4D:
    case 0x61:
    {
        struct PairPart **slotB;

        if (pair->field26E < 0x3C)
        {
            const u16 *entry;
            s32 i;
            s32 count;

            pair->field26E++;
            count = 4;
            if (pair->subs[1]->state4 == 0x90)
                entry = gTableEntries904d;
            else
                entry = gTableEntriesOther4d;
            for (i = 0; i < count; i++, entry += 3)
            {
                if (entry[0] == pair->field26E)
                {
                    struct PairPart **slot = &pair->subs[1];
                    struct PairPart *partA;

                    obj_load_record((struct RecObj *)(*slot)->rec, entry[1], 0, (void (*)(void *, s32))0, 0);
                    partA = pair->subs[0];
                    partA->field239 = ((struct PairSprite *)partA->sprite)->prio20 = entry[2];
                    if (pair->field26E == 0x3B)
                    {
                        sound_stop_song((*slot)->broIndex == 0 ? 0x157 : 0x87);
                        set_slot_value((*slot)->broIndex == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        if (*pair->keys & *(u16 *)(pair->subs[1]->frames + 4))
            break;
        slotB = &pair->subs[1];
        if (pair->field26E < 0x3C)
        {
            sound_stop_song((*slotB)->broIndex == 0 ? 0x157 : 0x87);
            unlink_d54((struct ObjNode *)(*slotB)->rec);
            ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 3;
            obj_set_id((struct UnitObj *)(*slotB), pair->subs[0]->broIndex == 0 ? 0x1002 : 0x1001);
            ((struct Bits8 *)&(*slotB)->flags20D)->b6 = 0;
            contacts_obj_start_move((struct MoveObj *)(*slotB), 1, 0, pair->subs[0]->posX / 0x100, pair->subs[0]->posY / 0x100,
                pair->subs[0]->posZ / 0x100, (*slotB)->speed23E);
            (*slotB)->state4 += 3;
            pair->subs[0]->state4 += 3;
        }
        else
        {
            sound_stop_song((*slotB)->broIndex == 0 ? 0x158 : 0x156);
            (*slotB)->state4++;
            pair->subs[0]->state4++;
            (*slotB)->vt->fn3C((u8 *)*slotB + (*slotB)->vt->thisOff38, 1);
            ((struct Bits12 *)&(*slotB)->sprite[0x12])->b12 = 1;
            set_slot_value((*slotB)->broIndex == 0 ? 0x9C : 0x9A, -1);
        }
        break;
    }
    case 0x4E:
    case 0x62:
    {
        struct PairPart **slot = &pair->subs[1];

        if ((*slot)->sprite[0x12] & 8)
        {
            pair->field26E = 0x28;
            ((struct Lo3Bits *)&(*slot)->state214)->lo3 = 0;
            (*slot)->state4++;
            pair->subs[0]->state4++;
            obj_load_record((struct RecObj *)(*slot)->rec, 5, 0, (void (*)(void *, s32))0, 0);
            ((struct Bits12 *)&(*slot)->rec[0x12])->b12 = 1;
        }
        break;
    }
    case 0x4F:
    case 0x63:
    {
        u8 *rec = pair->subs[1]->rec;
        struct PairPart **slotB;

        if (rec[0x21] == 5 && (rec[0x12] & 8))
            obj_load_record((struct RecObj *)rec, 6, 0, (void (*)(void *, s32))0, 0);
        if (pair->field26E != 0 && --pair->field26E == 0)
        {
            slotB = &pair->subs[1];
            unlink_d54((struct ObjNode *)(*slotB)->rec);
            ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 3;
            obj_set_id((struct UnitObj *)(*slotB), pair->subs[0]->broIndex == 0 ? 0x1002 : 0x1001);
            contacts_obj_start_move((struct MoveObj *)(*slotB), 1, 0, pair->subs[0]->posX / 0x100, pair->subs[0]->posY / 0x100, 0,
                (*slotB)->speed23E);
            (*slotB)->state4++;
            pair->subs[0]->state4++;
            sound_stop_song((*slotB)->broIndex == 0 ? 0x157 : 0x87);
        }
        break;
    }
    case 0x50:
    case 0x64:
    {
        struct PairPart **slot = &pair->subs[1];

        if ((overlaps_entry_lists((struct SceneObj *)pair, (struct SubPart *)(*slot)) == 0 && ((*slot)->unk18 == 0 || (*slot)->unk1 != -1))
            || obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
        {
            struct PairPart **slotA;
            struct PairPart **slotB;
            struct PairPart *partA;
            struct PairPart *partB;
            struct PairPart *partA2;
            struct PairPart *partB2;
            struct PairPart *partA3;
            struct PairPart *partB3;

            slotB = &pair->subs[1];
            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB)) == 1)
            {
                pair->subs[1]->posX &= ~0xFF;
                pair->subs[1]->posY &= ~0xFF;
            }
            obj_finish_move_step((struct FieldObj *)(*slotB));
            partB = *slotB;
            slotA = &pair->subs[0];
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

/* Resets the pair object's two sub-objects (subs[0] and subs[1]) to their starting animations, ids, flags and
 * positions, and clears the pair's own state. */
void reset_sub_pair(struct PairObj *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    {
        u8 *sub1Frames = obj->subs[1]->frames;
        obj->subs[0]->frames[0] = 0x13;
        sub1Frames[0] = 0x13;
    }
    {
        struct PairPart *sub1 = obj->subs[1];
        obj->subs[0]->state4 = 0xA1;
        sub1->state4 = 0xA1;
    }
    {
        struct PairPart *sub1 = obj->subs[1];
        ((struct Bits8 *)&obj->subs[0]->flags358)->b3 = 1;
        ((struct Bits8 *)&sub1->flags358)->b3 = 1;
    }
    {
        struct PairPart *sub1 = obj->subs[1];
        ((struct Lo3Bits *)&obj->subs[0]->state214)->lo3 = 1;
        ((struct Lo3Bits *)&sub1->state214)->lo3 = 1;
    }
    obj_set_id((struct UnitObj *)obj->subs[1], 0x1037);
    obj_set_id((struct UnitObj *)obj->subs[0], 0x104F);
    obj_refresh_anim_state((struct FieldObj *)obj->subs[1], 1, 1, -1);
    obj_refresh_anim_state((struct FieldObj *)obj->subs[0], 1, 2, -1);
    {
        struct PairPart *sub1 = obj->subs[1];
        ((struct Bits8 *)&obj->subs[0]->flags20D)->b3 = 0;
        ((struct Bits8 *)&sub1->flags20D)->b3 = 0;
    }
    obj->subs[0]->field242 = 0x99;
    obj->subs[0]->field244 = 0;
    obj->subs[0]->field230 = obj->subs[0]->field234 = obj->subs[1]->field230 = obj->subs[1]->field234 = -1;
    *(u32 *)&obj->subs[1]->state214 = (*(u32 *)&obj->subs[1]->state214 & 0xFFFE1FFF) | 0x1C000;
    obj->field26E = 0;
    obj->field264 = 0;
    obj->field268 = 0;
    obj->field261 = 0;
    ((struct Bits8 *)&obj->flags26A)->b2 = 0;
    *(u32 *)&obj->flags208 = (*(u32 *)&obj->flags208 & 0xFFFE7FFF) | 0x10000;
    ((struct Bits246 *)&obj->flags246)->mid3 = 7;
    set_slot_value(0x59, -1);
}

/* Sets the pair into its shifted-frame pose: updates facing and advances the pair, sets frame 0x12 and state
 * 0xA0 on both sub-parts, sets flag bit 3 on each, moves their frames 0x10/0x11 up to 0x12/0x15 and clears
 * the old slots, then sets the pair's mode bits. */
void shift_sub_pair_frames(struct PairObj *obj)
{
    struct PairPart **partA;
    struct PairPart **partB;
    u8 *flags;
    u8 *framesA;
    u8 *framesB;
    u8 zero;

    flags = &obj->flags208;
    *flags |= 0x10;
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 3);
    partB = &obj->subs[1];
    framesB = (*partB)->frames;
    partA = &obj->subs[0];
    framesA = (*partA)->frames;
    framesA[0] = 0x12;
    framesB[0] = 0x12;
    {
        struct PairPart *part = *partB;
        zero = 0;
        (*partA)->state4 = 0xA0;
        part->state4 = 0xA0;
    }
    {
        struct PairPart *part = *partB;
        ((struct Bits8 *)&(*partA)->flags358)->b3 = 1;
        ((struct Bits8 *)&part->flags358)->b3 = 1;
    }
    (*partA)->frames[0x12] = (*partA)->frames[0x10];
    (*partA)->frames[0x10] = zero;
    (*partB)->frames[0x15] = (*partB)->frames[0x11];
    (*partB)->frames[0x11] = zero;

    ((struct Bit1 *)flags)->bit0 = 0;
    *(u32 *)flags = (*(u32 *)flags & 0xFFFE7FFF) | 0x10000;
    ((struct Bits246 *)&obj->flags246)->mid3 = 7;
}

/* Sends the pair's first sub toward the target entry its entryIdx picks: both subs get state4 0xA8, the first
   sub moves to that entry's position (whole pixels, speed 0x200), flags26A bit 1 takes flag, and flags20B bit 7
   is set. */
void probe_sub_pair_target(struct PairObj *obj, u8 flag)
{
    struct PairPart *sub0;
    struct PairPart *sub1;
    struct PairEntry *entry;
    u8 *base;
    u32 flags20B;
    s32 entryOffset;
    s32 targetX;
    s32 targetY;

    sub1 = obj->subs[1];
    obj->subs[0]->state4 = 0xA8;
    sub1->state4 = 0xA8;
    sub0 = obj->subs[0];
    entryOffset = ((s32)(sub0->entryIdx << 25)) >> 23;
    base = (u8 *)obj + 0x28;
    entry = *(struct PairEntry **)(base + entryOffset);
    targetX = entry->posX / 0x100;
    targetY = entry->posY / 0x100;
    contacts_obj_start_move((struct MoveObj *)sub0, 1, 0, targetX, targetY, 0, 0x200);
    set_bit1_26A(obj, flag);
    flags20B = obj->flags20B;
    obj->flags20B = flags20B | 0x80;
}

/* Resets a pair of sub-parts (subs[0] and subs[1]) for a new start: clears their frame and state
   flags, sets their speed and parked positions, and gives them their object ids before the pair
   is anchored to obj again (follow_anchor). */
void clear_sub_pair(struct PairObj *obj)
{
    struct PairPart **subA;
    struct PairPart **subB;
    struct PairPart *partA;
    u8 *flags;
    u8 *frameA;
    u8 *frameB;
    u16 zero;

    flags = &obj->flags208;
    ((struct Bits8 *)flags)->b4 = 0;
    subB = &obj->subs[1];
    frameB = (*subB)->frames;
    subA = &obj->subs[0];
    frameA = (*subA)->frames;
    zero = 0;
    frameA[0] = zero;
    frameB[0] = zero;
    {
        struct PairPart *partB = *subB;
        (*subA)->state4 = zero;
        partB->state4 = zero;
    }
    {
        struct PairPart *partB = *subB;
        ((struct Bits8 *)&(*subA)->flags351)->b6 = 0;
        ((struct Bits8 *)&partB->flags351)->b6 = 0;
    }
    {
        struct PairPart *partB = *subB;
        ((struct Bits8 *)&(*subA)->flags358)->b3 = 0;
        ((struct Bits8 *)&partB->flags358)->b3 = 0;
    }
    {
        struct PairPart *partB = *subB;
        ((struct Bits8 *)&(*subA)->flags210)->b3 = 1;
        ((struct Bits8 *)&partB->flags210)->b3 = 1;
    }
    {
        struct PairPart *partB = *subB;
        ((struct Bits8 *)&(*subA)->flags20D)->b5 = 0;
        ((struct Bits8 *)&partB->flags20D)->b5 = 0;
    }
    partA = *subA;
    partA->speed23E = obj->field100;
    partA->field260 = obj->field100;
    *flags |= 1;
    ((struct Lo3Bits *)&(*subB)->state214)->lo3 = 3;
    ((struct Lo3Bits *)&(*subA)->state214)->lo3 = 3;
    *(u32 *)flags &= 0xFFFE7FFF;
    ((struct Bits246 *)&obj->flags246)->mid3 = 0;

    (*subA)->frames[0x10] = (*subA)->frames[0x12];
    (*subA)->frames[0x12] = 0xFF;
    (*subB)->frames[0x11] = (*subB)->frames[0x15];
    (*subB)->frames[0x15] = zero - 1;
    obj_set_id((struct UnitObj *)(*subB), 0x1001);
    obj_set_id((struct UnitObj *)(*subA), 0x1002);
    follow_anchor((struct SceneObj *)obj, 1);
}

extern s16 gSineTable[];
extern s16 gCosineTable[];
extern s8 gCellStepTable[];
extern u16 gCellPatternKeyTable[];
extern u16 gCellSpeedKeyTable[];
extern u16 gCellPatternByKey[];
extern u8 gNibbleDirTable[];
u32 arc_tan2(s32 x, s32 y);
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
u8 try_engage_pair(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);
void pair_state_a1_b2_step(struct PairObj *obj)
{
    s32 i;
    s32 saved18;
    s32 oldTurn;
    u8 f;
    u8 one;

    if (*obj->subs[1]->frames == 0x12)
    {
        if (obj->subs[1]->field25C < 0)
            goto L_adv;
        obj->subs[1]->vt->fn3C((u8 *)obj->subs[1] + obj->subs[1]->vt->thisOff38, 1);
        goto L_adv;
    }

    if (obj->state12A != 0 && (obj->flags2B8 & 0x10) != 0)
    {
        ((struct Bits8 *)&obj->subs[0]->flags20D)->b3 = 0;
        advance_obj_motion((struct FieldObj *)obj->subs[0], (struct ShapeRef **)((u8 *)obj + 0x28));
        obj_advance_motion((struct FieldObj *)obj->subs[0]);
        ((struct PairFlags2B8 *)&obj->flags2B8)->bit4 = obj_flags_2b5_07_set((struct FieldObj *)obj->subs[0]);
        if (((struct PairFlags2B8 *)&obj->flags2B8)->bit4 == 0)
        {
            ((struct Bits8 *)&obj->subs[0]->flags20D)->b3 = 1;
            ((struct Bits8 *)&obj->subs[0]->flags20D)->b6 = 1;
            ((struct Bits8 *)&obj->subs[0]->flags20D)->b5 = 0;
            PART_BITS(obj->subs[1])->flags20F.b2 = PART_BITS(obj->subs[0])->flags20F.b2 = 1;
        }
    }

    if (obj->state12A < 2)
        goto L_post;

    switch ((s16)(obj->subs[1]->state4 - 0xA1))
    {
    case 0:
        child_forward_obj_step_motion((struct Obj *)obj->subs[0], (struct CtObj **)((u8 *)obj + 0x28));
        obj->field26E += obj->subs[0]->field242;
        if (obj->field26E <= 0x1FFF)
            goto L_post;
        PART_BITS(obj->subs[1])->flags20D.b3 = PART_BITS(obj->subs[0])->flags20D.b3 = 1;
        PART_BITS(obj->subs[1])->flags20D.b5 = PART_BITS(obj->subs[0])->flags20D.b5 = 1;
        PART_BITS(obj->subs[1])->flags210.b3 = PART_BITS(obj->subs[0])->flags210.b3 = 0;
        obj->subs[0]->speed23E = obj->subs[0]->field260 = 0;
        obj->subs[1]->state4 = obj->subs[0]->state4 = 0xA2;
        obj->subs[1]->vt->fn3C((u8 *)obj->subs[1] + obj->subs[1]->vt->thisOff38, 1);
        ((struct Bits12 *)(obj->subs[1]->sprite + 0x12))->b12 = 1;
        obj->field26E = 0;
        goto L_post;

    case 1:
        if ((obj->subs[0]->sprite[0x12] & 8) == 0)
            goto L_post;
        obj->subs[1]->state4 = obj->subs[0]->state4 = 0xA3;
        obj->subs[1]->vt->fn3C((u8 *)obj->subs[1] + obj->subs[1]->vt->thisOff38, 1);
        ((struct Bits12 *)(obj->subs[1]->sprite + 0x12))->b12 = 1;
        set_slot_value(0x58, -1);
        goto L_post;

    case 2:
        if ((obj->subs[0]->sprite[0x12] & 8) == 0)
            goto L_post;
        obj_set_id((struct UnitObj *)obj->subs[1], 0x1038);
        obj_set_id((struct UnitObj *)obj->subs[0], 0x1050);
        PART_BITS(obj->subs[1])->flags20D.b5 = PART_BITS(obj->subs[0])->flags20D.b5 = 0;
        obj->subs[1]->state4 = obj->subs[0]->state4 = 0xA4;
        /* fall through */
    case 3:
        if (obj->state12A == 2)
        {
            if (obj->subs[0]->unk18 == 0 && obj_test_mode((struct Obj *)obj, 0))
            {
                if ((obj->flags26A & 4) != 0)
                {
                    obj_init_motion((struct FieldObj *)obj->subs[0], 0x200, 0x3F, (s16)obj->subs[0]->speed23E);
                    ((struct Bits8 *)&obj->flags26A)->b3 = 1;
                }
                else
                {
                    obj_init_motion((struct FieldObj *)obj->subs[0], 0x3F8, 0x3F, (s16)obj->subs[0]->speed23E);
                    ((struct Bits8 *)&obj->flags26A)->b3 = 0;
                }
                set_slot_value(0x2B, -1);
            }
            if (obj_test_mode((struct Obj *)obj, 4) || obj_test_mode((struct Obj *)obj, 1))
                reset_slot_50((struct SceneObj *)obj);
        }
        if (obj->subs[0]->field25C != -1)
            obj->subs[1]->state4 = obj->subs[0]->state4 = 0xA5;
        /* fall through */
    case 4:
    case 5:
    case 6:
        if (obj->subs[1]->state4 == 0xA7)
        {
            s32 spd = (s16)obj->subs[0]->speed23E;
            s32 slowed;

            if (((struct Lo3BitsU *)&obj->subs[0]->cell24)->lo3 == (obj->subs[0]->dir2 >> 5))
                slowed = spd - 0xC;
            else
                slowed = spd - 0x80;
            obj->subs[0]->speed23E = slowed;
            if ((s16)obj->subs[0]->speed23E < 0)
                obj->subs[0]->speed23E = 0;
        }
        if (obj->field26E > 0)
            obj->field26E--;
        if (obj->state12A != 2)
            goto L_668;
        if ((obj->subs[0]->flags2B5 & 0xF) != 0)
            goto L_668;
        if (obj->field26E != 0)
            goto L_54e;
        if ((s16)obj->subs[0]->speed23E <= 0x18)
            goto L_54e;
        if (obj->subs[0]->state4 == 0xA4)
        {
            u16 *row = &gCellPatternKeyTable[((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 * 4];
            s32 j;

            for (j = 0; j < 4; j++, row++)
            {
                if ((*obj->keys & 0xF0) == *row)
                {
                    ((struct Lo3BitsU *)&obj->subs[0]->cell24)->lo3 += gCellStepTable[j] / 32;
                    break;
                }
            }
            goto L_54e;
        }
        if ((u16)(obj->subs[0]->state4 - 0xA5) <= 1)
        {
            u8 dirv = *(gNibbleDirTable + ((*obj->keys & 0xF0) >> 4));

            if (dirv != 0xFF)
                ((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 = dirv >> 5;
        }
L_54e:
        if (obj->subs[0]->state4 == 0xA4 && (s8)obj->field261 == 0)
            obj->subs[0]->dir2 = obj->subs[0]->cell24 << 5;
        ((struct Bits8 *)&obj->flags26A)->b2 = 0;
        if ((s16)obj->subs[0]->speed23E > 0xFF && (s8)obj->field261 == 0)
        {
            u16 *row = &gCellSpeedKeyTable[((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 * 3];
            s32 j;

            for (j = 0; j < 3; j++, row++)
            {
                if ((*obj->keys & 0xF0) == *row)
                {
                    ((struct Bits8 *)&obj->flags26A)->b2 = 1;
                    obj->subs[0]->speed23E -= 12;
                    if ((s16)obj->subs[0]->speed23E <= 0xFF)
                        obj->subs[0]->speed23E = 0x100;
                    break;
                }
            }
        }
        if (obj->subs[0]->state4 != 0xA4)
            goto L_668;
        if ((obj->flags26A & 4) != 0)
            goto L_668;
        obj->subs[0]->speed23E += 0x19;
        if ((s16)obj->subs[0]->speed23E > 0x300)
            obj->subs[0]->speed23E = 0x300;
L_668:
        if ((s8)obj->field261 == 0)
            goto L_7ca;
        obj->field268 = arc_tan2((s16)obj->subs[0]->speed23E, 0x1D);
        if ((s8)obj->field261 < 0)
            obj->field268 = -obj->field268;
        oldTurn = obj->field264;
        obj->field264 = oldTurn + (s16)obj->field268;
        obj->subs[0]->dir2 = obj->field260 + (s32)obj->field264 / 256;
        if ((s8)obj->field261 > 0)
        {
            if (oldTurn <= 0x1554)
            {
                if ((s32)obj->field264 > 0x1554)
                    PART_BITS(obj->subs[0])->cell24.lo3 = obj->field260 / 32 + 1;
            }
            else if (oldTurn <= 0x3554 && (s32)obj->field264 > 0x3554)
                PART_BITS(obj->subs[0])->cell24.lo3 = obj->field260 / 32 + 2;
        }
        else
        {
            if (oldTurn > -0x1555)
            {
                if ((s32)obj->field264 <= -0x1555)
                    PART_BITS(obj->subs[0])->cell24.lo3 = obj->field260 / 32 - 1;
            }
            else if (oldTurn > -0x3555 && (s32)obj->field264 <= -0x3555)
                PART_BITS(obj->subs[0])->cell24.lo3 = obj->field260 / 32 - 2;
        }
        if ((s8)obj->field261 > 0 && ((s32)(s8)obj->field261 << 8) <= (s32)obj->field264)
            goto L_788;
        if ((s8)obj->field261 < 0 && ((s32)(s8)obj->field261 << 8) >= (s32)obj->field264)
            goto L_788;
        goto L_7ca;
L_788:
        obj->subs[0]->dir2 = obj->field260 + obj->field261;
        PART_BITS(obj->subs[0])->cell24.lo3 = obj->subs[0]->dir2 >> 5;
        obj->field261 = 0;
        obj->field268 = 0;
        obj->field264 = 0;
L_7ca:
        obj->subs[0]->field242 = (s16)obj->subs[0]->speed23E * gSineTable[obj->subs[0]->dir2] / 0x4000;
        obj->subs[0]->field244 = -(s16)obj->subs[0]->speed23E * gCosineTable[obj->subs[0]->dir2] / 0x4000;
        child_forward_obj_step_motion((struct Obj *)obj->subs[0], (struct CtObj **)((u8 *)obj + 0x28));
        switch (obj->subs[1]->state4)
        {
        case 0xA5:
            if (obj->subs[0]->field258 < 0)
                obj->subs[1]->state4 = obj->subs[0]->state4 = 0xA6;
            break;
        case 0xA6:
            if (obj->subs[0]->field25C == -1)
            {
                obj->subs[1]->state4 = obj->subs[0]->state4 = 0xA7;
                set_slot_value(0x57, -1);
            }
            else if (obj->subs[0]->field258 > 0)
                obj->subs[1]->state4 = obj->subs[0]->state4 = 0xA5;
            break;
        case 0xA7:
            if (obj->subs[0]->sprite[0x12] & 8)
                obj->subs[1]->state4 = obj->subs[0]->state4 = 0xA4;
            else if (obj->subs[0]->field258 > 0)
                obj->subs[1]->state4 = obj->subs[0]->state4 = 0xA5;
            break;
        }
        if (obj->subs[0]->state4 == obj->subs[0]->prevState2C && PART_BITS(obj->subs[0])->cell24.lo3 == PART_BITS(obj->subs[0])->prevCell4C.lo3)
            goto L_post;
        obj->subs[0]->vt->fn3C((u8 *)obj->subs[0] + obj->subs[0]->vt->thisOff38, 1);
        obj->subs[1]->vt->fn3C((u8 *)obj->subs[1] + obj->subs[1]->vt->thisOff38, 1);
        if (obj->subs[0]->state4 != 0xA7)
            goto L_post;
        ((struct Bits12 *)(obj->subs[0]->sprite + 0x12))->b12 = 1;
        ((struct Bits12 *)(obj->subs[1]->sprite + 0x12))->b12 = 1;
        goto L_post;

    case 7:
        advance_obj_motion((struct FieldObj *)obj->subs[0], (struct ShapeRef **)((u8 *)obj + 0x28));
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subs[0]))
            goto L_post;
        obj->field26E = 0x3C;
        obj->subs[1]->state4 = obj->subs[0]->state4 = 0xA9;
        goto L_post;

    case 8:
        if ((obj->field26E % 2) == 0)
            ((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 += 1;
        if (obj->field26E > 0)
            obj->field26E--;
        if (obj->field26E != 0)
            goto L_post;
        obj->subs[1]->state4 = obj->subs[0]->state4 = 0xAA;
        obj_set_id((struct UnitObj *)obj->subs[1], 0x1039);
        obj_set_id((struct UnitObj *)obj->subs[0], 0x1051);
        obj_refresh_anim_state((struct FieldObj *)obj->subs[1], 1, -1, -1);
        obj_refresh_anim_state((struct FieldObj *)obj->subs[0], 1, -1, -1);
        ((struct Bits12 *)(obj->subs[1]->sprite + 0x12))->b12 = 1;
        ((struct Bits12 *)(obj->subs[0]->sprite + 0x12))->b12 = 1;
        goto L_post;

    case 9:
        if (obj->subs[0]->sprite[0x12] & 8)
        {
            obj_set_sprite_link((struct FieldObj *)obj->subs[0], 0);
            obj_set_active((struct FieldObj *)obj->subs[0], 0);
        }
        if (obj->subs[1]->sprite[0x12] & 8)
        {
            obj_set_sprite_link((struct FieldObj *)obj->subs[1], 0);
            obj_set_active((struct FieldObj *)obj->subs[1], 0);
        }
        if (obj->subs[0]->flags20F & 2)
            goto L_post;
        if (obj->subs[1]->flags20F & 2)
            goto L_post;
        if ((obj->flags26A & 2) == 0)
            goto L_post;
        {
            u16 *p = gCellPatternByKey;

            while (*p != obj->field124)
                p += 8;
            *(u8 **)((u8 *)obj + 0xE4) = (u8 *)p + 4;
        }
        clear_sub_pair(obj);
        set_object_mode((struct SceneObj *)obj, 2, 0x10, 0, 0xFFFF, 0xFFFF);
        ((struct Bits8 *)&obj->subs[0]->flags351)->b6 = 1;
        ((struct Bits8 *)&obj->subs[1]->flags351)->b6 = 1;
        ((struct Bits8 *)&obj->flags20B)->b7 = 0;
        obj->state12A = 8;
        goto L_post;

    case 10:
        if (obj->field26E > 0xFFF)
        {
            obj->subs[0]->speed23E -= 8;
            if ((s16)obj->subs[0]->speed23E <= 7)
                obj->subs[0]->speed23E = 8;
            obj->subs[0]->field242 = (s16)obj->subs[0]->speed23E * gSineTable[obj->subs[0]->dir2] / 0x4000;
            obj->subs[0]->field244 = -(s16)obj->subs[0]->speed23E * gCosineTable[obj->subs[0]->dir2] / 0x4000;
        }
        obj->field26E += obj->subs[0]->speed23E;
        child_forward_obj_step_motion((struct Obj *)obj->subs[0], (struct CtObj **)((u8 *)obj + 0x28));
        if (obj->field26E > 0x4FFF)
        {
            PART_BITS(obj->subs[1])->flags210.b3 = PART_BITS(obj->subs[0])->flags210.b3 = 1;
            PART_BITS(obj->subs[1])->flags20D.b5 = PART_BITS(obj->subs[0])->flags20D.b5 = 0;
            ((struct Lo3Bits *)&obj->subs[0]->state214)->lo3 = 3;
            obj_set_id((struct UnitObj *)obj->subs[1], 0x1001);
            contacts_obj_start_move((struct MoveObj *)obj->subs[1], 2, 1,
                -(gSineTable[obj->subs[0]->dir2] * 24) / 0x4000,
                gCosineTable[obj->subs[0]->dir2] * 24 / 0x4000, 0, 0x19);
            obj_set_move((struct FieldObj *)obj->subs[1], 1, 0x20);
            obj->subs[1]->state4 = obj->subs[0]->state4 = 0xAC;
            obj->subs[1]->vt->fn3C((u8 *)obj->subs[1] + obj->subs[1]->vt->thisOff38, 1);
            set_slot_value(0x2B, -1);
        }
        goto L_post;

    case 11:
        if (obj->subs[1]->field258 >= 0)
            goto L_bd3e;
        obj->subs[1]->state4 = obj->subs[0]->state4 = 0xAD;
        obj->subs[1]->vt->fn3C((u8 *)obj->subs[1] + obj->subs[1]->vt->thisOff38, 1);
        /* fall through */
    case 12:
L_bd3e:
        advance_obj_motion((struct FieldObj *)obj->subs[1], (struct ShapeRef **)((u8 *)obj + 0x28));
        obj_advance_motion((struct FieldObj *)obj->subs[1]);
        update_linked_pos((struct Obj *)obj->subs[1], (struct Obj **)((u8 *)obj + 0x28), 0, 0);
        if (obj->subs[1]->field25C != -1)
            goto L_post;
        obj_finish_move_step((struct FieldObj *)obj->subs[1]);
        obj->subs[1]->dir2 = obj->subs[1]->cell24 << 5;
        ((struct Lo3Bits *)&obj->subs[1]->state214)->lo3 = 3;
        ((struct Lo3Bits *)&obj->subs[0]->state214)->lo3 = 1;
        obj->subs[1]->state4 = obj->subs[0]->state4 = 0xAE;
        obj->subs[0]->vt->fn3C((u8 *)obj->subs[0] + obj->subs[0]->vt->thisOff38, 1);
        ((struct Bits12 *)(obj->subs[0]->sprite + 0x12))->b12 = 1;
        goto L_post;

    case 13:
        if ((obj->subs[0]->sprite[0x12] & 8) == 0)
            goto L_post;
        ((struct Lo3Bits *)&obj->subs[1]->state214)->lo3 = 1;
        ((struct Lo3Bits *)&obj->subs[0]->state214)->lo3 = 0;
        obj->subs[1]->state4 = obj->subs[0]->state4 = 0xAF;
        obj_set_id((struct UnitObj *)obj->subs[1], 0x1038);
        obj->subs[1]->vt->fn3C((u8 *)obj->subs[1] + obj->subs[1]->vt->thisOff38, 1);
        ((struct Bits12 *)(obj->subs[1]->sprite + 0x12))->b12 = 1;
        goto L_post;

    case 14:
        if ((obj->subs[1]->sprite[0x12] & 8) == 0)
            goto L_post;
        ((struct Lo3Bits *)&obj->subs[1]->state214)->lo3 = 1;
        ((struct Lo3Bits *)&obj->subs[0]->state214)->lo3 = 1;
        obj->subs[1]->state4 = obj->subs[0]->state4 = 0xB0;
        obj->subs[1]->vt->fn3C((u8 *)obj->subs[1] + obj->subs[1]->vt->thisOff38, 1);
        obj->subs[0]->vt->fn3C((u8 *)obj->subs[0] + obj->subs[0]->vt->thisOff38, 1);
        ((struct Bits12 *)(obj->subs[0]->sprite + 0x12))->b12 = 1;
        set_slot_value(0xD7, -1);
        goto L_post;

    case 15:
        if ((obj->subs[0]->sprite[0x12] & 8) == 0)
            goto L_post;
        ((struct Lo3Bits *)&obj->subs[1]->state214)->lo3 = 3;
        ((struct Lo3Bits *)&obj->subs[0]->state214)->lo3 = 3;
        ((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 += 4;
        obj->subs[0]->dir2 = obj->subs[0]->cell24 << 5;
        obj_set_id((struct UnitObj *)obj->subs[1], 0x1001);
        obj_set_id((struct UnitObj *)obj->subs[0], 0x1002);
        sound_stop_song(0xD7);
        {
            s32 px = obj->subs[0]->posX;
            s32 py = obj->subs[0]->posY;
            u8 dir = (((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 ^ 4) << 5;
            s32 spd = obj->field240;

            px += gSineTable[dir] * spd / 0x4000;
            py -= gCosineTable[dir] * spd / 0x4000;
            contacts_obj_start_move((struct MoveObj *)obj->subs[1], 1, 0, px / 256, py / 256, 0, obj->subs[1]->speed23E);
        }
        {
            struct PairPartBits *bits = PART_BITS(obj->subs[1]);

            bits->flags2B6.b7 = 1;
            bits->flags2B6.b6 = 1;
        }
        ((struct Bits8 *)&obj->subs[0]->flags351)->b6 = 1;
        obj->subs[0]->field242 = obj->subs[0]->field244 = 0;
        obj->subs[1]->state4 = obj->subs[0]->state4 = 0xB1;
        goto L_post;

    case 16:
        advance_obj_motion((struct FieldObj *)obj->subs[1], (struct ShapeRef **)((u8 *)obj + 0x28));
        obj_advance_motion((struct FieldObj *)obj->subs[1]);
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subs[1]))
            goto L_post;
        obj_finish_move_step((struct FieldObj *)obj->subs[1]);
        clear_sub_pair(obj);
        return;

    case 17:
    default:
        goto L_post;
    }

L_post:
    if (!(obj->state12A <= 2 || obj->state12A == 7 || obj->state12A == 0xB))
        goto L_3b4;
    if ((obj->flags2B8 & 0x10) != 0)
        goto L_3b4;
    if (obj->subs[1]->state4 <= 0xA3)
        goto L_3b4;
    if (obj->subs[1]->state4 > 0xA7)
        goto L_3b4;
    saved18 = obj->subs[0]->unk18;
    obj->subs[0]->unk18 = 0;
    {
        struct PairVtSlot *slot = (struct PairVtSlot *)&obj->subs[0]->vt->thisOff68;

        f = ((u8 (*)(void *))slot->fn)((u8 *)obj->subs[0] + slot->offset);
    }
    obj->subs[0]->unk18 = saved18;
    if (obj->subs[1]->state4 == 0xA4 && f != 0)
    {
        if (((((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 ^ 1) & 1) != 0)
        {
            if (((f >> (((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 >> 1)) & 1) != 0)
            {
                s32 ok;

                if (((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 == 0 || ((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 == 6 || ((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 == 2)
                {
                    s32 tv, nx, ny;
                    s32 px = obj->subs[0]->posX;

                    nx = px + (((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 == 2 ? obj->subs[0]->field278 : -obj->subs[0]->field278) / 2;
                    ny = obj->subs[0]->posY + obj->subs[0]->field270 - obj->subs[0]->field27C;
                    switch ((u32)((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3)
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
                        u8 *tile = (u8 *)tile_ptr_at(*(u8 **)((u8 *)obj + 0x304), nx / 0x1000, ny / 0x1000);

                        if ((*tile & 0x78) != 0x10
                         || (((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 == 0 && (*tile & 7) != 6)
                         || (((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 == 6 && (*tile & 7) != 5)
                         || (((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 == 2 && (*tile & 7) != 4))
                        {
                            ok = FALSE;
                            break;
                        }
                        if (((struct Lo3BitsP *)&obj->subs[0]->cell24)->lo3 == 0)
                            nx += obj->subs[0]->field278;
                        else
                            ny += obj->subs[0]->field27C;
                    }
                }
                else
                    ok = FALSE;
                if (ok)
                {
                    obj->field26E = 0;
                    obj->subs[0]->dir2 = obj->subs[0]->cell24 << 5;
                    obj->subs[0]->field242 = gSineTable[obj->subs[0]->dir2] * 0x200 / 0x4000;
                    obj->subs[0]->field244 = -(gCosineTable[obj->subs[0]->dir2] * 0x200) / 0x4000;
                    obj->subs[0]->field260 = obj->subs[0]->speed23E = 0x200;
                    obj->subs[1]->state4 = obj->subs[0]->state4 = 0xAB;
                    obj->subs[1]->vt->fn3C((u8 *)obj->subs[1] + obj->subs[1]->vt->thisOff38, 1);
                    obj->subs[0]->vt->fn3C((u8 *)obj->subs[0] + obj->subs[0]->vt->thisOff38, 1);
                    set_slot_value(0x8A, -1);
                }
                else
                    obj->subs[0]->speed23E = 0x19;
            }
            else
                obj->subs[0]->speed23E = 0x19;
        }
        else
            obj->subs[0]->speed23E = 0x19;
    }
    one = 1;
    if (obj->subs[0]->unk18 < 0)
        obj->subs[0]->unk18 = 0;
    if (obj->subs[0]->state4 == 0xA4)
        try_engage_pair(obj, obj->subs[0], 1, 1, one);
L_3b4:
    if (obj->subs[1]->state4 > 0xAB)
        goto L_adv;
    obj->subs[1]->posX = obj->subs[0]->posX;
    obj->subs[1]->posY = obj->subs[0]->posY;
    obj->subs[1]->posZ = obj->subs[0]->posZ;
    obj->subs[1]->unk18 = obj->subs[0]->unk18;
    PART_BITS(obj->subs[1])->cell24.lo3 = PART_BITS(obj->subs[0])->cell24.lo3;
    obj->subs[1]->dir2 = obj->subs[0]->dir2;
L_adv:
    obj_advance_motion((struct FieldObj *)obj->subs[0]);
    obj_advance_motion((struct FieldObj *)obj->subs[1]);
}
