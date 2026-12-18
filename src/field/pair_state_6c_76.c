/* Pair start for state 0x6C and the step for states 0x6C to 0x76. */

#include "global.h"
#include "struct/room.h"
#include "struct/vt_slot.h"
#include "struct/bit5.h"
#include "struct/pair_frames.h"
#include "struct/pair_spr.h"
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
#include "struct/action246.h"
#include "globals.h"
#include "struct/pair_sub.h"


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
    obj_shift_state_slots((struct Obj *)obj->subA);
    advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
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
        struct PairFrames *fb = (struct PairFrames *)obj->subB->frames;
        ((struct PairFrames *)obj->subA->frames)->count = 0xC;
        fb->count = 0xC;
    }
    {
        struct PairSub *b = obj->subB;
        obj->subA->state4 = 0x6C;
        b->state4 = 0x6C;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bit6 *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bit6 *)&b->flags351)->bit6 = 1;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bit3 *)&obj->subA->flags358)->bit3 = 1;
        ((struct Bit3 *)&b->flags358)->bit3 = 1;
    }
    ((struct Bit1 *)&obj->subB->flags35A)->b1 = 1;
    obj_setup_aux_sprite((struct UnitObj *)obj->subB, 2);
    obj->timer26E = 0;
    ((struct Bit0 *)&obj->flags208)->b0 = 0;
    ((struct Bit7 *)&obj->flags20B)->bit7 = 1;
    ((struct StateLo3 *)&obj->subA->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)obj->subA, 0x104D);
    ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)obj->subB, 0x1026);
    {
        struct PairSub *a = obj->subA;
        a->sprite->value20 = 8;
        a->field239 = 8;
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
        ((struct HalfBit3 *)&obj->subA->flags20D)->bit3 = 0;
        ((struct HalfBit3 *)&obj->subB->flags20D)->bit3 = 0;
    }

    switch ((s16)obj->subA->state4)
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
        if (obj->subA->flags351 & 0x40)
            break;
    case 0x74:
    {
        struct PairSub **slotA = &obj->subA;

        set_dir_and_offsets((struct FollowObj *)obj, (*slotA)->dir2);
        child_forward_obj_step_motion((struct Obj *)(*slotA), (struct CtObj **)obj->entries);
        moved = 1;
        break;
    }
    }

    if (obj->flags2B8 & 0x10)
    {
        struct PairSub *a;

        update_sub_bounds(obj);
        a = obj->subA;
        if (!(a->flags353 & 2))
            update_linked_pos((struct Obj *)a, (struct Obj **)obj->entries, 0, 1);
        queue_sub_motion((struct SceneObj *)obj);
    }
    else
    {
        struct PairSub **slotA = &obj->subA;
        struct PairSub *a;
        struct PairVtSlot *entry;

        pair_call_entry_routine(obj, *slotA);
        obj_advance_motion((struct FieldObj *)(*slotA));
        a = *slotA;
        entry = &((struct PairVtbl *)a->routines)->step68;
        entry->fn((u8 *)a + entry->offset);
        if (moved)
        {
            s32 idx;

            snap_to_tile_edge((struct TileObj *)(*slotA));
            update_linked_pos((struct Obj *)(*slotA), (struct Obj **)obj->entries, 0, 0);
            idx = obj_link_index((struct Obj *)(*slotA));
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
            queue_sub_motion((struct SceneObj *)obj);
            {
                struct PairSub *a2 = obj->subA;

                if (a2->flags353 & 8)
                    update_facing_bits((struct Obj *)a2);
            }
        }
        else
        {
            struct PairSub *a2 = *slotA;

            if ((s16)a2->state4 == 0x75)
                update_linked_pos((struct Obj *)a2, (struct Obj **)obj->entries, 0, 0);
        }
    }

    {
        struct PairSub **slotA = &obj->subA;
        struct PairSub *a = *slotA;

        if (((u16)(a->state4 - 0x6F) <= 2 || a->state4 == 0x75) && a->path25C >= 0)
        {
            ((struct StateLo3 *)&a->stateBits214)->lo3 = 3;
            (*slotA)->state4 = 0x74;
            obj_set_id((struct UnitObj *)(*slotA), 0x1002);
            {
                struct PairSub **slotB = &obj->subB;

                ((struct Bit6 *)&(*slotB)->flags20D)->bit6 = 1;
                unlink_d54((struct Sprite *)(*slotB)->attached36C);
            }
        }
    }

    {
        struct PairSub **slotA = &obj->subA;
        struct PairSub *a = *slotA;

        if ((s16)a->state4 == 0x74 && a->path25C == -1)
        {
            a->ofsY244 = 0;
            a->ofsX242 = 0;
            (*slotA)->state4 = 0x75;
        }
    }

    switch ((s16)obj->subB->state4)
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
        child_forward_obj_step_motion((struct Obj *)obj->subB, (struct CtObj **)obj->entries);
        break;
    }

    if (obj->flags2B8 & 0x10)
    {
        struct PairSub *b = obj->subB;

        if (!(b->flags353 & 2))
            update_linked_pos((struct Obj *)b, (struct Obj **)obj->entries, 0, 1);
    }
    else
    {
        struct PairSub **slotB = &obj->subB;
        struct PairSub *b;
        struct PairSub *a;
        struct PairVtSlot *entry;

        pair_call_entry_routine(obj, *slotB);
        obj_advance_motion((struct FieldObj *)(*slotB));
        b = *slotB;
        entry = &((struct PairVtbl *)b->routines)->step68;
        entry->fn((u8 *)b + entry->offset);
        update_linked_pos((struct Obj *)(*slotB), (struct Obj **)obj->entries, 0, 0);
        sync_mode_353((struct SyncPair *)obj);
        a = obj->subA;
        if ((s16)a->state4 <= 0x73 && a->path25C == -1)
            (*slotB)->path25C = a->path25C;
    }

    mode = 0;
    switch ((s16)obj->subB->state4)
    {
    case 0x6C:
        if ((s16)obj->timer26E < 60)
        {
            struct CellRecord *row;
            u32 i;

            obj->timer26E++;
            row = gRomCellRecord;
            for (i = 0; i < 4; i++, row++)
            {
                if (row->tick == (s16)obj->timer26E)
                {
                    struct PairSub *a;

                    obj_load_record((struct Sprite *)obj->subB->attached36C, row->rec, 0, NULL, 0);
                    a = obj->subA;
                    a->field239 = a->sprite->value20 = row->value;
                    if ((s16)obj->timer26E == 59)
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
            struct PairSub **slotB = &obj->subB;

            if (*keys & ((struct PairFrames *)(*slotB)->frames)->keys)
                break;
            if ((s16)obj->timer26E < 60)
            {
                sound_stop_song(0x157);
                mode = 3;
                break;
            }
            sound_stop_song(0x158);
            {
                struct PairSub *b = *slotB;

                obj->subA->state4 = 0x6D;
                b->state4 = 0x6D;
            }
            ((struct PairVtbl *)(*slotB)->routines)->step38.fn((u8 *)*slotB + ((struct PairVtbl *)(*slotB)->routines)->step38.offset, 1);
            (*slotB)->sprite->flags12.bits.mode = 1;
            set_slot_value(0x9C, -1);
        }
        break;

    case 0x6D:
    {
        struct PairSub **slotB = &obj->subB;
        struct PairSub *b = *slotB;

        if (!(b->sprite->flags12.byte & 8))
            break;
        ((struct StateLo3 *)&b->stateBits214)->lo3 = 0;
        {
            struct PairSub *b2 = *slotB;

            obj->subA->state4 = 0x6E;
            b2->state4 = 0x6E;
        }
        obj_load_record((struct Sprite *)(*slotB)->attached36C, 5, 0, NULL, 0);
        ((struct ModeBits12 *)&((struct PairAux *)(*slotB)->attached36C)->flags12)->mode = 1;
        break;
    }

    case 0x6E:
    {
        struct PairSub **slotB = &obj->subB;
        struct PairSub *b = *slotB;
        struct PairAux *att = (struct PairAux *)b->attached36C;
        struct PairSub **slotA;
        struct PairSub *a;

        if (att->unk21 != 5)
            break;
        if (!(att->flags12 & 8))
            break;
        slotA = &obj->subA;
        a = *slotA;
        a->move23E = 0x100;
        b->move23E = 0x100;
        a->move260 = 0x100;
        b->move260 = 0x100;
        {
            struct PairSub *b2 = *slotB;
            struct PairSub *a2 = *slotA;

            ((struct HalfBit6 *)&a2->flags351)->bit6 = 0;
            ((struct HalfBit6 *)&b2->flags351)->bit6 = 0;
        }
        obj->timer26E = 4;
        {
            struct PairSub *a3 = *slotA;
            struct PairSub *b3 = *slotB;

            b3->state4 = 0x6F;
            a3->state4 = 0x6F;
        }
        pair_turn_and_sample((struct SceneObj *)obj, 0);
        ((struct StateLo3 *)&(*slotB)->stateBits214)->lo3 = 4;
        obj_load_record((struct Sprite *)(*slotB)->attached36C, 7, 0, NULL, 0);
        obj_set_id((struct UnitObj *)(*slotA), 0x104E);
        obj_set_id((struct UnitObj *)(*slotB), 0x1033);
        ((struct Bit3 *)&obj->flags20A)->bit3 = 0;
        {
            struct PairSub *a4 = *slotA;

            a4->field239 = a4->sprite->value20 = obj->flagsFB >> 3;
        }
        set_slot_value(0xDB, -1);
        break;
    }

    case 0x6F:
    case 0x71:
    {
        struct PairSub **slotA = &obj->subA;
        struct PairSub *a = *slotA;

        if ((s16)a->state4 <= 0x73)
        {
            if (obj->flags20A & 2)
            {
                struct PairSub *b = obj->subB;

                a->move23E = 0;
                b->move23E = 0;
                a->move260 = 0;
                b->move260 = 0;
                mode = 3;
            }
            else if (--obj->timer26E == 0)
            {
                a = *slotA;
                a->move23E += ((s16)obj->subB->state4 == 0x6F ? 0x100 : -0x100) >> (((u32)obj->flagsFB << 29) >> 31);
                {
                    struct PairSub **slotB = &obj->subB;
                    struct PairSub **slotA2;
                    struct PairSub *a3;

                    {
                        struct PairSub *b = *slotB;
                        struct PairSub *a2;

                        slotA2 = &obj->subA;
                        a2 = *slotA2;
                        b->move23E = a2->move23E;
                        a2->move260 = a2->move23E;
                        b->move260 = a2->move23E;
                    }
                    a3 = *slotA2;
                    if (a3->move23E <= 0)
                    {
                        struct PairSub *b2 = *slotB;

                        a3->move23E = 0;
                        b2->move23E = 0;
                        a3->move260 = 0;
                        b2->move260 = 0;
                        mode = 3;
                    }
                    else if (a3->move23E == (0x400 >> (((u32)obj->flagsFB << 29) >> 31)))
                    {
                        struct PairSub *b2 = *slotB;

                        b2->state4 = 0x70;
                        a3->state4 = 0x70;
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
        struct PairSub **slotB = &obj->subB;
        struct PairSub *b = *slotB;

        if (b->path25C >= 0)
        {
            ((struct StateLo3 *)&b->stateBits214)->lo3 = 3;
            (*slotB)->state4 = 0x74;
            obj_set_id((struct UnitObj *)(*slotB), 0x1001);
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
        if (obj_test_mode((struct Obj *)obj, 4) || obj_test_mode((struct Obj *)obj, 1) || obj_test_mode((struct Obj *)obj, 2) || obj_test_mode((struct Obj *)obj, 3))
            reset_slot_50(obj);
        {
            struct PairSub *a = obj->subA;

            if (a->posZ + a->posZB == a->unk3C + a->unk40
                && (a->posZB == 0 || a->unk01 != -1)
                && (obj->subB->posZB == 0 || obj->subB->unk01 != -1)
                && (*(u16 *)&a->dir24 & 0x7878)
                && ((a->ofsX242 != 0 && a->ofsY244 != 0) || (a->posX == a->unk34 && a->posY == a->unk38)))
            {
                struct PairSub *a2;
                s16 state;

                sound_stop_song(0xDB);
                a2 = obj->subA;
                state = a2->state4;
                if (state == 0x70)
                {
                    u32 inRange = 0;
                    s16 vx = a2->ofsX242;

                    if (vx == 0)
                    {
                        s32 dy = a2->posY - a2->unk38;

                        if (a2->ofsY244 < 0)
                        {
                            if (dy > a2->ofsY244)
                                inRange = 1;
                        }
                        else if (dy < a2->ofsY244)
                            inRange = 1;
                    }
                    else if (a2->ofsY244 == 0)
                    {
                        s32 dx = a2->posX - a2->unk34;

                        if (vx < 0)
                        {
                            if (dx > a2->ofsX242)
                                inRange = 1;
                        }
                        else if (dx < a2->ofsX242)
                            inRange = 1;
                    }

                    {
                    struct PairSub *a3 = obj->subA;

                    if (*(u8 *)&a3->dir24 & 0x78)
                    {
                        if (inRange)
                        {
                            if (a3->posX == a3->unk34 && a3->posY == a3->unk38)
                            {
                                if ((((struct PairSub *)obj->entries[a3->slot33C.bits.index])->state20E & 0x38) == 0x28)
                                {
                                    struct PairSub *b = obj->subB;

                                    a3->state4 = 0x72;
                                    b->state4 = 0x72;
                                }
                                else
                                    mode = 3;
                            }
                        }
                        else if ((a3->posX == a3->unk34 && a3->ofsX242 != 0) || (a3->posY == a3->unk38 && a3->ofsY244 != 0))
                            mode = 3;
                    }
                    else
                    {
                        struct CellAttr *attr = a3->attr224;

                        if (attr->b7 && attr->n8 + attr->n12 + attr->n20 <= 1U)
                            mode = 3;
                        else if (inRange)
                        {
                            struct PairSub *b = obj->subB;

                            obj->subA->state4 = 0x72;
                            b->state4 = 0x72;
                        }
                        else
                            mode = 3;
                    }
                    }

                    {
                        struct PairSub **slotB = &obj->subB;

                        if ((s16)(*slotB)->state4 == 0x72)
                        {
                            struct PairSub **slotA = &obj->subA;

                            obj_set_id((struct UnitObj *)(*slotA), 0x1049);
                            unlink_d54((struct Sprite *)(*slotB)->attached36C);
                            obj->subB->dir24.dir = obj->subA->dir24.dir;
                            obj->subB->posX = obj->subA->posX - (gDirVectors[obj->subA->dir24.dir * 2] << 2);
                            obj->subB->posY = obj->subA->posY - (gDirVectors[obj->subA->dir24.dir * 2 + 1] << 2);
                            obj->timer26E = 15;
                            obj->timer272 = 8;
                        }
                    }
                }
                else if (state == 0x6F)
                    mode = 3;
            }
            else if ((s16)obj->subB->state4 == 0x70)
            {
                u16 mask = *obj->keys & 0xF0;

                if (mask)
                {
                    u16 *row = &gRomCellMasks[obj->subA->dir24.dir * 3];
                    s32 i;

                    for (i = 3; i != 0; i--, row++)
                    {
                        if (mask == *row)
                            break;
                    }
                    if (i == 0)
                        mode = 1;
                }
                if (*obj->keys & ((struct PairFrames *)obj->subA->frames)->keys)
                    mode = 1;
            }
        }
        if ((s16)obj->subB->state4 <= 0x70 && ((struct Bits26Mid *)&obj->subA->type26)->mid2)
            mode = 1;
        break;

    case 0x72:
        if (--obj->timer272 == 0)
            set_slot_value(0x43, -1);
        obj->timer26E--;
        if (obj->timer26E != 0)
            break;
        obj->subB->posX = obj->subA->posX - (gDirVectors[obj->subA->dir24.dir * 2] << 4);
        obj->subB->posY = obj->subA->posY - (gDirVectors[obj->subA->dir24.dir * 2 + 1] << 4);
        {
            struct PairSub *b = obj->subB;

            obj->subA->state4 = 0x73;
            b->state4 = 0x73;
        }
        obj->timer26E = 20;
        ((struct PairVtbl *)obj->subA->routines)->step38.fn((u8 *)obj->subA + ((struct PairVtbl *)obj->subA->routines)->step38.offset, 1);
        serial_schedule(0, 20, 0);
        break;

    case 0x73:
        if (--obj->timer26E != 0)
            break;
        {
            struct PairSub *b = obj->subB;
            struct PairSub *a = obj->subA;

            a->move23E = obj->move100;
            b->move23E = obj->move100;
            a->move260 = obj->move100;
            b->move260 = obj->move100;
        }
        mode = 3;
        break;

    case 0x74:
    {
        struct PairSub *b = obj->subB;

        if (b->path25C == -1)
            b->state4 = 0x75;
        break;
    }

    case 0x76:
    {
        struct PairSub **slotB = &obj->subB;

        if ((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slotB)) == 0 && ((*slotB)->posZB == 0 || (*slotB)->unk01 != -1))
            || obj_flags_2b5_07_set((struct FieldObj *)(*slotB)) == 0)
        {
            struct PairSub **slotB2 = &obj->subB;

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
            update_linked_pos((struct Obj *)(*slotB), (struct Obj **)obj->entries, 0, 0);
        }
        break;
    }
    }

    zero = 0;
    if ((s16)obj->subA->state4 <= 0x73 && (s16)obj->subB->state4 <= 0x73)
    {
        try_engage_pair(obj, obj->subA, 1, 1, zero);
        if (obj->subB->flags35A.byte & 2)
        {
            obj->subB->flags35A.bits.b1 = obj_tile_corners_check((struct TileObj *)obj->subB);
            obj->subB->flags20D.bits.b5 = obj->subB->flags35A.bits.b1;
        }
    }
    if ((s16)obj->subA->state4 == 0x75 && (s16)obj->subB->state4 == 0x75)
        mode = 3;

    if ((obj->phase12A <= 2 || obj->phase12A == 11) && mode != 0)
    {
        if (mode == 1)
        {
            struct PairSub **slotA = &obj->subA;
            struct PairSub **slotB;

            (*slotA)->move23E -= 0x100;
            slotB = &obj->subB;
            {
                struct PairSub *b = *slotB;
                struct PairSub *a = *slotA;

                b->move23E = a->move23E;
                a->move260 = a->move23E;
                b->move260 = a->move23E;
            }
            obj->timer26E = 4;
            {
                struct PairSub *a = *slotA;
                struct PairSub *b = *slotB;

                b->state4 = 0x71;
                a->state4 = 0x71;
            }
        }
        else
        {
            struct PairSub **slotB = &obj->subB;
            struct PairSub **slotA;

            {
                struct PairSub *b = *slotB;
                struct PairSub *a;

                slotA = &obj->subA;
                a = *slotA;
                a->move23E = obj->move100;
                b->move23E = obj->move100;
                a->move260 = obj->move100;
                b->move260 = obj->move100;
            }
            {
                struct PairSub *b = *slotB;

                b->dir2 = b->dir24.dir << 5;
            }
            {
                struct PairSub *a = *slotA;

                a->dir2 = a->dir24.dir << 5;
            }
            ((struct StateLo3 *)&(*slotB)->stateBits214)->lo3 = 3;
            ((struct StateLo3 *)&(*slotA)->stateBits214)->lo3 = 3;
            obj_set_id((struct UnitObj *)(*slotB), 0x1001);
            obj_set_id((struct UnitObj *)(*slotA), 0x1002);
            unlink_d54((struct Sprite *)(*slotB)->attached36C);
            {
                struct PairSub *a = *slotA;

                a->field239 = a->sprite->value20 = obj->flagsFB >> 3;
            }
            sound_stop_song(0x158);
            sound_stop_song(0xDB);
            if (!(obj->flags2B8 & 0x10) && mode == 2)
            {
                ((struct Bit6 *)&(*slotB)->flags20D)->bit6 = 0;
                {
                    struct PairSub *b = *slotB;
                    struct PairSub *a = *slotA;

                    contacts_obj_start_move((struct MoveObj *)b, MOVE_BY_SPEED, 0, a->posX / 0x100, a->posY / 0x100,
                                            a->posZ / 0x100, (u16)obj->move100);
                }
                {
                    struct PairSub *b = *slotB;
                    struct PairSub *a = *slotA;

                    a->state4 = 0x76;
                    b->state4 = 0x76;
                }
            }
            else
            {
                {
                    struct PairFrames *fb = (struct PairFrames *)obj->subB->frames;

                    ((struct PairFrames *)obj->subA->frames)->count = 0;
                    fb->count = 0;
                }
                {
                    struct PairSub *b = obj->subB;

                    obj->subA->state4 = 0;
                    b->state4 = 0;
                }
                {
                    struct PairSub *b = obj->subB;
                    struct PairSub *a = obj->subA;

                    ((struct HalfBit6 *)&a->flags351)->bit6 = 0;
                    ((struct HalfBit6 *)&b->flags351)->bit6 = 0;
                }
                {
                    struct PairSub *b = obj->subB;
                    struct PairSub *a = obj->subA;

                    ((struct HalfBit3 *)&a->flags358)->bit3 = 0;
                    ((struct HalfBit3 *)&b->flags358)->bit3 = 0;
                }
                ((struct Bit5 *)&obj->subB->flags20D)->bit5 = 0;
                ((struct Bit6 *)&obj->subB->flags20D)->bit6 = 1;
                ((struct Bit1 *)&obj->subB->flags35A)->b1 = 0;
                obj->state246.bits.mode = 0;
                ((struct Bit0 *)&obj->flags208)->b0 = 1;
                obj->flags20B &= 0x7F;
                ((struct HalfBit3 *)&obj->flags20A)->bit3 = 0;
                if (obj->flags20B & 0x40)
                {
                    ((struct HalfBit6 *)&obj->flags20B)->bit6 = 0;
                    ((struct Bit4 *)&obj->flags2B8)->bit4 = 0;
                    ((struct Bit3 *)&obj->subA->flags20D)->bit3 = 1;
                    ((struct Bit3 *)&obj->subB->flags20D)->bit3 = 1;
                }
                {
                    struct PairSub *b = obj->subB;
                    struct PairSub *a = obj->subA;

                    ((struct Bit2 *)&a->flags20F)->bit2 = 1;
                    ((struct Bit2 *)&b->flags20F)->bit2 = 1;
                }
                pair_turn_and_sample((struct SceneObj *)obj, 0);
            }
        }
    }

    {
        struct PairSub *b = obj->subB;

        if ((u16)(b->state4 - 0x6F) <= 2)
            b->sprite->value20 = b->move23E / 16;
        else
            b->sprite->value20 = obj->flagsFB >> 3;
    }
}
