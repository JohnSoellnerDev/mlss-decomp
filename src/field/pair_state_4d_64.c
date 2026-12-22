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

/* Starts the pair's state 0x61 (bro 0 leads) or 0x4D (bro 1 leads) for both bros: steps A's
   animation, marks both parts busy, attaches B's aux sprite, copies B's low cell bits to A, then
   gives B its animation id and plays the leading bro's sound (0x157 or 0x87). */
void init_sub_pair(struct Room *obj)
{
    struct FieldObj **partA;
    struct FieldObj **partB;
    u16 zero = 0;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    if (obj->subA->index == 0)
    {
        struct FieldObj *b = obj->subB;
        obj->subA->action = 0x61;
        b->action = 0x61;
    }
    else
    {
        struct FieldObj *b = obj->subB;
        obj->subA->action = 0x4D;
        b->action = 0x4D;
    }

    partB = &obj->subB;
    {
        struct FieldObj *b = *partB;
        partA = &obj->subA;
        (*partA)->u.bro.touch.bytes.b351 |= 0x40;
        b->u.bro.touch.bytes.b351 |= 0x40;
    }
    {
        struct FieldObj *b = *partB;
        (*partA)->u.bro.flags.bytes.b358 |= 0x08;
        b->u.bro.flags.bytes.b358 |= 0x08;
    }
    (*partB)->flags.bits.airborne = 1;
    (*partB)->u.bro.flags.bits.onTileCorners = 1;
    obj_setup_aux_sprite((struct FieldObj *)(*partB), 2);
    obj->timer26E = zero;
    ((struct Bits8 *)&obj->flags20B)->b7 = 1;
    ((struct Bits8 *)&obj->flags20A)->b3 = 1;

    (*partA)->touch.bits.dir = (*partB)->touch.bits.dir;
    ((struct Lo3Bits *)&(*partB)->flags.bytes.b214)->lo3 = 4;

    obj_set_id((struct FieldObj *)(*partB), (*partA)->index == 0 ? 0x1040 : 0x1026);
    set_slot_value((*partB)->index == 0 ? 0x157 : 0x87, -1); /* plays a sound */
}

extern const u16 gTableEntriesOther4d[];
extern const u16 gTableEntries904d[];

/* Pair states 0x4D-0x50 (and 0x61-0x64): the timed join of part B onto part A. While the
   timer (field26E) runs it plays the table of effects, then moves B onto A and, once B has
   arrived, finishes the join and hands the pair back to the normal states. */
void pair_b_state_4d_64_step(struct Room *pair)
{
    switch ((s16)pair->subB->action)
    {
    case 0x4D:
    case 0x61:
    {
        struct FieldObj **slotB;

        if (pair->timer26E < 0x3C)
        {
            const u16 *entry;
            s32 i;
            s32 count;

            pair->timer26E++;
            count = 4;
            if ((s16)pair->subB->action == 0x90)
                entry = gTableEntries904d;
            else
                entry = gTableEntriesOther4d;
            for (i = 0; i < count; i++, entry += 3)
            {
                if (entry[0] == pair->timer26E)
                {
                    struct FieldObj **slot = &pair->subB;
                    struct FieldObj *partA;

                    obj_load_record((struct Sprite *)((struct PairSprite *)(*slot)->u.bro.attached), entry[1],
                                    0, NULL, 0);
                    partA = pair->subA;
                    partA->animSpeed = ((struct PairSprite *)partA->sprite)->prio20 = entry[2];
                    if (pair->timer26E == 0x3B)
                    {
                        sound_stop_song((*slot)->index == 0 ? 0x157 : 0x87);
                        set_slot_value((*slot)->index == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        if (*pair->keys & *(u16 *)(((u8 *)pair->subB->u.bro.slot) + 4))
            break;
        slotB = &pair->subB;
        if (pair->timer26E < 0x3C)
        {
            sound_stop_song((*slotB)->index == 0 ? 0x157 : 0x87);
            unlink_d54((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached));
            ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 3;
            obj_set_id((struct FieldObj *)(*slotB), pair->subA->index == 0 ? 0x1002 : 0x1001);
            (*slotB)->flags.bits.unk20D_6 = 0;
            contacts_obj_start_move((struct MoveObj *)(*slotB), 1, 0, pair->subA->posX / 0x100,
                                    pair->subA->posY / 0x100, pair->subA->posZ / 0x100, (*slotB)->moveSpeed);
            (*slotB)->action += 3;
            pair->subA->action += 3;
        }
        else
        {
            sound_stop_song((*slotB)->index == 0 ? 0x158 : 0x156);
            (*slotB)->action++;
            pair->subA->action++;
            ((struct PairVtbl *)((u8 *)(*slotB)->klass))
                ->step38.fn((u8 *)*slotB + ((struct PairVtbl *)((u8 *)(*slotB)->klass))->step38.offset, 1);
            ((struct Bits12 *)&((u8 *)((struct PairSprite *)(*slotB)->sprite))[0x12])->b12 = 1;
            set_slot_value((*slotB)->index == 0 ? 0x9C : 0x9A, -1);
        }
        break;
    }
    case 0x4E:
    case 0x62:
    {
        struct FieldObj **slot = &pair->subB;

        if (((u8 *)((struct PairSprite *)(*slot)->sprite))[0x12] & 8)
        {
            pair->timer26E = 0x28;
            ((struct Lo3Bits *)&(*slot)->flags.bytes.b214)->lo3 = 0;
            (*slot)->action++;
            pair->subA->action++;
            obj_load_record((struct Sprite *)((struct PairSprite *)(*slot)->u.bro.attached), 5, 0, NULL, 0);
            ((struct Bits12 *)&((u8 *)((struct PairSprite *)(*slot)->u.bro.attached))[0x12])->b12 = 1;
        }
        break;
    }
    case 0x4F:
    case 0x63:
    {
        u8 *rec = (u8 *)((struct PairSprite *)pair->subB->u.bro.attached);
        struct FieldObj **slotB;

        if (rec[0x21] == 5 && (rec[0x12] & 8))
            obj_load_record((struct Sprite *)rec, 6, 0, NULL, 0);
        if (pair->timer26E != 0 && --pair->timer26E == 0)
        {
            slotB = &pair->subB;
            unlink_d54((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached));
            ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 3;
            obj_set_id((struct FieldObj *)(*slotB), pair->subA->index == 0 ? 0x1002 : 0x1001);
            contacts_obj_start_move((struct MoveObj *)(*slotB), 1, 0, pair->subA->posX / 0x100,
                                    pair->subA->posY / 0x100, 0, (*slotB)->moveSpeed);
            (*slotB)->action++;
            pair->subA->action++;
            sound_stop_song((*slotB)->index == 0 ? 0x157 : 0x87);
        }
        break;
    }
    case 0x50:
    case 0x64:
    {
        struct FieldObj **slot = &pair->subB;

        if ((overlaps_entry_lists(pair, (*slot)) == 0 &&
             ((*slot)->zOffset == 0 || (*slot)->standingOn != -1)) ||
            obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
        {
            struct FieldObj **slotA;
            struct FieldObj **slotB;
            struct FieldObj *partA;
            struct FieldObj *partB;
            struct FieldObj *partA2;
            struct FieldObj *partB2;
            struct FieldObj *partA3;
            struct FieldObj *partB3;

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
            partA->action = 0;
            partB->action = 0;
            partB2 = *slotB;
            partA2 = *slotA;
            ((struct Bits8 *)&partA2->u.bro.touch.bytes.b351)->b6 = 0;
            ((struct Bits8 *)&partB2->u.bro.touch.bytes.b351)->b6 = 0;
            partB3 = *slotB;
            partA3 = *slotA;
            ((struct Bits8 *)&partA3->u.bro.flags.bytes.b358)->b3 = 0;
            ((struct Bits8 *)&partB3->u.bro.flags.bytes.b358)->b3 = 0;
            (*slotB)->flags.bits.airborne = 0;
            (*slotB)->flags.bits.unk20D_6 = 1;
            (*slotB)->u.bro.flags.bits.onTileCorners = 0;
            ((struct Bits8 *)&pair->flags20B)->b7 = 0;
            ((struct Bits8 *)&pair->flags20A)->b3 = 0;
            pair_turn_and_sample(pair, 0);
        }
        else
        {
            advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)pair->entries);
            obj_advance_motion((struct FieldObj *)(*slot));
            update_linked_pos((*slot), pair->entries, 0, 0);
        }
        break;
    }
    }
}
