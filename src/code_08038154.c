#include "global.h"
#include "structs.h"
#include "struct/lo3_bits.h"
#include "struct/pair_sprite.h"
#include "struct/pair_vt_slot.h"
#include "struct/mid3_bits.h"
#include "field/map_loader.h"
#include "field/pair_state_77_7f.h"
#include "field/pair_state_80_8f.h"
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
#include "field/obj_motion.h"
#include "field/obj_move.h"

/* The routine table of a part: +0x68 is the per-frame routine and the offset of its argument. */
struct PairVtbl
{
    u8 filler0[0x38];
    s16 thisOff38;
    u16 pad3A;
    void (*fn3C)(void *self, s32 arg);
    u8 filler40[0x68 - 0x40];
    s16 thisOff68;
    u16 pad6A;
    void (*frame)(void *self);
};

/* One part (bro) of the pair. */
struct PairPart
{
    u8 filler0;
    s8 unk1;
    u8 byte2;
    u8 filler3;
    s16 state4;
    u8 filler6[0xC - 6];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 posZB;
    u8 filler1C[0x24 - 0x1C];
    u8 cell24;
    u8 bits25;
    u8 bits26;
    u8 filler27[0x54 - 0x27];
    u8 broIndex; /* which bro this part is (0 or 1) */
    u8 filler55[0x20D - 0x55];
    struct
    {
        u32 lo5 : 5;
        u32 b5 : 1;
        u32 b6 : 1;
        u32 b7 : 1;
    } __attribute__((packed)) flags20D;
    u8 filler20E[0x212 - 0x20E];
    u8 flags212;
    u8 filler213;
    u8 state214;
    u8 filler215[0x23B - 0x215];
    s8 field23B;
    u8 filler23C[0x23E - 0x23C];
    u16 speed23E;
    u8 filler240[0x242 - 0x240];
    u16 ofsX242;
    u16 ofsY244;
    u8 filler246[0x24C - 0x246];
    s32 baseZ24C;
    u8 filler250[0x25C - 0x250];
    s32 entry25C;
    u16 speed260;
    u8 filler262[0x294 - 0x262];
    struct PairSprite *sprite;
    u8 filler298[0x338 - 0x298];
    struct PairVtbl *vtbl;
    u8 filler33C[0x351 - 0x33C];
    u8 flags351;
    u8 filler352;
    u8 flags353;
    u8 filler354[0x358 - 0x354];
    u8 flags358;
    u8 filler359;
    union
    {
        u8 raw;
        struct
        {
            u32 b0 : 1;
            u32 b1 : 1;
            u32 rest : 6;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) flags35A;
    u8 filler35B[0x368 - 0x35B];
    u8 *frames;
    struct PairSprite *rec;
};

struct PairObj
{
    u8 filler0[0x28];
    void *entries[(0xD0 - 0x28) / 4];
    u16 *tileD0;
    u8 fillerD4[0xFA - 0xD4];
    u8 linkFA;
    u8 flagsFB;
    u8 fillerFC[0x100 - 0xFC];
    s16 move100;
    u8 filler102[0x10B - 0x102];
    u8 entryCount10B;
    u8 filler10C[0x12A - 0x10C];
    u8 phase12A;
    u8 filler12B[0x200 - 0x12B];
    struct PairPart *subA;
    struct PairPart *subB;
    u8 flags208;
    u8 flags209;
    u8 flags20A;
    u8 flags20B;
    u8 filler20C[0x246 - 0x20C];
    u8 state246;
    u8 filler247[0x26A - 0x247];
    u8 flags26A;
    u8 filler26B[0x26E - 0x26B];
    s16 timer26E;
    u16 counter270;
    u16 delay272;
    u8 filler274[0x304 - 0x274];
    void *layer304;
};

struct Lo4BitsP
{
    u8 lo4 : 4;
    u8 rest : 4;
} __attribute__((packed));

struct ModeBits
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};


/* Per tick of timer26E: A's sprite scale (half4 = entry << 4, half6 = (entry << 8) / divisor). */
struct RampEntry
{
    s8 scale4;
    s8 scale6;
} __attribute__((packed));
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

/* A key tick of timer26E and the record B loads at that tick. */
struct TimerEntry
{
    u16 tick;
    u16 rec;
};

extern u8 gNibbleDirTable[];
extern u16 gTileCodeOffsets[];
extern struct TimerEntry gRomTimerTable[];

u8 try_engage_pair(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);

extern struct RampEntry gRampTableGroupNonzero[];
extern struct RampEntry gRampTableGroupZero[];

/* Steps the state slots and the animation of A (which bit 0) and/or B (which 2 or 3). */
static inline void pair_shift_advance(struct PairObj *obj, u8 which)
{
    if (which & 1)
    {
        obj_shift_state_slots((struct Obj *)obj->subA);
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
    }
    if (which > 1)
    {
        obj_shift_state_slots((struct Obj *)obj->subB);
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

/* Starts the pair's state 0x77: both parts show frame 0x0D, both get the busy flags, B gets its
   aux sprite, A and B get the ids 0x1034 and 0x1040, the pair's state bits 2-4 become 6 and
   slot 0x87 is set. */
void sub_08038154(struct PairObj *obj)
{
    struct PairPart **pa;
    struct PairPart **pb;
    u8 *fa;
    u8 *fb;
    u16 zero;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    pb = &obj->subB;
    fb = (*pb)->frames;
    pa = &obj->subA;
    fa = (*pa)->frames;
    zero = 0;
    fa[0] = 0xD;
    fb[0] = 0xD;
    {
        struct PairPart *b = *pb;
        (*pa)->state4 = 0x77;
        b->state4 = 0x77;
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
    ((struct Bits8 *)&(*pb)->flags20D)->b6 = 0;
    ((struct Bits8 *)&(*pb)->flags35A)->b0 = 1;
    ((struct Bits8 *)&(*pb)->flags35A)->b1 = 1;
    obj_setup_aux_sprite((struct UnitObj *)(*pb), 2);

    ((struct Bits8 *)&obj->flags26A)->b6 = 0;
    obj->timer26E = zero;
    ((struct Bits8 *)&obj->flags208)->b0 = 0;
    ((struct Bits8 *)&obj->flags20B)->b7 = 1;
    ((struct Lo3Bits *)&(*pa)->state214)->lo3 = 4;
    obj_set_id((struct UnitObj *)(*pa), 0x1034);
    ((struct Lo3Bits *)&(*pb)->state214)->lo3 = 4;
    obj_set_id((struct UnitObj *)(*pb), 0x1040);
    ((struct Mid3Bits *)&obj->state246)->mid3 = 6;
    set_slot_value(0x87, -1);
}

/* Marks the link of a part in the pair's link bits (low nibble of linkFA) the first time the part
   stands on it: the layer-3 entries with that attribute are updated and slot 0x53 is set. */
static inline void pair_mark_link(struct PairObj *obj, struct PairPart *sub)
{
    s32 idx = obj_link_index((struct Obj *)sub);

    if (idx >= 0)
    {
        struct Lo4BitsP *bits = (struct Lo4BitsP *)&obj->linkFA;
        s32 mask;

        if (!(bits->lo4 & (mask = 1 << idx)))
        {
            u32 lo;

            layer3_entries_by_attr(obj->layer304, idx);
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
void pair_state_7a_7f(struct PairObj *obj)
{
    s32 settle;

    if (obj->phase12A > 1)
    {
        struct PairPart *a = obj->subA;

        if ((u16)(a->state4 - 0x7A) <= 1 && obj->subB->state4 > 0x79 && obj->subB->state4 <= 0x7B)
        {
            u16 ofsX = 0;
            u16 ofsY = 0;
            u8 dir;
            struct PairPart **slotA;
            struct PairPart **slotB;

            if (!(a->flags351 & 0x40) && obj->tileD0 != NULL)
            {
                u32 code = (*obj->tileD0 & 0xF0) >> 4;

                dir = gNibbleDirTable[code];
                if (dir != 0xFF)
                {
                    ofsX = gTileCodeOffsets[code * 2];
                    ofsY = gTileCodeOffsets[code * 2 + 1];
                }
            }
            slotA = &obj->subA;
            {
                struct PairPart *a1 = *slotA;
                slotB = &obj->subB;
                (*slotB)->ofsX242 = ofsX;
                a1->ofsX242 = ofsX;
            }
            {
                struct PairPart *a1 = *slotA;
                (*slotB)->ofsY244 = ofsY;
                a1->ofsY244 = ofsY;
            }
            if (ofsX != 0 || ofsY != 0)
            {
                {
                    struct PairPart *a1 = *slotA;
                    (*slotB)->state4 = 0x7B;
                    a1->state4 = 0x7B;
                }
                {
                    struct PairPart *a1 = *slotA;
                    (*slotB)->byte2 = dir;
                    a1->byte2 = dir;
                }
            }
            else
            {
                struct PairPart *a1 = *slotA;
                (*slotB)->state4 = 0x7A;
                a1->state4 = 0x7A;
            }
        }
        else if (obj->subA->state4 == 0x7D || obj->subB->state4 == 0x7D)
        {
            anchor_frame_update((struct FollowObj *)obj);
        }

        child_forward_obj_step_motion((struct Obj *)obj->subA, (struct CtObj **)obj->entries);
        child_forward_obj_step_motion((struct Obj *)obj->subB, (struct CtObj **)obj->entries);
        {
            u8 *fa = &obj->subA->flags353;

            if ((*fa & 0x80) || (obj->subB->flags353 & 0x80))
            {
                ((struct Bits8 *)&obj->subB->flags353)->b7 = 1;
                ((struct Bits8 *)fa)->b7 = 1;
            }
        }
        {
            u8 zero = 0;
            struct PairPart **slotA = &obj->subA;
            u8 engaged;

            engaged = try_engage_pair(obj, *slotA, (*slotA)->state4 == 0x7B, 1, zero);
            if (engaged == 0)
                try_engage_pair(obj, obj->subB, (*slotA)->state4 == 0x7B, 1, engaged);
        }
        {
            struct PairPart *b = obj->subB;
            struct PairPart *lead;
            struct PairPart *follow;
            s32 x;
            s32 y;

            if (b->state4 == 0x7C || b->state4 > 0x7D)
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
            pair_call_entry_routine(obj, (struct PairSub *)lead);
            obj_advance_motion((struct FieldObj *)lead);
            obj_advance_motion((struct FieldObj *)follow);
            {
                struct PairVtSlot *entry = (struct PairVtSlot *)&lead->vtbl->thisOff68;
                entry->fn((u8 *)lead + entry->offset);
            }
            follow->posX -= x - lead->posX;
            follow->posY -= y - lead->posY;
            x = follow->posX;
            y = follow->posY;
            pair_call_entry_routine(obj, (struct PairSub *)follow);
            {
                struct PairVtSlot *entry = (struct PairVtSlot *)&follow->vtbl->thisOff68;
                entry->fn((u8 *)follow + entry->offset);
            }
            if (follow->state4 == 0x7D && (follow->bits25 & 0x78))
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
        update_linked_pos((struct Obj *)obj->subA, (struct Obj **)obj->entries, 0, 0);
        update_linked_pos((struct Obj *)obj->subB, (struct Obj **)obj->entries, 0, 0);
        pair_mark_link(obj, obj->subA);
        pair_mark_link(obj, obj->subB);
    }

    /* A part in 0x7C whose entry is gone ends its move (0x7E); one in 0x7D that found an entry
       goes back to 0x7C and stops. */
    settle = 0;
    {
        struct PairPart **slotA = &obj->subA;
        struct PairPart *a = *slotA;

        switch (a->state4)
        {
        case 0x7C:
            if (a->entry25C == -1)
                a->state4 = 0x7E;
            else if (obj->subB->state4 == 0x7D)
                queue_sub_motion((struct SceneObj *)obj);
            break;
        case 0x7D:
            if (a->entry25C >= 0)
            {
                struct PairPart *a2;

                a->state4 = 0x7C;
                a2 = *slotA;
                a2->ofsY244 = settle;
                a2->ofsX242 = settle;
            }
            break;
        }
    }
    {
        struct PairPart **slotB = &obj->subB;
        struct PairPart *b = *slotB;

        switch (b->state4)
        {
        case 0x7C:
            if (b->entry25C == -1)
                b->state4 = 0x7E;
            else if (obj->subA->state4 == 0x7D)
                queue_sub_motion((struct SceneObj *)obj);
            break;
        case 0x7D:
            if (b->entry25C >= 0)
            {
                struct PairPart *b2;

                b->state4 = 0x7C;
                b2 = *slotB;
                b2->ofsY244 = 0;
                b2->ofsX242 = 0;
            }
            break;
        }
    }

    if (obj->subA->state4 == 0x7E && obj->subB->state4 == 0x7E)
    {
        settle = 2;
    }
    else if ((obj->subA->bits26 & 0xC) || (obj->subB->bits26 & 0xC))
    {
        settle = 2;
    }
    else if (obj->phase12A <= 2)
    {
        switch (obj->subB->state4)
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
                        obj_load_record((struct RecObj *)obj->subB->rec, entry->rec, 0, (void (*)(void *, s32))0, 0);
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
                u16 *tile = obj->tileD0;
                struct PairPart **slotB = &obj->subB;

                if (*tile & ((u16 *)(*slotB)->frames)[2])
                    break;
                if (obj->timer26E <= 0x3B)
                {
                    sound_stop_song(0x87);
                    settle = 2;
                    break;
                }
                sound_stop_song(0x156);
                {
                    struct PairPart *b = *slotB;
                    obj->subA->state4 = 0x78;
                    b->state4 = 0x78;
                }
                {
                    struct PairPart *b = *slotB;
                    b->vtbl->fn3C((u8 *)b + b->vtbl->thisOff38, 1);
                }
                ((struct ModeBits *)&(*slotB)->sprite->flags12)->mode = 1;
                set_slot_value(0xDA, -1);
            }
            break;
        case 0x78:
        {
            struct PairPart **slotB = &obj->subB;
            struct PairPart *b = *slotB;

            if (!(b->sprite->flags12 & 8))
                break;
            ((struct Lo3Bits *)&b->state214)->lo3 = 0;
            {
                struct PairPart *b2 = *slotB;
                obj->subA->state4 = 0x79;
                b2->state4 = 0x79;
            }
            obj_load_record((struct RecObj *)(*slotB)->rec, 5, 0, (void (*)(void *, s32))0, 0);
            ((struct ModeBits *)&(*slotB)->rec->flags12)->mode = 1;
            break;
        }
        case 0x79:
        {
            struct PairPart **slotB = &obj->subB;
            struct PairPart *b = *slotB;
            struct PairSprite *rec = b->rec;
            struct PairPart **slotA;
            void **entry;
            s32 i;

            if (rec->byte21 != 5)
                break;
            if (!(rec->flags12 & 8))
                break;
            slotA = &obj->subA;
            ((struct Bits8 *)&(*slotA)->flags351)->b6 = 0;
            ((struct Bits8 *)&b->flags351)->b6 = 0;
            {
                struct PairPart *a = *slotA;
                (*slotB)->state4 = 0x7A;
                a->state4 = 0x7A;
            }
            pair_turn_and_sample((struct SceneObj *)obj, 0);
            ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 1;
            ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 2;
            obj_load_record((struct RecObj *)(*slotB)->rec, 6, 0, (void (*)(void *, s32))0, 0);
            obj_set_id((struct UnitObj *)(*slotA), 0x1035);
            obj_set_id((struct UnitObj *)(*slotB), 0x104C);
            obj->timer26E = 0xF0;
            (*slotB)->flags35A.bits.b1 = obj_tile_corners_check((struct TileObj *)(*slotB));
            (*slotB)->flags20D.b5 = (*slotB)->flags35A.bits.b1;
            entry = &obj->entries[2];
            for (i = 0; i < obj->entryCount10B - 2; i++, entry++)
            {
                if (objects_overlap((struct BoxObj *)obj->subB, *entry))
                    break;
            }
            if (i == obj->entryCount10B - 2)
                ((struct Bits8 *)&obj->subB->flags35A)->b0 = 0;
            ((struct Bits8 *)&obj->flags20A)->b3 = 0;
            break;
        }
        case 0x7A:
        case 0x7B:
        {
            struct PairPart **slotA;
            struct PairPart **slotB;

            if (obj->phase12A <= 1)
                break;
            if (obj_test_mode((struct Obj *)obj, 4) || obj_test_mode((struct Obj *)obj, 0) || obj_test_mode((struct Obj *)obj, 1) || obj_test_mode((struct Obj *)obj, 2)
                || obj_test_mode((struct Obj *)obj, 3))
                reset_slot_50((struct SceneObj *)obj);

            {
                struct PairPart **slotA1 = &obj->subA;

                if ((*slotA1)->entry25C >= 0)
                {
                    (*slotA1)->state4 = 0x7C;
                }
                else if (obj->subB->entry25C >= 0)
                {
                    pair_turn_and_sample((struct SceneObj *)obj, 1);
                    (*slotA1)->state4 = 0x7D;
                    ((struct Bits8 *)&obj->flags208)->b5 = 1;
                }
            }
            if (obj->subB->entry25C >= 0)
            {
                obj->subB->state4 = 0x7C;
            }
            else
            {
                struct PairPart **slotA2 = &obj->subA;

                if ((*slotA2)->entry25C >= 0)
                {
                    struct PairPart **slotB1 = &obj->subB;

                    if (obj_tile_corners_check((struct TileObj *)(*slotB1)))
                    {
                        obj->subB->posX = obj->subA->posX;
                        obj->subB->posY = obj->subA->posY;
                        obj->subB->posZ = obj->subA->posZ;
                        obj->subB->posZB = obj->subA->posZB;
                    }
                    pair_turn_and_sample((struct SceneObj *)obj, 0);
                    (*slotB1)->state4 = 0x7D;
                    ((struct Bits8 *)&obj->flags208)->b5 = 1;
                }
            }

            slotB = &obj->subB;
            if ((*slotB)->posZB == 0)
                ((struct Bits8 *)&(*slotB)->flags20D)->b6 = 1;
            if ((*slotB)->flags35A.raw & 2)
            {
                (*slotB)->flags35A.bits.b1 = obj_tile_corners_check((struct TileObj *)(*slotB));
                (*slotB)->flags20D.b5 = (*slotB)->flags35A.bits.b1;
            }
            if ((*slotB)->flags35A.raw & 1)
            {
                void **entry = &obj->entries[2];
                s32 i;

                for (i = 0; i < obj->entryCount10B - 2; i++, entry++)
                {
                    if (objects_overlap((struct BoxObj *)obj->subB, *entry))
                        break;
                }
                if (i == obj->entryCount10B - 2)
                    ((struct Bits8 *)&obj->subB->flags35A)->b0 = 0;
            }

            slotA = &obj->subA;
            if ((*slotA)->state4 > 0x7B || obj->subB->state4 > 0x7B)
            {
                slotB = &obj->subB;
                obj_set_id((struct UnitObj *)(*slotB), 0x1002);
                obj_set_id((struct UnitObj *)(*slotA), 0x1001);
                ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 2;
                ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 2;
                unlink_d54((struct ObjNode *)(*slotB)->rec);
                ((struct Bits8 *)&(*slotB)->flags20D)->b6 = 1;
                {
                    struct PairPart *a = *slotA;
                    struct PairPart *b = *slotB;
                    b->ofsY244 = 0;
                    b->ofsX242 = 0;
                    a->ofsY244 = 0;
                    a->ofsX242 = 0;
                }
                sound_stop_song(0xDA);
                break;
            }
            if (!(obj->flags26A & 0x40))
                obj->timer26E--;
            if (!(obj->flags20A & 2) && obj->timer26E > 0)
                break;
            settle = 2;
            break;
        }
        case 0x7F:
        {
            struct PairPart **slotB = &obj->subB;

            if (!((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slotB)) || ((*slotB)->posZB != 0 && (*slotB)->unk1 == -1))
                && obj_flags_2b5_07_set((struct FieldObj *)(*slotB))))
            {
                struct PairPart **slotB2 = &obj->subB;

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
                update_linked_pos((struct Obj *)(*slotB), (struct Obj **)obj->entries, 0, 0);
            }
            break;
        }
        }
    }

    if (settle != 0)
    {
        struct PairPart **slotB = &obj->subB;
        struct PairPart *b0 = *slotB;
        struct PairPart **slotA = &obj->subA;
        struct PairPart *a0 = *slotA;
        u16 *move = (u16 *)&obj->move100;
        u8 zero8;
        u16 zero16;

        a0->speed23E = *move;
        b0->speed23E = *move;
        a0->speed260 = *move;
        b0->speed260 = *move;
        zero8 = 0;
        zero16 = 0;
        (*slotB)->byte2 = (*slotB)->cell24 << 5;
        (*slotA)->byte2 = (*slotA)->cell24 << 5;
        ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 3;
        ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 3;
        obj_set_id((struct UnitObj *)(*slotB), 0x1002);
        obj_set_id((struct UnitObj *)(*slotA), 0x1001);
        unlink_d54((struct ObjNode *)(*slotB)->rec);
        sound_stop_song(0x156);
        sound_stop_song(0xDA);
        if (settle == 1)
        {
            ((struct Bits8 *)&(*slotB)->flags20D)->b6 = 0;
            {
                struct PairPart *a = *slotA;
                (*slotB)->ofsX242 = zero16;
                a->ofsX242 = zero16;
            }
            {
                struct PairPart *a = *slotA;
                (*slotB)->ofsY244 = zero16;
                a->ofsY244 = zero16;
            }
            {
                struct PairPart *b = *slotB;
                struct PairPart *a = *slotA;
                contacts_obj_start_move((struct MoveObj *)b, 1, 0, a->posX / 0x100, a->posY / 0x100, (a->posZ + a->posZB) / 0x100, *move);
            }
            {
                struct PairPart *b = *slotB;
                (*slotA)->state4 = 0x7F;
                b->state4 = 0x7F;
            }
        }
        else
        {
            u8 *fb = (*slotB)->frames;
            u8 *fa = (*slotA)->frames;

            fa[0] = zero8;
            fb[0] = zero8;
            {
                struct PairPart *b = *slotB;
                (*slotA)->state4 = zero16;
                b->state4 = zero16;
            }
            {
                struct PairPart *b = *slotB;
                ((struct Bits8 *)&(*slotA)->flags351)->b6 = 0;
                ((struct Bits8 *)&b->flags351)->b6 = 0;
            }
            {
                struct PairPart *b = *slotB;
                ((struct Bits8 *)&(*slotA)->flags358)->b3 = 0;
                ((struct Bits8 *)&b->flags358)->b3 = 0;
            }
            ((struct Bits8 *)&(*slotB)->flags20D)->b5 = 0;
            ((struct Bits8 *)&(*slotB)->flags20D)->b6 = 1;
            ((struct Bits8 *)&(*slotB)->flags35A)->b0 = 0;
            ((struct Bits8 *)&(*slotB)->flags35A)->b1 = 0;
            ((struct Mid3Bits *)&obj->state246)->mid3 = 0;
            ((struct Bits8 *)&obj->flags20B)->b7 = 0;
            ((struct Bits8 *)&obj->flags208)->b0 = 1;
            ((struct Bits8 *)&obj->flags20A)->b3 = 0;
            pair_turn_and_sample((struct SceneObj *)obj, 0);
        }
    }
}

/* Starts the pair's state 0x88 (bro 0 in front) or 0x80: both parts show frame 0x0F or 0x0E and
   get the busy flags, B gets its id (0x1025 or 0x103F) and jumps onto A, slot 0x3C is set and
   delay272 starts at 30. */
void sub_0803908C(struct PairObj *obj)
{
    struct PairPart **slotA;
    struct PairPart **slotB;
    struct PairPart **pa;
    struct PairPart **pb;
    struct PairPart *a;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);

    slotA = &obj->subA;
    a = *slotA;
    if (a->broIndex == 0)
    {
        u8 *fb;
        struct PairPart *b;

        slotB = &obj->subB;
        fb = (*slotB)->frames;
        a->frames[0] = 0xF;
        fb[0] = 0xF;
        b = *slotB;
        (*slotA)->state4 = 0x88;
        b->state4 = 0x88;
    }
    else
    {
        u8 *fb;
        struct PairPart *b;

        slotB = &obj->subB;
        fb = (*slotB)->frames;
        a->frames[0] = 0xE;
        fb[0] = 0xE;
        b = *slotB;
        (*slotA)->state4 = 0x80;
        b->state4 = 0x80;
    }
    pb = &obj->subB;
    {
        struct PairPart *b = *pb;
        pa = &obj->subA;
        ((struct Bits8 *)&(*pa)->flags351)->b6 = 1;
        ((struct Bits8 *)&b->flags351)->b6 = 1;
    }
    {
        struct PairPart *b = *pb;
        ((struct Bits8 *)&(*pa)->flags358)->b3 = 1;
        ((struct Bits8 *)&b->flags358)->b3 = 1;
    }
    ((struct Bits8 *)&(*pb)->flags212)->b6 = 1;
    ((struct Bits8 *)&(*pb)->flags20D)->b5 = 1;
    ((struct Bits8 *)&(*pb)->flags35A)->b1 = 1;
    ((struct Bits8 *)&obj->flags208)->b0 = 0;
    ((struct Bits8 *)&obj->flags20B)->b7 = 1;
    ((struct Lo3Bits *)&(*pb)->state214)->lo3 = 4;
    obj_set_id((struct UnitObj *)(*pb), (*pb)->broIndex == 0 ? 0x1025 : 0x103F);
    motion_obj_set_move_target((struct FieldObj *)(*pb), ((*pa)->posZ + (*pa)->posZB - ((*pb)->posZ + (*pb)->posZB)) / 0x100 + 0x10,
        0xEE >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    ((struct ModeBits *)&(*pb)->sprite->flags12)->mode = 1;
    obj->timer26E = 0;
    obj->delay272 = 0x1E;
    set_slot_value(0x3C, -1);
}

/* One frame of B's states 0x80-0x8F (0x80-0x87 and 0x88-0x8F run the same steps): in the first
   four states A's sprite is scaled from a ramp table while timer26E counts up to 48. Then B lifts
   onto A, waits, rises, settles on A and both bros get their ids; A jumps off and B follows
   until the pair stops. delay272 counts down and sets slot 0xD6 when it runs out. */
void pair_b_state_80_8f(struct PairObj *obj)
{
    u16 state = obj->subB->state4;

    if ((u16)(state - 0x80) <= 3 || (u16)(state - 0x88) <= 3)
    {
        struct PairPart **slotA = &obj->subA;
        struct PairPart *a = *slotA;
        u8 group = a->broIndex;
        struct RampEntry *table;
        s32 divisor;
        struct PairSprite *spr;
        s32 t;
        s32 rampEnd = 0x30;

        table = gRampTableGroupNonzero;
        if (group == 0)
            table = gRampTableGroupZero;
        divisor = 0x24;
        if (group == 0)
            divisor = 0x20;
        a->sprite->half4 = table[obj->timer26E].scale4 << 4;
        spr = (*slotA)->sprite;
        spr->half6 = (table[obj->timer26E].scale6 << 8) / divisor;
        a = *slotA;
        a->field23B = (s16)a->sprite->half6 > 0xFF ? 0 : -1;
        t = obj->timer26E;
        if (t < rampEnd)
            obj->timer26E++;
    }

    switch (obj->subB->state4)
    {
    case 0x80:
    case 0x88:
    {
        struct PairPart **slotB = &obj->subB;

        motion_obj_step_motion((struct FieldObj *)(*slotB));
        if (!(obj->flags209 & 0x40))
        {
            struct PairPart *b = *slotB;
            s32 z = b->posZ;
            s32 topA;

            if (z + b->posZB < (topA = obj->subA->posZ + obj->subA->posZB))
                b->posZB = topA - z;
        }
        {
            struct PairPart **slot = &obj->subB;

            if (!((*slot)->sprite->flags12 & 8))
                break;
            obj->subA->state4++;
            (*slot)->state4++;
            obj->counter270 = 0x10;
            ((struct Lo3Bits *)&(*slot)->state214)->lo3 = 0;
            ((struct ModeBits *)&(*slot)->sprite->flags12)->mode = 1;
        }
        break;
    }
    case 0x81:
    case 0x89:
        if (--obj->counter270 == 0)
        {
            struct PairPart **slotB;

            obj->subA->state4++;
            slotB = &obj->subB;
            (*slotB)->state4++;
            ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 0;
        }
        break;
    case 0x82:
    case 0x8A:
    {
        struct PairPart **slotB = &obj->subB;

        (*slotB)->posZB += 0x400;
        if ((s16)(obj->counter270 += 0x400) > 0x11FF)
        {
            obj->subA->state4++;
            (*slotB)->state4++;
            ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 1;
            (*slotB)->sprite->prio20 = 0xF0;
        }
        break;
    }
    case 0x83:
    case 0x8B:
    {
        struct PairPart **slotB = &obj->subB;
        struct PairPart *b = *slotB;
        u8 *st = &b->state214;
        struct PairPart **slotA;
        struct PairPart **slotB2;

        if ((*st & 7) == 0)
        {
            motion_obj_step_motion((struct FieldObj *)b);
            if (!(obj->flags209 & 0x40))
            {
                s32 z = obj->subB->posZ;
                s32 topA;

                if (z + obj->subB->posZB < (topA = obj->subA->posZ + obj->subA->posZB))
                {
                    obj->subB->posZB = topA - z;
                    obj->subB->entry25C = -1;
                }
            }
        }
        else if (b->sprite->unk23 == 0)
        {
            ((struct Lo3Bits *)st)->lo3 = 0;
            obj_set_id((struct UnitObj *)(*slotB), (*slotB)->broIndex == 0 ? 0x1001 : 0x1002);
            ((struct Bits8 *)&(*slotB)->flags212)->b6 = 0;
            obj_init_motion((struct FieldObj *)(*slotB), 0, -1, -1);
            (*slotB)->baseZ24C = obj->subA->posZ;
        }

        if (obj->timer26E != 0x30)
            break;
        slotB2 = &obj->subB;
        if ((*slotB2)->entry25C != -1)
            break;
        slotA = &obj->subA;
        (*slotA)->state4++;
        (*slotB2)->state4++;
        ((struct Bits8 *)&(*slotB2)->flags212)->b6 = 0;
        ((struct Bits8 *)&obj->flags208)->b0 = 1;
        (*slotA)->sprite->half4 = 0x100;
        (*slotA)->sprite->half6 = 0x100;
        (*slotA)->field23B = 0;
        ((struct Lo3Bits *)&(*slotB2)->state214)->lo3 = 3;
        ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 3;
        {
            struct PairPart *mover = *slotB2;

            if (mover->broIndex == 0)
            {
                obj_set_id((struct UnitObj *)mover, 0x1001);
                obj_set_id((struct UnitObj *)(*slotA), 0x1002);
            }
            else
            {
                obj_set_id((struct UnitObj *)mover, 0x1002);
                obj_set_id((struct UnitObj *)(*slotA), 0x1001);
            }
        }
        obj->timer26E = 8;
        break;
    }
    case 0x84:
    case 0x8C:
        if (--obj->timer26E == 0)
        {
            struct PairPart **slotA = &obj->subA;

            (*slotA)->state4++;
            obj->subB->state4++;
            ((struct Lo3BitsP *)&(*slotA)->cell24)->lo3 += 4;
            obj_init_motion((struct FieldObj *)(*slotA), 0x27A, 0x75, -1);
            ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 1;
        }
        break;
    case 0x85:
    case 0x8D:
    {
        struct PairPart **slotA = &obj->subA;
        struct PairPart *a;
        s32 entry;

        motion_obj_step_motion((struct FieldObj *)(*slotA));
        obj_advance_motion((struct FieldObj *)(*slotA));
        update_linked_pos((struct Obj *)(*slotA), (struct Obj **)obj->entries, 0, 0);
        a = *slotA;
        if ((entry = a->entry25C) != -1)
            break;
        a->state4++;
        obj->subB->state4++;
        {
            struct PairPart *a2 = *slotA;
            obj_set_id((struct UnitObj *)a2, a2->broIndex == 0 ? 0x1066 : 0x1084);
        }
        obj->timer26E = 0x3C;
        set_slot_value((*slotA)->broIndex == 0 ? 0xF0 : 0xFE, entry);
        break;
    }
    case 0x86:
    case 0x8E:
        if (--obj->timer26E == 0)
        {
            struct PairPart **slotB = &obj->subB;
            struct PairPart **slotA;
            struct PairPart **slot;
            struct PairPart *b;

            {
                struct PairPart *b2 = *slotB;
                slotA = &obj->subA;
                ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 3;
                ((struct Lo3Bits *)&b2->state214)->lo3 = 3;
            }
            b = *slotB;
            if (b->broIndex == 0)
            {
                obj_set_id((struct UnitObj *)b, 0x1001);
                obj_set_id((struct UnitObj *)(*slotA), 0x1002);
            }
            else
            {
                obj_set_id((struct UnitObj *)b, 0x1002);
                obj_set_id((struct UnitObj *)(*slotA), 0x1001);
            }
            slot = &obj->subB;
            ((struct Bits8 *)&(*slot)->flags20D)->b6 = 0;
            if (!(obj->flags209 & 0x40))
            {
                struct PairPart *a;
                struct PairPart *mover = *slot;

                a = obj->subA;
                contacts_obj_start_move((struct MoveObj *)mover, 1, 0, a->posX / 0x100, a->posY / 0x100, a->posZ / 0x100,
                    mover->speed23E);
            }
            obj->subA->state4++;
            obj->subB->state4++;
        }
        break;
    case 0x87:
    case 0x8F:
    {
        struct PairPart **slotB = &obj->subB;

        if (!((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slotB)) || ((*slotB)->posZB != 0 && (*slotB)->unk1 == -1))
            && obj_flags_2b5_07_set((struct FieldObj *)(*slotB))))
        {
            struct PairPart **slotB2 = &obj->subB;
            struct PairPart **slotA;
            u8 *fa;
            u8 *fb;
            u16 zero;

            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB2)) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_finish_move_step((struct FieldObj *)(*slotB2));
            fb = (*slotB2)->frames;
            slotA = &obj->subA;
            fa = (*slotA)->frames;
            zero = 0;
            fa[0] = zero;
            fb[0] = zero;
            {
                struct PairPart *b = *slotB2;
                (*slotA)->state4 = zero;
                b->state4 = zero;
            }
            {
                struct PairPart *b = *slotB2;
                ((struct Bits8 *)&(*slotA)->flags358)->b3 = 0;
                ((struct Bits8 *)&b->flags358)->b3 = 0;
            }
            {
                struct PairPart *b = *slotB2;
                ((struct Bits8 *)&(*slotA)->flags351)->b6 = 0;
                ((struct Bits8 *)&b->flags351)->b6 = 0;
            }
            ((struct Bits8 *)&(*slotB2)->flags20D)->b5 = 0;
            ((struct Bits8 *)&(*slotB2)->flags20D)->b6 = 1;
            ((struct Bits8 *)&(*slotB2)->flags35A)->b1 = 0;
            ((struct Bits8 *)&obj->flags20B)->b7 = 0;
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

    if (--obj->delay272 == 0)
        set_slot_value(0xD6, -1);
}
