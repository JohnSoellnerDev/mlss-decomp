/* Pair start for state 0x6C and the step for states 0x6C to 0x76. */

#include "global.h"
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

/* The helper sprite attached to a part (PairSub.attached36C). */
struct PairAux
{
    u8 filler0[0x12];
    u8 flags12;
    u8 filler13[0x16 - 0x13];
    u16 kind16;
    u8 filler18[0x21 - 0x18];
    u8 unk21;
};

/* The map cell under a part (PairSub.attr224). */
struct CellAttr
{
    u8 lo7 : 7;
    u8 b7 : 1;
    u32 n8 : 4;
    u32 n12 : 4;
    u32 n16 : 4;
    u32 n20 : 4;
    u32 hi : 8;
};

struct PairSub
{
    u8 filler0;
    s8 link01;
    u8 dir2;
    u8 filler3;
    u16 state4;
    u8 filler6[0x0C - 0x06];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 posZB;
    u8 filler1C[0x24 - 0x1C];
    struct DirByte dir24;
    u8 filler25;
    struct
    {
        u32 lo4 : 4;
        u32 layer : 2;
        u32 hi2 : 2;
    } __attribute__((packed)) bits26;
    u8 filler27[0x29 - 0x27];
    s8 link29;
    u8 filler2A[0x34 - 0x2A];
    s32 savedX34; /* saved posX, posY, posZ, posZB */
    s32 savedY38;
    s32 savedZ3C;
    s32 savedZB40;
    u8 filler44[0x54 - 0x44];
    u8 group54;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    struct
    {
        u32 lo5 : 5;
        u32 bit5 : 1; /* copy of flags35A.b1 */
        u32 bit6 : 1;
        u32 bit7 : 1;
    } __attribute__((packed)) flags20D;
    u8 state20E;
    u8 flags20F;
    u8 filler210[0x212 - 0x210];
    u8 flags212;
    u8 filler213;
    u8 stateBits214;
    u8 filler215[0x224 - 0x215];
    struct CellAttr *attr224;
    u8 filler228[0x238 - 0x228];
    s8 link238;
    u8 field239;
    u8 filler23A;
    u8 unk23B;
    u8 filler23C[0x23E - 0x23C];
    s16 move23E;
    u8 filler240[0x242 - 0x240];
    s16 vx242;
    s16 vy244;
    u8 filler246[0x24C - 0x246];
    s32 unk24C;
    s32 unk250;
    u8 filler254[0x258 - 0x254];
    s32 unk258;
    s32 unk25C;
    s16 move260;
    u8 filler262[0x274 - 0x262];
    u16 offset274;
    u8 filler276[0x294 - 0x276];
    struct PairSpr *sprite;
    u8 filler298[0x2DE - 0x298];
    u16 value2DE;
    u8 filler2E0[0x338 - 0x2E0];
    struct PairVtbl *vt338;
    struct
    {
        s8 index : 7; /* into PairObj.entries */
        u8 flag : 1;
    } __attribute__((packed)) slot33C;
    u8 filler33D[0x351 - 0x33D];
    u8 flags351;
    u8 filler352;
    u8 flags353;
    u8 default354;
    u8 filler355[0x358 - 0x355];
    u8 flags358;
    u8 filler359;
    union
    {
        u8 raw;
        struct
        {
            u32 b0 : 1;
            u32 b1 : 1; /* standing on tile corners (obj_tile_corners_check) */
            u32 rest : 6;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) flags35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct PairFrames *frames;
    struct PairAux *attached36C;
};

struct PairObj
{
    u8 filler0[0x28];
    struct PairSub *entries[12];
    u8 filler58[0xD0 - 0x58];
    u16 *keysD0;
    u8 filler0D4[0xFA - 0xD4];
    struct
    {
        u32 lo4 : 4; /* the links already reported */
        u32 hi4 : 4;
    } __attribute__((packed)) linkBitsFA;
    u8 flagsFB;
    u8 filler0FC[0x100 - 0xFC];
    s16 move100;
    u8 filler102[0x12A - 0x102];
    u8 phase12A;
    u8 filler12B[0x200 - 0x12B];
    struct PairSub *subA;
    struct PairSub *subB;
    u8 flags208;
    u8 flags209;
    u8 flags20A;
    u8 select20B;
    u8 filler20C[0x246 - 0x20C];
    u8 state246;
    u8 filler247;
    s16 pixX;
    s16 pixY;
    u8 filler24C[0x26E - 0x24C];
    u16 timer26E;
    s16 count270;
    u16 timer272;
    u8 filler274[0x2B8 - 0x274];
    u8 flags2B8;
    u8 filler2B9[0x304 - 0x2B9];
    void *map304;
};

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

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

struct Action246
{
    u8 lo2 : 2;
    u8 action : 3;
    u8 hi3 : 3;
};


enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};
u8 try_engage_pair(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);
extern s16 gDirVectors[];
extern struct CellRecord gRomCellRecord[];
extern u16 gRomCellMasks[];

/* Facing, slot shift and animation step for A at the start of a pair state. */
static inline void pair_start_anim(struct PairObj *obj)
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
void sub_08036E28(struct PairObj *obj)
{
    pair_start_anim(obj);
    {
        struct PairFrames *fb = obj->subB->frames;
        obj->subA->frames->byte0 = 0xC;
        fb->byte0 = 0xC;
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
    ((struct Bit7 *)&obj->select20B)->bit7 = 1;
    ((struct StateLo3 *)&obj->subA->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)obj->subA, 0x104D);
    ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)obj->subB, 0x1026);
    {
        struct PairSub *a = obj->subA;
        a->sprite->value20 = 8;
        a->field239 = 8;
    }
    ((struct Action246 *)&obj->state246)->action = 5;
    set_slot_value(0x157, -1);
}

/* Plays sound `id` on the default slot. */
static inline void play_pair_sound(u32 id)
{
    set_slot_value(id, -1);
}

/* Pair states 0x6C-0x76: both parts step, then part B's state picks how the step ends (mode). */
void pair_state_6c_76_step(struct PairObj *obj)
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
        struct VtSlot *entry;

        pair_call_entry_routine(obj, *slotA);
        obj_advance_motion((struct FieldObj *)(*slotA));
        a = *slotA;
        entry = &a->vt338->step68;
        entry->fn((u8 *)a + entry->offset);
        if (moved)
        {
            s32 idx;

            snap_to_tile_edge((struct TileObj *)(*slotA));
            update_linked_pos((struct Obj *)(*slotA), (struct Obj **)obj->entries, 0, 0);
            idx = obj_link_index((struct Obj *)(*slotA));
            if (idx >= 0)
            {
                u32 linked = obj->linkBitsFA.lo4;
                s32 bit = 1 << idx;

                if (!(linked & bit))
                {
                    layer3_entries_by_attr(obj->map304, idx);
                    obj->linkBitsFA.lo4 |= bit;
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

        if (((u16)(a->state4 - 0x6F) <= 2 || a->state4 == 0x75) && a->unk25C >= 0)
        {
            ((struct StateLo3 *)&a->stateBits214)->lo3 = 3;
            (*slotA)->state4 = 0x74;
            obj_set_id((struct UnitObj *)(*slotA), 0x1002);
            {
                struct PairSub **slotB = &obj->subB;

                ((struct Bit6 *)&(*slotB)->flags20D)->bit6 = 1;
                unlink_d54((struct ObjNode *)(*slotB)->attached36C);
            }
        }
    }

    {
        struct PairSub **slotA = &obj->subA;
        struct PairSub *a = *slotA;

        if ((s16)a->state4 == 0x74 && a->unk25C == -1)
        {
            a->vy244 = 0;
            a->vx242 = 0;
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
        struct VtSlot *entry;

        pair_call_entry_routine(obj, *slotB);
        obj_advance_motion((struct FieldObj *)(*slotB));
        b = *slotB;
        entry = &b->vt338->step68;
        entry->fn((u8 *)b + entry->offset);
        update_linked_pos((struct Obj *)(*slotB), (struct Obj **)obj->entries, 0, 0);
        sync_mode_353((struct SyncPair *)obj);
        a = obj->subA;
        if ((s16)a->state4 <= 0x73 && a->unk25C == -1)
            (*slotB)->unk25C = a->unk25C;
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

                    obj_load_record((struct RecObj *)obj->subB->attached36C, row->rec, 0, (void (*)(void *, s32))0, 0);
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
            u16 *keys = obj->keysD0;
            struct PairSub **slotB = &obj->subB;

            if (*keys & (*slotB)->frames->half4)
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
            (*slotB)->vt338->step38.fn((u8 *)*slotB + (*slotB)->vt338->step38.offset, 1);
            ((struct ModeBits12 *)&(*slotB)->sprite->flags12)->mode = 1;
            set_slot_value(0x9C, -1);
        }
        break;

    case 0x6D:
    {
        struct PairSub **slotB = &obj->subB;
        struct PairSub *b = *slotB;

        if (!(b->sprite->flags12 & 8))
            break;
        ((struct StateLo3 *)&b->stateBits214)->lo3 = 0;
        {
            struct PairSub *b2 = *slotB;

            obj->subA->state4 = 0x6E;
            b2->state4 = 0x6E;
        }
        obj_load_record((struct RecObj *)(*slotB)->attached36C, 5, 0, (void (*)(void *, s32))0, 0);
        ((struct ModeBits12 *)&(*slotB)->attached36C->flags12)->mode = 1;
        break;
    }

    case 0x6E:
    {
        struct PairSub **slotB = &obj->subB;
        struct PairSub *b = *slotB;
        struct PairAux *att = b->attached36C;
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
        obj_load_record((struct RecObj *)(*slotB)->attached36C, 7, 0, (void (*)(void *, s32))0, 0);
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

        if (b->unk25C >= 0)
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
            reset_slot_50((struct SceneObj *)obj);
        {
            struct PairSub *a = obj->subA;

            if (a->posZ + a->posZB == a->savedZ3C + a->savedZB40
                && (a->posZB == 0 || a->link01 != -1)
                && (obj->subB->posZB == 0 || obj->subB->link01 != -1)
                && (*(u16 *)&a->dir24 & 0x7878)
                && ((a->vx242 != 0 && a->vy244 != 0) || (a->posX == a->savedX34 && a->posY == a->savedY38)))
            {
                struct PairSub *a2;
                s16 state;

                sound_stop_song(0xDB);
                a2 = obj->subA;
                state = a2->state4;
                if (state == 0x70)
                {
                    u32 inRange = 0;
                    s16 vx = a2->vx242;

                    if (vx == 0)
                    {
                        s32 dy = a2->posY - a2->savedY38;

                        if (a2->vy244 < 0)
                        {
                            if (dy > a2->vy244)
                                inRange = 1;
                        }
                        else if (dy < a2->vy244)
                            inRange = 1;
                    }
                    else if (a2->vy244 == 0)
                    {
                        s32 dx = a2->posX - a2->savedX34;

                        if (vx < 0)
                        {
                            if (dx > a2->vx242)
                                inRange = 1;
                        }
                        else if (dx < a2->vx242)
                            inRange = 1;
                    }

                    {
                    struct PairSub *a3 = obj->subA;

                    if (*(u8 *)&a3->dir24 & 0x78)
                    {
                        if (inRange)
                        {
                            if (a3->posX == a3->savedX34 && a3->posY == a3->savedY38)
                            {
                                if ((obj->entries[a3->slot33C.index]->state20E & 0x38) == 0x28)
                                {
                                    struct PairSub *b = obj->subB;

                                    a3->state4 = 0x72;
                                    b->state4 = 0x72;
                                }
                                else
                                    mode = 3;
                            }
                        }
                        else if ((a3->posX == a3->savedX34 && a3->vx242 != 0) || (a3->posY == a3->savedY38 && a3->vy244 != 0))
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
                            unlink_d54((struct ObjNode *)(*slotB)->attached36C);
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
                u16 mask = *obj->keysD0 & 0xF0;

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
                if (*obj->keysD0 & obj->subA->frames->half4)
                    mode = 1;
            }
        }
        if ((s16)obj->subB->state4 <= 0x70 && ((struct Bits26Mid *)&obj->subA->bits26)->mid2)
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
        obj->subA->vt338->step38.fn((u8 *)obj->subA + obj->subA->vt338->step38.offset, 1);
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

        if (b->unk25C == -1)
            b->state4 = 0x75;
        break;
    }

    case 0x76:
    {
        struct PairSub **slotB = &obj->subB;

        if ((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slotB)) == 0 && ((*slotB)->posZB == 0 || (*slotB)->link01 != -1))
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
        if (obj->subB->flags35A.raw & 2)
        {
            obj->subB->flags35A.bits.b1 = obj_tile_corners_check((struct TileObj *)obj->subB);
            obj->subB->flags20D.bit5 = obj->subB->flags35A.bits.b1;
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
            unlink_d54((struct ObjNode *)(*slotB)->attached36C);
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
                    struct PairFrames *fb = obj->subB->frames;

                    obj->subA->frames->byte0 = 0;
                    fb->byte0 = 0;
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
                ((struct Action246 *)&obj->state246)->action = 0;
                ((struct Bit0 *)&obj->flags208)->b0 = 1;
                obj->select20B &= 0x7F;
                ((struct HalfBit3 *)&obj->flags20A)->bit3 = 0;
                if (obj->select20B & 0x40)
                {
                    ((struct HalfBit6 *)&obj->select20B)->bit6 = 0;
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
