/* Pair start for state 0x77 and the push and carry states 0x77 to 0x7F. */

#include "global.h"
#include "struct/room.h"
#include "struct/lo3_bits.h"
#include "struct/pair_sprite.h"
#include "struct/pair_vt_slot.h"
#include "structs.h"
#include "field/map_loader.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/obj_boxes.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_tile_collide.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "field/pair_state_77_7f.h"
#include "globals.h"
#include "struct/pair_vtbl.h"
#include "struct/field_obj.h"

/* A key tick of timer26E and the record B loads at that tick. */
struct TimerEntry
{
    u16 tick;
    u16 rec;
};

extern struct TimerEntry gRomTimerTable[];

u8 try_engage_pair(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);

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

/* Starts the pair's state 0x77: both parts show frame 0x0D, both get the busy flags, B gets its
   aux sprite, A and B get the ids 0x1034 and 0x1040, the pair's state bits 2-4 become 6 and
   slot 0x87 is set. */
void pair_state_77_start(struct Room *obj)
{
    struct FieldObj **pa;
    struct FieldObj **pb;
    u8 *fa;
    u8 *fb;
    u16 zero;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    pb = &obj->subB;
    fb = ((u8 *)(*pb)->u.bro.slot);
    pa = &obj->subA;
    fa = ((u8 *)(*pa)->u.bro.slot);
    zero = 0;
    fa[0] = 0xD;
    fb[0] = 0xD;
    {
        struct FieldObj *b = *pb;
        (*pa)->action = 0x77;
        b->action = 0x77;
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
    (*pb)->flags.bits.unk20D_6 = 0;
    (*pb)->u.bro.flags.bits.unk35A_0 = 1;
    (*pb)->u.bro.flags.bits.onTileCorners = 1;
    obj_setup_aux_sprite((struct FieldObj *)(*pb), 2);

    ((struct Bits8 *)&obj->slotUse.bytes[0])->b6 = 0;
    obj->timer26E = zero;
    ((struct Bits8 *)&obj->flags208)->b0 = 0;
    ((struct Bits8 *)&obj->flags20B)->b7 = 1;
    ((struct Lo3Bits *)&(*pa)->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)(*pa), 0x1034);
    ((struct Lo3Bits *)&(*pb)->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)(*pb), 0x1040);
    obj->state246.bits.mode = 6;
    set_slot_value(0x87, -1);
}

/* Marks the link of a part in the pair's link bits (low nibble of linkFA) the first time the part
   stands on it: the layer-3 entries with that attribute are updated and slot 0x53 is set. */
static inline void pair_mark_link(struct Room *obj, struct FieldObj *sub)
{
    s32 idx = obj_link_index(sub);

    if (idx >= 0)
    {
        struct RoomLinkFABits *bits = &obj->linkFA.bits;
        s32 mask;

        if (!(bits->lo4 & (mask = 1 << idx)))
        {
            u32 lo;

            layer3_entries_by_attr(obj->map304, idx);
            lo = bits->lo4;
            bits->lo4 = lo | mask;
            set_slot_value(0x53, -1);
        }
    }
}

/* One frame of the pair in states 0x77-0x7F (the bros push or carry something together): both parts
   take the move offset of the tile they stand on, step, run their frame routines and stay linked;
   B's state then decides the next step. When the move ends (settle != 0) both parts get their
   speed, ids and flags back; settle == 1 also starts B moving onto A. */
void pair_state_7a_7f(struct Room *obj)
{
    s32 settle;

    if (obj->phase12A > 1)
    {
        struct FieldObj *a = obj->subA;

        if ((u16)(a->action - 0x7A) <= 1 && (s16)obj->subB->action > 0x79 && (s16)obj->subB->action <= 0x7B)
        {
            u16 ofsX = 0;
            u16 ofsY = 0;
            u8 dir;
            struct FieldObj **slotA;
            struct FieldObj **slotB;

            if (!(a->u.bro.touch.bytes.b351 & 0x40) && obj->keys != NULL)
            {
                u32 code = (*obj->keys & 0xF0) >> 4;

                dir = gNibbleDirTable[code];
                if (dir != 0xFF)
                {
                    ofsX = gTileCodeOffsets[code * 2];
                    ofsY = gTileCodeOffsets[code * 2 + 1];
                }
            }
            slotA = &obj->subA;
            {
                struct FieldObj *a1 = *slotA;
                slotB = &obj->subB;
                (*slotB)->speedX = ofsX;
                a1->speedX = ofsX;
            }
            {
                struct FieldObj *a1 = *slotA;
                (*slotB)->speedY = ofsY;
                a1->speedY = ofsY;
            }
            if (ofsX != 0 || ofsY != 0)
            {
                {
                    struct FieldObj *a1 = *slotA;
                    (*slotB)->action = 0x7B;
                    a1->action = 0x7B;
                }
                {
                    struct FieldObj *a1 = *slotA;
                    (*slotB)->heading = dir;
                    a1->heading = dir;
                }
            }
            else
            {
                struct FieldObj *a1 = *slotA;
                (*slotB)->action = 0x7A;
                a1->action = 0x7A;
            }
        }
        else if ((s16)obj->subA->action == 0x7D || (s16)obj->subB->action == 0x7D)
        {
            anchor_frame_update((struct FollowObj *)obj);
        }

        child_forward_obj_step_motion(obj->subA, (struct CtObj **)obj->entries);
        child_forward_obj_step_motion(obj->subB, (struct CtObj **)obj->entries);
        {
            u8 *fa = &obj->subA->u.bro.touch.bytes.b353;

            if ((*fa & 0x80) || (obj->subB->u.bro.touch.bytes.b353 & 0x80))
            {
                ((struct Bits8 *)&obj->subB->u.bro.touch.bytes.b353)->b7 = 1;
                ((struct Bits8 *)fa)->b7 = 1;
            }
        }
        {
            u8 zero = 0;
            struct FieldObj **slotA = &obj->subA;
            u8 engaged;

            engaged = try_engage_pair(obj, *slotA, (s16)(*slotA)->action == 0x7B, 1, zero);
            if (engaged == 0)
                try_engage_pair(obj, obj->subB, (s16)(*slotA)->action == 0x7B, 1, engaged);
        }
        {
            struct FieldObj *b = obj->subB;
            struct FieldObj *lead;
            struct FieldObj *follow;
            s32 x;
            s32 y;

            if ((s16)b->action == 0x7C || (s16)b->action > 0x7D)
            {
                lead = b;
                follow = obj->subA;
            }
            else
            {
                lead = obj->subA;
                follow = b;
            }
            x = lead->posX;
            y = lead->posY;
            pair_call_entry_routine(obj, lead);
            obj_advance_motion((struct FieldObj *)lead);
            obj_advance_motion((struct FieldObj *)follow);
            {
                struct PairVtSlot *entry = &((struct PairVtbl *)((u8 *)lead->klass))->step68;
                entry->fn((u8 *)lead + entry->offset);
            }
            follow->posX -= x - lead->posX;
            follow->posY -= y - lead->posY;
            x = follow->posX;
            y = follow->posY;
            pair_call_entry_routine(obj, follow);
            {
                struct PairVtSlot *entry = &((struct PairVtbl *)((u8 *)follow->klass))->step68;
                entry->fn((u8 *)follow + entry->offset);
            }
            if ((s16)follow->action == 0x7D && (follow->touch.bytes.b25 & 0x78))
            {
                follow->posX = lead->posX;
                follow->posY = lead->posY;
            }
            else
            {
                lead->posX -= x - follow->posX;
                lead->posY -= y - follow->posY;
            }
        }
        update_linked_pos(obj->subA, obj->entries, 0, 0);
        update_linked_pos(obj->subB, obj->entries, 0, 0);
        pair_mark_link(obj, obj->subA);
        pair_mark_link(obj, obj->subB);
    }

    /* A part in 0x7C whose entry is gone ends its move (0x7E); one in 0x7D that found an entry
       goes back to 0x7C and stops. */
    settle = 0;
    {
        struct FieldObj **slotA = &obj->subA;
        struct FieldObj *a = *slotA;

        switch ((s16)a->action)
        {
        case 0x7C:
            if (a->jumpFrame == -1)
                a->action = 0x7E;
            else if ((s16)obj->subB->action == 0x7D)
                queue_sub_motion(obj);
            break;
        case 0x7D:
            if (a->jumpFrame >= 0)
            {
                struct FieldObj *a2;

                a->action = 0x7C;
                a2 = *slotA;
                a2->speedY = settle;
                a2->speedX = settle;
            }
            break;
        }
    }
    {
        struct FieldObj **slotB = &obj->subB;
        struct FieldObj *b = *slotB;

        switch ((s16)b->action)
        {
        case 0x7C:
            if (b->jumpFrame == -1)
                b->action = 0x7E;
            else if ((s16)obj->subA->action == 0x7D)
                queue_sub_motion(obj);
            break;
        case 0x7D:
            if (b->jumpFrame >= 0)
            {
                struct FieldObj *b2;

                b->action = 0x7C;
                b2 = *slotB;
                b2->speedY = 0;
                b2->speedX = 0;
            }
            break;
        }
    }

    if ((s16)obj->subA->action == 0x7E && (s16)obj->subB->action == 0x7E)
    {
        settle = 2;
    }
    else if ((obj->subA->touch.bytes.b26 & 0xC) || (obj->subB->touch.bytes.b26 & 0xC))
    {
        settle = 2;
    }
    else if (obj->phase12A <= 2)
    {
        switch ((s16)obj->subB->action)
        {
        case 0x77:
            if (obj->timer26E <= 0x3B)
            {
                struct TimerEntry *entry;
                u32 i;

                obj->timer26E++;
                entry = gRomTimerTable;
                for (i = 0; i < 4; i++, entry++)
                {
                    if (entry->tick == obj->timer26E)
                    {
                        obj_load_record((struct Sprite *)((struct PairSprite *)obj->subB->u.bro.attached),
                                        entry->rec, 0, NULL, 0);
                        if (obj->timer26E == 0x3B)
                        {
                            sound_stop_song(0x87);
                            set_slot_value(0x156, -1);
                        }
                    }
                }
            }
            if (obj->flags20A & 2)
            {
                settle = 2;
                break;
            }
            {
                u16 *tile = obj->keys;
                struct FieldObj **slotB = &obj->subB;

                if (*tile & ((u16 *)((u8 *)(*slotB)->u.bro.slot))[2])
                    break;
                if (obj->timer26E <= 0x3B)
                {
                    sound_stop_song(0x87);
                    settle = 2;
                    break;
                }
                sound_stop_song(0x156);
                {
                    struct FieldObj *b = *slotB;
                    obj->subA->action = 0x78;
                    b->action = 0x78;
                }
                {
                    struct FieldObj *b = *slotB;
                    ((struct PairVtbl *)((u8 *)b->klass))
                        ->step38.fn((u8 *)b + ((struct PairVtbl *)((u8 *)b->klass))->step38.offset, 1);
                }
                ((struct PairSprite *)(*slotB)->sprite)->flags12.bits.mode = 1;
                set_slot_value(0xDA, -1);
            }
            break;
        case 0x78:
        {
            struct FieldObj **slotB = &obj->subB;
            struct FieldObj *b = *slotB;

            if (!(((struct PairSprite *)b->sprite)->flags12.byte & 8))
                break;
            ((struct Lo3Bits *)&b->flags.bytes.b214)->lo3 = 0;
            {
                struct FieldObj *b2 = *slotB;
                obj->subA->action = 0x79;
                b2->action = 0x79;
            }
            obj_load_record((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached), 5, 0, NULL, 0);
            ((struct PairSprite *)(*slotB)->u.bro.attached)->flags12.bits.mode = 1;
            break;
        }
        case 0x79:
        {
            struct FieldObj **slotB = &obj->subB;
            struct FieldObj *b = *slotB;
            struct PairSprite *rec = (struct PairSprite *)b->u.bro.attached;
            struct FieldObj **slotA;
            void **entry;
            s32 i;

            if (rec->byte21 != 5)
                break;
            if (!(rec->flags12.byte & 8))
                break;
            slotA = &obj->subA;
            ((struct Bits8 *)&(*slotA)->u.bro.touch.bytes.b351)->b6 = 0;
            ((struct Bits8 *)&b->u.bro.touch.bytes.b351)->b6 = 0;
            {
                struct FieldObj *a = *slotA;
                (*slotB)->action = 0x7A;
                a->action = 0x7A;
            }
            pair_turn_and_sample(obj, 0);
            ((struct Lo3Bits *)&(*slotA)->flags.bytes.b214)->lo3 = 1;
            ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 2;
            obj_load_record((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached), 6, 0, NULL, 0);
            obj_set_id((struct FieldObj *)(*slotA), 0x1035);
            obj_set_id((struct FieldObj *)(*slotB), 0x104C);
            obj->timer26E = 0xF0;
            (*slotB)->u.bro.flags.bits.onTileCorners = obj_tile_corners_check((struct TileObj *)(*slotB));
            (*slotB)->flags.bits.airborne = (*slotB)->u.bro.flags.bits.onTileCorners;
            entry = &obj->entries[2];
            for (i = 0; i < obj->entryCount - 2; i++, entry++)
            {
                if (objects_overlap((struct BoxObj *)obj->subB, *entry))
                    break;
            }
            if (i == obj->entryCount - 2)
                obj->subB->u.bro.flags.bits.unk35A_0 = 0;
            ((struct Bits8 *)&obj->flags20A)->b3 = 0;
            break;
        }
        case 0x7A:
        case 0x7B:
        {
            struct FieldObj **slotA;
            struct FieldObj **slotB;

            if (obj->phase12A <= 1)
                break;
            if (obj_test_mode(obj, 4) || obj_test_mode(obj, 0) || obj_test_mode(obj, 1) ||
                obj_test_mode(obj, 2) || obj_test_mode(obj, 3))
                reset_slot_50(obj);

            {
                struct FieldObj **slotA1 = &obj->subA;

                if ((*slotA1)->jumpFrame >= 0)
                {
                    (*slotA1)->action = 0x7C;
                }
                else if (obj->subB->jumpFrame >= 0)
                {
                    pair_turn_and_sample(obj, 1);
                    (*slotA1)->action = 0x7D;
                    ((struct Bits8 *)&obj->flags208)->b5 = 1;
                }
            }
            if (obj->subB->jumpFrame >= 0)
            {
                obj->subB->action = 0x7C;
            }
            else
            {
                struct FieldObj **slotA2 = &obj->subA;

                if ((*slotA2)->jumpFrame >= 0)
                {
                    struct FieldObj **slotB1 = &obj->subB;

                    if (obj_tile_corners_check((struct TileObj *)(*slotB1)))
                    {
                        obj->subB->posX = obj->subA->posX;
                        obj->subB->posY = obj->subA->posY;
                        obj->subB->posZ = obj->subA->posZ;
                        obj->subB->zOffset = obj->subA->zOffset;
                    }
                    pair_turn_and_sample(obj, 0);
                    (*slotB1)->action = 0x7D;
                    ((struct Bits8 *)&obj->flags208)->b5 = 1;
                }
            }

            slotB = &obj->subB;
            if ((*slotB)->zOffset == 0)
                (*slotB)->flags.bits.unk20D_6 = 1;
            if ((*slotB)->u.bro.flags.bytes.b35A & 2)
            {
                (*slotB)->u.bro.flags.bits.onTileCorners = obj_tile_corners_check((struct TileObj *)(*slotB));
                (*slotB)->flags.bits.airborne = (*slotB)->u.bro.flags.bits.onTileCorners;
            }
            if ((*slotB)->u.bro.flags.bytes.b35A & 1)
            {
                void **entry = &obj->entries[2];
                s32 i;

                for (i = 0; i < obj->entryCount - 2; i++, entry++)
                {
                    if (objects_overlap((struct BoxObj *)obj->subB, *entry))
                        break;
                }
                if (i == obj->entryCount - 2)
                    obj->subB->u.bro.flags.bits.unk35A_0 = 0;
            }

            slotA = &obj->subA;
            if ((s16)(*slotA)->action > 0x7B || (s16)obj->subB->action > 0x7B)
            {
                slotB = &obj->subB;
                obj_set_id((struct FieldObj *)(*slotB), 0x1002);
                obj_set_id((struct FieldObj *)(*slotA), 0x1001);
                ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 2;
                ((struct Lo3Bits *)&(*slotA)->flags.bytes.b214)->lo3 = 2;
                unlink_d54((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached));
                (*slotB)->flags.bits.unk20D_6 = 1;
                {
                    struct FieldObj *a = *slotA;
                    struct FieldObj *b = *slotB;
                    b->speedY = 0;
                    b->speedX = 0;
                    a->speedY = 0;
                    a->speedX = 0;
                }
                sound_stop_song(0xDA);
                break;
            }
            if (!(obj->slotUse.bytes[0] & 0x40))
                obj->timer26E--;
            if (!(obj->flags20A & 2) && obj->timer26E > 0)
                break;
            settle = 2;
            break;
        }
        case 0x7F:
        {
            struct FieldObj **slotB = &obj->subB;

            if (!((overlaps_entry_lists(obj, (*slotB)) ||
                   ((*slotB)->zOffset != 0 && (*slotB)->standingOn == -1)) &&
                  obj_flags_2b5_07_set((struct FieldObj *)(*slotB))))
            {
                struct FieldObj **slotB2 = &obj->subB;

                if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB2)) == 1)
                {
                    obj->subB->posX &= ~0xFF;
                    obj->subB->posY &= ~0xFF;
                }
                obj_finish_move_step((struct FieldObj *)(*slotB2));
                settle = 2;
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
    }

    if (settle != 0)
    {
        struct FieldObj **slotB = &obj->subB;
        struct FieldObj *b0 = *slotB;
        struct FieldObj **slotA = &obj->subA;
        struct FieldObj *a0 = *slotA;
        u16 *move = &obj->move100;
        u8 zero8;
        u16 zero16;

        a0->moveSpeed = *move;
        b0->moveSpeed = *move;
        a0->walkSpeed = *move;
        b0->walkSpeed = *move;
        zero8 = 0;
        zero16 = 0;
        (*slotB)->heading = *(u8 *)(struct DirByte *)&(*slotB)->touch << 5;
        (*slotA)->heading = *(u8 *)(struct DirByte *)&(*slotA)->touch << 5;
        ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 3;
        ((struct Lo3Bits *)&(*slotA)->flags.bytes.b214)->lo3 = 3;
        obj_set_id((struct FieldObj *)(*slotB), 0x1002);
        obj_set_id((struct FieldObj *)(*slotA), 0x1001);
        unlink_d54((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached));
        sound_stop_song(0x156);
        sound_stop_song(0xDA);
        if (settle == 1)
        {
            (*slotB)->flags.bits.unk20D_6 = 0;
            {
                struct FieldObj *a = *slotA;
                (*slotB)->speedX = zero16;
                a->speedX = zero16;
            }
            {
                struct FieldObj *a = *slotA;
                (*slotB)->speedY = zero16;
                a->speedY = zero16;
            }
            {
                struct FieldObj *b = *slotB;
                struct FieldObj *a = *slotA;
                contacts_obj_start_move((struct MoveObj *)b, 1, 0, a->posX / 0x100, a->posY / 0x100,
                                        (a->posZ + a->zOffset) / 0x100, *move);
            }
            {
                struct FieldObj *b = *slotB;
                (*slotA)->action = 0x7F;
                b->action = 0x7F;
            }
        }
        else
        {
            u8 *fb = (u8 *)(*slotB)->u.bro.slot;
            u8 *fa = (u8 *)(*slotA)->u.bro.slot;

            fa[0] = zero8;
            fb[0] = zero8;
            {
                struct FieldObj *b = *slotB;
                (*slotA)->action = zero16;
                b->action = zero16;
            }
            {
                struct FieldObj *b = *slotB;
                ((struct Bits8 *)&(*slotA)->u.bro.touch.bytes.b351)->b6 = 0;
                ((struct Bits8 *)&b->u.bro.touch.bytes.b351)->b6 = 0;
            }
            {
                struct FieldObj *b = *slotB;
                ((struct Bits8 *)&(*slotA)->u.bro.flags.bytes.b358)->b3 = 0;
                ((struct Bits8 *)&b->u.bro.flags.bytes.b358)->b3 = 0;
            }
            (*slotB)->flags.bits.airborne = 0;
            (*slotB)->flags.bits.unk20D_6 = 1;
            (*slotB)->u.bro.flags.bits.unk35A_0 = 0;
            (*slotB)->u.bro.flags.bits.onTileCorners = 0;
            obj->state246.bits.mode = 0;
            ((struct Bits8 *)&obj->flags20B)->b7 = 0;
            ((struct Bits8 *)&obj->flags208)->b0 = 1;
            ((struct Bits8 *)&obj->flags20A)->b3 = 0;
            pair_turn_and_sample(obj, 0);
        }
    }
}
