/* Pair start for state 0x6C and the step for states 0x6C to 0x76. */

#include "global.h"
#include "struct/room.h"
#include "struct/vt_slot.h"
#include "struct/bit5.h"
#include "struct/pair_frames.h"
#include "struct/pair_sprite.h"
#include "struct/bit1.h"
#include "struct/bit0.h"
#include "struct/bit3.h"
#include "struct/bit6.h"
#include "struct/bit2.h"
#include "struct/bit4.h"
#include "struct/pair_vtbl.h"
#include "structs.h"
#include "field/map_loader.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "scene/pair_frame.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_tile_collide.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "field/pair_state_6c_76.h"
#include "struct/pair_aux.h"
#include "struct/cell_attr.h"
#include "globals.h"
#include "struct/field_obj.h"

/* PairSub byte 0x26: bits 2-3 */
struct Bits26Mid
{
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 hi4 : 4;
};

/* A row of gRomCellRecord: at `tick` load record `rec` and show `value`. */
struct CellRecord
{
    u16 tick;
    u16 rec;
    u16 value;
} __attribute__((packed, aligned(2)));

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

u8 try_engage_pair(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);
extern struct CellRecord gRomCellRecord[];
extern u16 gRomCellMasks[];

/* Facing, slot shift and animation step for A at the start of a pair state. */
static inline void pair_start_anim(struct Room *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    obj_shift_state_slots(obj->subA);
    advance_anim_frame(obj, obj->subA, 0, 0);
}

/*
 * A and B start state 0x6C: both frame bytes become 0x0C, B gets its aux sprite, A object id
 * 0x104D and B 0x1026 (sprite mode 4), A's sprite +0x20 and +0x239 become 8, the pair action
 * becomes 5 and slot 0x157 is set.
 */
void pair_begin_state_6c(struct Room *obj)
{
    pair_start_anim(obj);
    {
        struct PairFrames *fb = (struct PairFrames *)((u8 *)obj->subB->u.bro.slot);
        ((struct PairFrames *)((u8 *)obj->subA->u.bro.slot))->count = 0xC;
        fb->count = 0xC;
    }
    {
        struct FieldObj *b = obj->subB;
        obj->subA->action = 0x6C;
        b->action = 0x6C;
    }
    {
        struct FieldObj *b = obj->subB;
        ((struct Bit6 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 1;
        ((struct Bit6 *)&b->u.bro.touch.bytes.b351)->bit6 = 1;
    }
    {
        struct FieldObj *b = obj->subB;
        ((struct Bit3 *)&obj->subA->u.bro.flags.bytes.b358)->bit3 = 1;
        ((struct Bit3 *)&b->u.bro.flags.bytes.b358)->bit3 = 1;
    }
    obj->subB->u.bro.flags.bits.onTileCorners = 1;
    obj_setup_aux_sprite((struct FieldObj *)obj->subB, 2);
    obj->timer26E = 0;
    ((struct Bit0 *)&obj->flags208)->b0 = 0;
    ((struct Bit7 *)&obj->flags20B)->bit7 = 1;
    ((struct StateLo3 *)&obj->subA->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)obj->subA, 0x104D);
    ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)obj->subB, 0x1026);
    {
        struct FieldObj *a = obj->subA;
        ((struct PairSprite *)a->sprite)->prio20 = 8;
        a->animSpeed = 8;
    }
    obj->state246.bits.mode = 5;
    set_slot_value(0x157, -1);
}

/* Plays sound `id` on the default slot. */
static inline void play_pair_sound(u32 id)
{
    set_slot_value(id, -1);
}

/* Pair states 0x6C-0x76: both parts step, then part B's state picks how the step ends (mode). */
void pair_state_6c_76_step(struct Room *obj)
{
    u32 moved;
    u32 mode;
    u8 zero;

    moved = 0;
    if (obj->flags2B8 & 0x10)
    {
        obj->subA->flags.bits.stoppedByTiles = 0;
        obj->subB->flags.bits.stoppedByTiles = 0;
    }

    switch ((s16)obj->subA->action)
    {
    case 0x6C:
    case 0x6D:
    case 0x6E:
    case 0x72:
    case 0x73:
        break;
    case 0x6F:
    case 0x70:
    case 0x71:
        if (obj->subA->u.bro.touch.bytes.b351 & 0x40)
            break;
    case 0x74:
    {
        struct FieldObj **slotA = &obj->subA;

        set_dir_and_offsets((struct FollowObj *)obj, (*slotA)->heading);
        child_forward_obj_step_motion((*slotA), (struct CtObj **)obj->entries);
        moved = 1;
        break;
    }
    }

    if (obj->flags2B8 & 0x10)
    {
        struct FieldObj *a;

        update_sub_bounds(obj);
        a = obj->subA;
        if (!(a->u.bro.touch.bytes.b353 & 2))
            update_linked_pos(a, obj->entries, 0, 1);
        queue_sub_motion(obj);
    }
    else
    {
        struct FieldObj **slotA = &obj->subA;
        struct FieldObj *a;
        struct PairVtSlot *entry;

        pair_call_entry_routine(obj, *slotA);
        obj_advance_motion((struct FieldObj *)(*slotA));
        a = *slotA;
        entry = &((struct PairVtbl *)((u8 *)a->klass))->step68;
        entry->fn((u8 *)a + entry->offset);
        if (moved)
        {
            s32 idx;

            snap_to_tile_edge((struct TileObj *)(*slotA));
            update_linked_pos((*slotA), obj->entries, 0, 0);
            idx = obj_link_index((*slotA));
            if (idx >= 0)
            {
                u32 linked = obj->linkFA.bits.lo4;
                s32 bit = 1 << idx;

                if (!(linked & bit))
                {
                    layer3_entries_by_attr(obj->map304, idx);
                    obj->linkFA.bits.lo4 |= bit;
                    play_pair_sound(0x53);
                }
            }
            queue_sub_motion(obj);
            {
                struct FieldObj *a2 = obj->subA;

                if (a2->u.bro.touch.bytes.b353 & 8)
                    update_facing_bits(a2);
            }
        }
        else
        {
            struct FieldObj *a2 = *slotA;

            if ((s16)a2->action == 0x75)
                update_linked_pos(a2, obj->entries, 0, 0);
        }
    }

    {
        struct FieldObj **slotA = &obj->subA;
        struct FieldObj *a = *slotA;

        if (((u16)(a->action - 0x6F) <= 2 || a->action == 0x75) && a->jumpFrame >= 0)
        {
            ((struct StateLo3 *)&a->flags.bytes.b214)->lo3 = 3;
            (*slotA)->action = 0x74;
            obj_set_id((struct FieldObj *)(*slotA), 0x1002);
            {
                struct FieldObj **slotB = &obj->subB;

                (*slotB)->flags.bits.unk20D_6 = 1;
                unlink_d54((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached));
            }
        }
    }

    {
        struct FieldObj **slotA = &obj->subA;
        struct FieldObj *a = *slotA;

        if ((s16)a->action == 0x74 && a->jumpFrame == -1)
        {
            a->speedY = 0;
            a->speedX = 0;
            (*slotA)->action = 0x75;
        }
    }

    switch ((s16)obj->subB->action)
    {
    case 0x6C:
    case 0x6D:
    case 0x6E:
    case 0x72:
    case 0x73:
        break;
    case 0x6F:
    case 0x70:
    case 0x71:
    case 0x74:
        anchor_frame_update((struct FollowObj *)obj);
        child_forward_obj_step_motion(obj->subB, (struct CtObj **)obj->entries);
        break;
    }

    if (obj->flags2B8 & 0x10)
    {
        struct FieldObj *b = obj->subB;

        if (!(b->u.bro.touch.bytes.b353 & 2))
            update_linked_pos(b, obj->entries, 0, 1);
    }
    else
    {
        struct FieldObj **slotB = &obj->subB;
        struct FieldObj *b;
        struct FieldObj *a;
        struct PairVtSlot *entry;

        pair_call_entry_routine(obj, *slotB);
        obj_advance_motion((struct FieldObj *)(*slotB));
        b = *slotB;
        entry = &((struct PairVtbl *)((u8 *)b->klass))->step68;
        entry->fn((u8 *)b + entry->offset);
        update_linked_pos((*slotB), obj->entries, 0, 0);
        sync_mode_353((struct SyncPair *)obj);
        a = obj->subA;
        if ((s16)a->action <= 0x73 && a->jumpFrame == -1)
            (*slotB)->jumpFrame = a->jumpFrame;
    }

    mode = 0;
    switch ((s16)obj->subB->action)
    {
    case 0x6C:
        if (obj->timer26E < 60)
        {
            struct CellRecord *row;
            u32 i;

            obj->timer26E++;
            row = gRomCellRecord;
            for (i = 0; i < 4; i++, row++)
            {
                if (row->tick == obj->timer26E)
                {
                    struct FieldObj *a;

                    obj_load_record((struct Sprite *)((struct PairSprite *)obj->subB->u.bro.attached),
                                    row->rec, 0, NULL, 0);
                    a = obj->subA;
                    a->animSpeed = ((struct PairSprite *)a->sprite)->prio20 = row->value;
                    if (obj->timer26E == 59)
                    {
                        sound_stop_song(0x157);
                        play_pair_sound(0x158);
                    }
                }
            }
        }
        if (obj->flags20A & 2)
        {
            mode = 3;
            break;
        }
        {
            u16 *keys = obj->keys;
            struct FieldObj **slotB = &obj->subB;

            if (*keys & ((struct PairFrames *)((u8 *)(*slotB)->u.bro.slot))->keys)
                break;
            if (obj->timer26E < 60)
            {
                sound_stop_song(0x157);
                mode = 3;
                break;
            }
            sound_stop_song(0x158);
            {
                struct FieldObj *b = *slotB;

                obj->subA->action = 0x6D;
                b->action = 0x6D;
            }
            ((struct PairVtbl *)((u8 *)(*slotB)->klass))
                ->step38.fn((u8 *)*slotB + ((struct PairVtbl *)((u8 *)(*slotB)->klass))->step38.offset, 1);
            ((struct PairSprite *)(*slotB)->sprite)->flags12.bits.mode = 1;
            set_slot_value(0x9C, -1);
        }
        break;

    case 0x6D:
    {
        struct FieldObj **slotB = &obj->subB;
        struct FieldObj *b = *slotB;

        if (!(((struct PairSprite *)b->sprite)->flags12.byte & 8))
            break;
        ((struct StateLo3 *)&b->flags.bytes.b214)->lo3 = 0;
        {
            struct FieldObj *b2 = *slotB;

            obj->subA->action = 0x6E;
            b2->action = 0x6E;
        }
        obj_load_record((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached), 5, 0, NULL, 0);
        ((struct PairSprite *)(*slotB)->u.bro.attached)->flags12.bits.mode = 1;
        break;
    }

    case 0x6E:
    {
        struct FieldObj **slotB = &obj->subB;
        struct FieldObj *b = *slotB;
        struct PairAux *att = (struct PairAux *)((struct PairSprite *)b->u.bro.attached);
        struct FieldObj **slotA;
        struct FieldObj *a;

        if (att->unk21 != 5)
            break;
        if (!(att->flags12 & 8))
            break;
        slotA = &obj->subA;
        a = *slotA;
        a->moveSpeed = 0x100;
        b->moveSpeed = 0x100;
        a->walkSpeed = 0x100;
        b->walkSpeed = 0x100;
        {
            struct FieldObj *b2 = *slotB;
            struct FieldObj *a2 = *slotA;

            ((struct HalfBit6 *)&a2->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct HalfBit6 *)&b2->u.bro.touch.bytes.b351)->bit6 = 0;
        }
        obj->timer26E = 4;
        {
            struct FieldObj *a3 = *slotA;
            struct FieldObj *b3 = *slotB;

            b3->action = 0x6F;
            a3->action = 0x6F;
        }
        pair_turn_and_sample(obj, 0);
        ((struct StateLo3 *)&(*slotB)->flags.bytes.b214)->lo3 = 4;
        obj_load_record((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached), 7, 0, NULL, 0);
        obj_set_id((struct FieldObj *)(*slotA), 0x104E);
        obj_set_id((struct FieldObj *)(*slotB), 0x1033);
        ((struct Bit3 *)&obj->flags20A)->bit3 = 0;
        {
            struct FieldObj *a4 = *slotA;

            a4->animSpeed = ((struct PairSprite *)a4->sprite)->prio20 = obj->flagsFB >> 3;
        }
        set_slot_value(0xDB, -1);
        break;
    }

    case 0x6F:
    case 0x71:
    {
        struct FieldObj **slotA = &obj->subA;
        struct FieldObj *a = *slotA;

        if ((s16)a->action <= 0x73)
        {
            if (obj->flags20A & 2)
            {
                struct FieldObj *b = obj->subB;

                a->moveSpeed = 0;
                b->moveSpeed = 0;
                a->walkSpeed = 0;
                b->walkSpeed = 0;
                mode = 3;
            }
            else if (--obj->timer26E == 0)
            {
                a = *slotA;
                a->moveSpeed +=
                    ((s16)obj->subB->action == 0x6F ? 0x100 : -0x100) >> (((u32)obj->flagsFB << 29) >> 31);
                {
                    struct FieldObj **slotB = &obj->subB;
                    struct FieldObj **slotA2;

                    struct FieldObj *a3;

                    {
                        struct FieldObj *b = *slotB;
                        struct FieldObj *a2;

                        slotA2 = &obj->subA;
                        a2 = *slotA2;
                        b->moveSpeed = a2->moveSpeed;
                        a2->walkSpeed = a2->moveSpeed;
                        b->walkSpeed = a2->moveSpeed;
                    }

                    a3 = *slotA2;
                    if (a3->moveSpeed <= 0)
                    {
                        struct FieldObj *b2 = *slotB;

                        a3->moveSpeed = 0;
                        b2->moveSpeed = 0;
                        a3->walkSpeed = 0;
                        b2->walkSpeed = 0;
                        mode = 3;
                    }
                    else if (a3->moveSpeed == (0x400 >> (((u32)obj->flagsFB << 29) >> 31)))
                    {
                        struct FieldObj *b2 = *slotB;

                        b2->action = 0x70;
                        a3->action = 0x70;
                    }
                    else
                    {
                        obj->timer26E = 4;
                    }
                }
            }
        }
    }
    /* fallthrough */
    case 0x70:
    {
        struct FieldObj **slotB = &obj->subB;
        struct FieldObj *b = *slotB;

        if (b->jumpFrame >= 0)
        {
            ((struct StateLo3 *)&b->flags.bytes.b214)->lo3 = 3;
            (*slotB)->action = 0x74;
            obj_set_id((struct FieldObj *)(*slotB), 0x1001);
            break;
        }
    }
        if (obj->flags20A & 2)
        {
            mode = 3;
            break;
        }
        if (obj->phase12A > 2)
            break;
        if (obj_test_mode(obj, 4) || obj_test_mode(obj, 1) || obj_test_mode(obj, 2) || obj_test_mode(obj, 3))
            reset_slot_50(obj);
        {
            struct FieldObj *a = obj->subA;

            if (a->posZ + a->zOffset == a->prev.posZ + a->prev.zOffset &&
                (a->zOffset == 0 || a->standingOn != -1) &&
                (obj->subB->zOffset == 0 || obj->subB->standingOn != -1) &&
                (*(u16 *)(struct DirByte *)&a->touch & 0x7878) &&
                ((a->speedX != 0 && a->speedY != 0) || (a->posX == a->prev.posX && a->posY == a->prev.posY)))
            {
                struct FieldObj *a2;
                s16 state;

                sound_stop_song(0xDB);
                a2 = obj->subA;
                state = a2->action;
                if (state == 0x70)
                {
                    u32 inRange = 0;
                    s16 vx = a2->speedX;

                    if (vx == 0)
                    {
                        s32 dy = a2->posY - a2->prev.posY;

                        if (a2->speedY < 0)
                        {
                            if (dy > a2->speedY)
                                inRange = 1;
                        }
                        else if (dy < a2->speedY)
                            inRange = 1;
                    }
                    else if (a2->speedY == 0)
                    {
                        s32 dx = a2->posX - a2->prev.posX;

                        if (vx < 0)
                        {
                            if (dx > a2->speedX)
                                inRange = 1;
                        }
                        else if (dx < a2->speedX)
                            inRange = 1;
                    }

                    {
                        struct FieldObj *a3 = obj->subA;

                        if (*(u8 *)(struct DirByte *)&a3->touch & 0x78)
                        {
                            if (inRange)
                            {
                                if (a3->posX == a3->prev.posX && a3->posY == a3->prev.posY)
                                {
                                    if ((((struct FieldObj *)obj->entries[a3->u.bro.contact.bits.index])
                                             ->flags.bytes.b20E &
                                         0x38) == 0x28)
                                    {
                                        struct FieldObj *b = obj->subB;

                                        a3->action = 0x72;
                                        b->action = 0x72;
                                    }
                                    else
                                        mode = 3;
                                }
                            }
                            else if ((a3->posX == a3->prev.posX && a3->speedX != 0) ||
                                     (a3->posY == a3->prev.posY && a3->speedY != 0))
                                mode = 3;
                        }
                        else
                        {
                            struct CellAttr *attr = (struct CellAttr *)a3->hitTile;

                            if (attr->b7 && attr->n8 + attr->n12 + attr->n20 <= 1U)
                                mode = 3;
                            else if (inRange)
                            {
                                struct FieldObj *b = obj->subB;

                                obj->subA->action = 0x72;
                                b->action = 0x72;
                            }
                            else
                                mode = 3;
                        }
                    }

                    {
                        struct FieldObj **slotB = &obj->subB;

                        if ((s16)(*slotB)->action == 0x72)
                        {
                            struct FieldObj **slotA = &obj->subA;

                            obj_set_id((struct FieldObj *)(*slotA), 0x1049);
                            unlink_d54((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached));
                            obj->subB->touch.bits.dir = obj->subA->touch.bits.dir;
                            obj->subB->posX =
                                obj->subA->posX - (gDirVectors[obj->subA->touch.bits.dir * 2] << 2);
                            obj->subB->posY =
                                obj->subA->posY - (gDirVectors[obj->subA->touch.bits.dir * 2 + 1] << 2);
                            obj->timer26E = 15;
                            obj->timer272 = 8;
                        }
                    }
                }
                else if (state == 0x6F)
                    mode = 3;
            }
            else if ((s16)obj->subB->action == 0x70)
            {
                u16 mask = *obj->keys & 0xF0;

                if (mask)
                {
                    u16 *row = &gRomCellMasks[obj->subA->touch.bits.dir * 3];
                    s32 i;

                    for (i = 3; i != 0; i--, row++)
                    {
                        if (mask == *row)
                            break;
                    }
                    if (i == 0)
                        mode = 1;
                }
                if (*obj->keys & ((struct PairFrames *)((u8 *)obj->subA->u.bro.slot))->keys)
                    mode = 1;
            }
        }
        if ((s16)obj->subB->action <= 0x70 &&
            ((struct Bits26Mid *)(union PairSubType26 *)&obj->subA->touch.bytes.b26)->mid2)
            mode = 1;
        break;

    case 0x72:
        if (--obj->timer272 == 0)
            set_slot_value(0x43, -1);
        obj->timer26E--;
        if (obj->timer26E != 0)
            break;
        obj->subB->posX = obj->subA->posX - (gDirVectors[obj->subA->touch.bits.dir * 2] << 4);
        obj->subB->posY = obj->subA->posY - (gDirVectors[obj->subA->touch.bits.dir * 2 + 1] << 4);
        {
            struct FieldObj *b = obj->subB;

            obj->subA->action = 0x73;
            b->action = 0x73;
        }
        obj->timer26E = 20;
        ((struct PairVtbl *)((u8 *)obj->subA->klass))
            ->step38.fn((u8 *)obj->subA + ((struct PairVtbl *)((u8 *)obj->subA->klass))->step38.offset, 1);
        serial_schedule(0, 20, 0);
        break;

    case 0x73:
        if (--obj->timer26E != 0)
            break;
        {
            struct FieldObj *b = obj->subB;
            struct FieldObj *a = obj->subA;

            a->moveSpeed = obj->move100;
            b->moveSpeed = obj->move100;
            a->walkSpeed = obj->move100;
            b->walkSpeed = obj->move100;
        }
        mode = 3;
        break;

    case 0x74:
    {
        struct FieldObj *b = obj->subB;

        if (b->jumpFrame == -1)
            b->action = 0x75;
        break;
    }

    case 0x76:
    {
        struct FieldObj **slotB = &obj->subB;

        if ((overlaps_entry_lists(obj, (*slotB)) == 0 &&
             ((*slotB)->zOffset == 0 || (*slotB)->standingOn != -1)) ||
            obj_flags_2b5_07_set((struct FieldObj *)(*slotB)) == 0)
        {
            struct FieldObj **slotB2 = &obj->subB;

            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB2)) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_finish_move_step((struct FieldObj *)(*slotB2));
            mode = 3;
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

    zero = 0;
    if ((s16)obj->subA->action <= 0x73 && (s16)obj->subB->action <= 0x73)
    {
        try_engage_pair(obj, obj->subA, 1, 1, zero);
        if (obj->subB->u.bro.flags.bytes.b35A & 2)
        {
            obj->subB->u.bro.flags.bits.onTileCorners = obj_tile_corners_check((struct TileObj *)obj->subB);
            obj->subB->flags.bits.airborne = obj->subB->u.bro.flags.bits.onTileCorners;
        }
    }
    if ((s16)obj->subA->action == 0x75 && (s16)obj->subB->action == 0x75)
        mode = 3;

    if ((obj->phase12A <= 2 || obj->phase12A == 11) && mode != 0)
    {
        if (mode == 1)
        {
            struct FieldObj **slotA = &obj->subA;
            struct FieldObj **slotB;

            (*slotA)->moveSpeed -= 0x100;
            slotB = &obj->subB;
            {
                struct FieldObj *b = *slotB;
                struct FieldObj *a = *slotA;

                b->moveSpeed = a->moveSpeed;
                a->walkSpeed = a->moveSpeed;
                b->walkSpeed = a->moveSpeed;
            }
            obj->timer26E = 4;
            {
                struct FieldObj *a = *slotA;
                struct FieldObj *b = *slotB;

                b->action = 0x71;
                a->action = 0x71;
            }
        }
        else
        {
            struct FieldObj **slotB = &obj->subB;

            struct FieldObj **slotA;

            {
                struct FieldObj *b = *slotB;
                struct FieldObj *a;

                slotA = &obj->subA;
                a = *slotA;
                a->moveSpeed = obj->move100;
                b->moveSpeed = obj->move100;
                a->walkSpeed = obj->move100;
                b->walkSpeed = obj->move100;
            }

            {
                struct FieldObj *b = *slotB;

                b->heading = b->touch.bits.dir << 5;
            }
            {
                struct FieldObj *a = *slotA;

                a->heading = a->touch.bits.dir << 5;
            }
            ((struct StateLo3 *)&(*slotB)->flags.bytes.b214)->lo3 = 3;
            ((struct StateLo3 *)&(*slotA)->flags.bytes.b214)->lo3 = 3;
            obj_set_id((struct FieldObj *)(*slotB), 0x1001);
            obj_set_id((struct FieldObj *)(*slotA), 0x1002);
            unlink_d54((struct Sprite *)((struct PairSprite *)(*slotB)->u.bro.attached));
            {
                struct FieldObj *a = *slotA;

                a->animSpeed = ((struct PairSprite *)a->sprite)->prio20 = obj->flagsFB >> 3;
            }
            sound_stop_song(0x158);
            sound_stop_song(0xDB);
            if (!(obj->flags2B8 & 0x10) && mode == 2)
            {
                (*slotB)->flags.bits.unk20D_6 = 0;
                {
                    struct FieldObj *b = *slotB;
                    struct FieldObj *a = *slotA;

                    contacts_obj_start_move((struct MoveObj *)b, MOVE_BY_SPEED, 0, a->posX / 0x100,
                                            a->posY / 0x100, a->posZ / 0x100, obj->move100);
                }
                {
                    struct FieldObj *b = *slotB;
                    struct FieldObj *a = *slotA;

                    a->action = 0x76;
                    b->action = 0x76;
                }
            }
            else
            {
                {
                    struct PairFrames *fb = (struct PairFrames *)((u8 *)obj->subB->u.bro.slot);

                    ((struct PairFrames *)((u8 *)obj->subA->u.bro.slot))->count = 0;
                    fb->count = 0;
                }
                {
                    struct FieldObj *b = obj->subB;

                    obj->subA->action = 0;
                    b->action = 0;
                }
                {
                    struct FieldObj *b = obj->subB;
                    struct FieldObj *a = obj->subA;

                    ((struct HalfBit6 *)&a->u.bro.touch.bytes.b351)->bit6 = 0;
                    ((struct HalfBit6 *)&b->u.bro.touch.bytes.b351)->bit6 = 0;
                }
                {
                    struct FieldObj *b = obj->subB;
                    struct FieldObj *a = obj->subA;

                    ((struct HalfBit3 *)&a->u.bro.flags.bytes.b358)->bit3 = 0;
                    ((struct HalfBit3 *)&b->u.bro.flags.bytes.b358)->bit3 = 0;
                }
                obj->subB->flags.bits.airborne = 0;
                obj->subB->flags.bits.unk20D_6 = 1;
                obj->subB->u.bro.flags.bits.onTileCorners = 0;
                obj->state246.bits.mode = 0;
                ((struct Bit0 *)&obj->flags208)->b0 = 1;
                obj->flags20B &= 0x7F;
                ((struct HalfBit3 *)&obj->flags20A)->bit3 = 0;
                if (obj->flags20B & 0x40)
                {
                    ((struct HalfBit6 *)&obj->flags20B)->bit6 = 0;
                    ((struct Bit4 *)&obj->flags2B8)->bit4 = 0;
                    obj->subA->flags.bits.stoppedByTiles = 1;
                    obj->subB->flags.bits.stoppedByTiles = 1;
                }
                {
                    struct FieldObj *b = obj->subB;
                    struct FieldObj *a = obj->subA;

                    a->flags.bits.fixedPriority = 1;
                    b->flags.bits.fixedPriority = 1;
                }
                pair_turn_and_sample(obj, 0);
            }
        }
    }

    {
        struct FieldObj *b = obj->subB;

        if ((u16)(b->action - 0x6F) <= 2)
            ((struct PairSprite *)b->sprite)->prio20 = b->moveSpeed / 16;
        else
            ((struct PairSprite *)b->sprite)->prio20 = obj->flagsFB >> 3;
    }
}
