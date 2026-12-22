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
#include "struct/field_obj.h"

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
        advance_anim_frame(obj, obj->subB, ((obj->flags208 << 27) >> 31), 0);
    }
}

void pair_state_90_start(struct Room *obj)
{
    struct FieldObj **pa;
    struct FieldObj **pb;
    struct FieldObj *a;
    u8 *fa;
    u8 *fb;
    u8 *spr;
    u16 zero;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    pb = &obj->subB;
    fb = ((u8 *)(*pb)->u.bro.slot);
    pa = &obj->subA;
    fa = ((u8 *)(*pa)->u.bro.slot);
    zero = 0;
    fa[0] = 0x10;
    fb[0] = 0x10;
    {
        struct FieldObj *b = *pb;
        (*pa)->action = 0x90;
        b->action = 0x90;
    }
    {
        struct FieldObj *b = *pb;
        ((struct Bits8 *)&(*pa)->u.bro.touch.bytes.b351)->b6 = 1;
        ((struct Bits8 *)&b->u.bro.touch.bytes.b351)->b6 = 1;
    }
    {
        struct FieldObj *b = *pb;
        ((struct Bits8 *)&(*pa)->u.bro.flags.bytes.b358)->b3 = 1;
        ((struct Bits8 *)&b->u.bro.flags.bytes.b358)->b3 = 1;
    }
    (*pb)->flags.bits.airborne = 1;
    (*pb)->u.bro.flags.bits.onTileCorners = 1;
    obj_setup_aux_sprite((struct FieldObj *)(*pb), 2);

    obj->timer26E = zero;
    ((struct Bit1 *)&obj->flags208)->bit0 = 0;
    ((struct Bits8 *)&obj->flags20B)->b7 = 1;
    ((struct Lo3Bits *)&(*pa)->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)(*pa), 0x104D);
    ((struct Lo3Bits *)&(*pb)->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)(*pb), 0x1026);
    a = *pa;
    spr = &((u8 *)((struct PairSprite *)a->sprite))[0x20];
    {
        u32 prio = 8;
        *spr = prio;
        a->animSpeed = prio;
    }
    set_slot_value(0x157, -1);
}

/* Sets up a pair of linked parts (obj->subA left, obj->subB right) when the pair
   starts: both show frame 0x11 and the same state, get the same flags, the right part
   gets its aux sprite, flags208 bit 0 is cleared, both parts get their object
   ids (0x1034 left, 0x1040 right), and slot 0x87 is set to -1. */
void pair_start_linked_parts(struct Room *obj)
{
    struct FieldObj **left;
    struct FieldObj **right;
    u8 *leftFrames;
    u8 *rightFrames;
    u16 zero;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    right = &obj->subB;
    rightFrames = ((u8 *)(*right)->u.bro.slot);
    left = &obj->subA;
    leftFrames = ((u8 *)(*left)->u.bro.slot);
    zero = 0;
    leftFrames[0] = 0x11;
    rightFrames[0] = 0x11;
    {
        struct FieldObj *b = *right;
        (*left)->action = 0x98;
        b->action = 0x98;
    }
    {
        struct FieldObj *b = *right;
        ((struct Bits8 *)&(*left)->u.bro.touch.bytes.b351)->b6 = 1;
        ((struct Bits8 *)&b->u.bro.touch.bytes.b351)->b6 = 1;
    }
    {
        struct FieldObj *b = *right;
        ((struct Bits8 *)&(*left)->u.bro.flags.bytes.b358)->b3 = 1;
        ((struct Bits8 *)&b->u.bro.flags.bytes.b358)->b3 = 1;
    }
    (*right)->flags.bits.airborne = 1;
    (*right)->u.bro.flags.bits.onTileCorners = 1;
    obj_setup_aux_sprite((struct FieldObj *)(*right), 2);

    obj->timer26E = zero;
    ((struct Bit1 *)&obj->flags208)->bit0 = 0;
    ((struct Bits8 *)&obj->flags20B)->b7 = 1;
    ((struct Lo3Bits *)&(*left)->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)(*left), 0x1034);
    ((struct Lo3Bits *)&(*right)->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)(*right), 0x1040);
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
    switch ((s16)obj->subB->action)
    {
    case 0x90:
    case 0x98:
    {
        struct FieldObj **slotB;

        if (obj->timer26E < 0x3C)
        {
            const u16 *entry;
            s32 i;
            s32 count;

            obj->timer26E++;
            count = 4;
            if ((s16)obj->subB->action == 0x90)
                entry = gTableEntries90;
            else
                entry = gTableEntries98;
            for (i = 0; i < count; i++, entry += 3)
            {
                if (entry[0] == obj->timer26E)
                {
                    struct FieldObj **slot = &obj->subB;
                    struct FieldObj *partA;

                    obj_load_record((struct Sprite *)((struct PairSprite *)(*slot)->u.bro.attached), entry[1],
                                    0, NULL, 0);
                    partA = obj->subA;
                    partA->animSpeed = ((struct PairSprite *)partA->sprite)->prio20 = entry[2];
                    if (obj->timer26E == 0x3B)
                    {
                        sound_stop_song((*slot)->index == 0 ? 0x157 : 0x87);
                        set_slot_value((*slot)->index == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        if (*obj->keys & ((struct PairFrames *)((u8 *)obj->subB->u.bro.slot))->keys)
            break;
        slotB = &obj->subB;
        if (obj->timer26E < 0x3C)
        {
            sound_stop_song((*slotB)->index == 0 ? 0x157 : 0x87);
            finished = 1;
        }
        else
        {
            sound_stop_song((*slotB)->index == 0 ? 0x158 : 0x156);
            (*slotB)->action++;
            obj->subA->action++;
            ((struct PairVtbl *)((u8 *)(*slotB)->klass))
                ->step38.fn((u8 *)*slotB + ((struct PairVtbl *)((u8 *)(*slotB)->klass))->step38.offset, 1);
            ((struct Bits12 *)&((u8 *)((struct PairSprite *)(*slotB)->sprite))[0x12])->b12 = 1;
            set_slot_value((*slotB)->index == 0 ? 0x9C : 0x9A, -1);
        }
        break;
    }
    case 0x91:
    case 0x99:
    {
        struct FieldObj **slotB = &obj->subB;

        if (((u8 *)((struct PairSprite *)(*slotB)->sprite))[0x12] & 8)
        {
            ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 0;
            (*slotB)->action++;
            obj->subA->action++;
            obj_load_record((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached), 5, 0, NULL, 0);
            ((struct Bits12 *)&((u8 *)((struct PairSprite *)(*slotB)->u.bro.attached))[0x12])->b12 = 1;
        }
        break;
    }
    case 0x92:
    case 0x9A:
    {
        struct FieldObj **slotB = &obj->subB;
        u8 *rec = (u8 *)((struct PairSprite *)(*slotB)->u.bro.attached);
        struct FieldObj **slotA;
        struct FieldObj *partA;

        if (rec[0x21] != 5 || !(rec[0x12] & 8))
            break;
        slotA = &obj->subA;
        (*slotA)->action++;
        (*slotB)->action++;
        obj_set_id((struct FieldObj *)(*slotA), (*slotA)->index == 0 ? 0x1035 : 0x104E);
        unlink_d54((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached));
        partA = *slotA;
        partA->animSpeed = ((struct PairSprite *)partA->sprite)->prio20 = obj->flagsFB >> 3;
        obj_init_motion((struct FieldObj *)(*slotA), 0x52C, 0x75, -1);
        set_slot_value((*slotA)->index == 0 ? 0x11 : 0x23, -1);
        break;
    }
    case 0x93:
    case 0x9B:
    {
        struct FieldObj **slotA = &obj->subA;
        struct FieldObj **slotB;
        struct FieldObj *partA;

        motion_obj_step_motion((struct FieldObj *)(*slotA));
        obj_advance_motion((struct FieldObj *)(*slotA));
        update_linked_pos((*slotA), obj->entries, 0, 0);
        partA = *slotA;
        if (partA->jumpFrame == -1)
        {
            partA->action++;
            slotB = &obj->subB;
            (*slotB)->action++;
            ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 3;
            ((struct Lo3Bits *)&(*slotA)->flags.bytes.b214)->lo3 = 3;
            partA = *slotA;
            if (partA->index == 0)
            {
                obj_set_id((struct FieldObj *)partA, 0x1001);
                obj_set_id((struct FieldObj *)(*slotB), 0x1002);
            }
            else
            {
                obj_set_id((struct FieldObj *)partA, 0x1002);
                obj_set_id((struct FieldObj *)(*slotB), 0x1001);
            }
            obj->timer26E = 8;
        }
        break;
    }
    case 0x94:
    case 0x9C:
        if (--obj->timer26E == 0)
        {
            struct FieldObj **slotA = &obj->subA;

            (*slotA)->touch.bits.dir += 4;
            obj_init_motion((struct FieldObj *)(*slotA), 0x27A, 0x75, -1);
            ((struct Lo3Bits *)&(*slotA)->flags.bytes.b214)->lo3 = 1;
            (*slotA)->action++;
            obj->subB->action++;
        }
        break;
    case 0x95:
    case 0x9D:
    {
        struct FieldObj **slotA = &obj->subA;
        struct FieldObj **slotB;
        struct FieldObj *partA;

        motion_obj_step_motion((struct FieldObj *)(*slotA));
        obj_advance_motion((struct FieldObj *)(*slotA));
        update_linked_pos((*slotA), obj->entries, 0, 0);
        partA = *slotA;
        if (partA->jumpFrame == -1)
        {
            obj_set_id((struct FieldObj *)partA, partA->index == 0 ? 0x1066 : 0x1084);
            (*slotA)->action++;
            slotB = &obj->subB;
            (*slotB)->action++;
            obj->timer26E = 0x3C;
            sound_stop_song((*slotB)->index == 0 ? 0x9C : 0x9A);
            set_slot_value((*slotA)->index == 0 ? 0xF0 : 0xFE, -1);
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
        struct FieldObj **slotB = &obj->subB;

        if ((overlaps_entry_lists(obj, (*slotB)) == 0 &&
             ((*slotB)->zOffset == 0 || (*slotB)->standingOn != -1)) ||
            obj_flags_2b5_07_set((struct FieldObj *)(*slotB)) == 0)
        {
            struct FieldObj **slotA;
            struct FieldObj **slotB2;
            struct FieldObj *subA;
            struct FieldObj *subB;
            struct FieldObj *subA2;
            struct FieldObj *subB2;
            struct FieldObj *subA3;
            struct FieldObj *subB3;
            struct PairFrames *framesA;
            struct PairFrames *framesB;

            slotB2 = &obj->subB;
            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB2)) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_finish_move_step((struct FieldObj *)(*slotB2));
            framesB = (struct PairFrames *)((u8 *)(*slotB2)->u.bro.slot);
            slotA = &obj->subA;
            framesA = (struct PairFrames *)((u8 *)(*slotA)->u.bro.slot);
            framesA->count = 0;
            framesB->count = 0;
            subB = *slotB2;
            subA = *slotA;
            subA->action = 0;
            subB->action = 0;
            subB2 = *slotB2;
            subA2 = *slotA;
            ((struct Bits8 *)&subA2->u.bro.flags.bytes.b358)->b3 = 0;
            ((struct Bits8 *)&subB2->u.bro.flags.bytes.b358)->b3 = 0;
            subB3 = *slotB2;
            subA3 = *slotA;
            ((struct Bits8 *)&subA3->u.bro.touch.bytes.b351)->b6 = 0;
            ((struct Bits8 *)&subB3->u.bro.touch.bytes.b351)->b6 = 0;
            (*slotB2)->flags.bits.airborne = 0;
            (*slotB2)->flags.bits.unk20D_6 = 1;
            (*slotB2)->u.bro.flags.bits.onTileCorners = 0;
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

    if (finished)
    {
        struct FieldObj *subA;
        struct FieldObj *subA2;
        struct FieldObj *subA3;

        ((struct Bits8 *)&obj->flags208)->b0 = 1;
        ((struct Bits8 *)&obj->flags20B)->b7 = 0;
        subA = obj->subA;
        if (subA->index == 0)
            subA->action = obj->subB->action = 0x9F;
        else
            subA->action = obj->subB->action = 0x97;
        ((struct Lo3Bits *)&obj->subB->flags.bytes.b214)->lo3 = 3;
        ((struct Lo3Bits *)&obj->subA->flags.bytes.b214)->lo3 = 3;
        subA2 = obj->subA;
        if (subA2->index == 0)
        {
            obj_set_id((struct FieldObj *)subA2, 0x1001);
            obj_set_id((struct FieldObj *)obj->subB, 0x1002);
        }
        else
        {
            obj_set_id((struct FieldObj *)subA2, 0x1002);
            obj_set_id((struct FieldObj *)obj->subB, 0x1001);
        }
        unlink_d54((struct Sprite *)((struct PairSprite *)obj->subB->u.bro.attached));
        subA3 = obj->subA;
        subA3->animSpeed = ((struct PairSprite *)subA3->sprite)->prio20 = obj->flagsFB >> 3;
        obj->subB->flags.bits.unk20D_6 = 0;
        if (!(obj->flags209 & 0x40))
            contacts_obj_start_move((struct MoveObj *)obj->subB, 1, 0, obj->subA->posX / 0x100,
                                    obj->subA->posY / 0x100, obj->subA->posZ / 0x100, obj->move100);
    }
}
