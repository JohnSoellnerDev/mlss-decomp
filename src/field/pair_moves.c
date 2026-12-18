/* Pair move starts for states 0x3B to 0x51, the pair jump step and the B-part climb states. */

#include "global.h"
#include "struct/bit1_bits.h"
#include "struct/bit6_bits.h"
#include "struct/bit4_bits.h"
#include "struct/bit2_bits.h"
#include "struct/hit_entry.h"
#include "struct/pair_sub.h"
#include "struct/pair_obj.h"
#include "struct/pair_spr.h"
#include "struct/lo3_bits.h"
#include "struct/vt_slot.h"
#include "struct/pair_sprite.h"
#include "struct/pair_frames.h"
#include "struct/bits1.h"
#include "struct/pair_vtbl.h"
#include "structs.h"
#include "field/map_loader.h"
#include "hero/hero_follow.h"
#include "scene/scene_sprites.h"
#include "text/text_window.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "stack_arg.h"
#include "field/pair_moves.h"
#include "field/pair_state_4d_64.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "field/obj_collision.h"
#include "field/obj_settle_on_tiles.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "field/obj_move.h"

struct ModeBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};
u16 drop_roll(u32 item, u32 kind, u32 group);
void obj_draw_desc_entries(void *obj, s32 x, s32 y, s32 z, s32 w, u32 amount, ByteArg flag, ByteArg one);
extern u8 *gUnk_03000FC0;

/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct PairObj *obj, u32 which)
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

/* (pair_sub_state_3e) The sub object jumps into state 0x3E. If it is right under an unhit block,
   the block is marked hit, its drop is rolled for this brother and shown, and its save flag is set. */
void pair_sub_jump_state_3e(struct PairObj *obj, struct PairSub *sub)
{
    u32 blockIndex;
    struct HitEntry *block;
    u32 drop;
    u16 dropItem;
    u8 dropGiven;
    u32 dropCount;
    u32 indexHi;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    ((struct Bit4Bits *)&sub->flags35B)->bit4 = 0;
    ((struct Bit1Bits *)&sub->flags210)->bit1 = 1;
    ((struct Bit2Bits *)&sub->flags210)->bit2 = 1;
    sub->state4 = 0x3E;
    ((struct Bit6Bits *)&sub->flags351)->bit6 = 1;
    if (obj->flags208 & 0x10)
    {
        if (sub->mode352 & 0x80)
            pair_shift_advance(obj, 2);
        ((struct Bit6Bits *)&sub->partner->flags351)->bit6 = 1;
    }
    ((struct Bit6Bits *)&sub->mode352)->bit6 = 0;
    ((struct StateLo3 *)&sub->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)sub, 0x1044);
    ((struct ModeBits *)&sub->sprite->flags12)->mode = 1;
    sub->sprite->value20 = (obj->flagsFB >> 3) << (((u32)obj->flags20A << 30) >> 31);
    ((struct Bit7Bits *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x38, -1);
    if (obj->flags20A & 2)
        return;

    /* -1: no block; bit 7 set: near a block but not right under it */
    blockIndex = obj_find_hit_entry((struct Obj *)obj, (struct Desc *)sub);
    if (blockIndex != -1 && !(blockIndex & 0x80))
    {
        block = &obj->hits[blockIndex];
        ((struct Bit1Bits *)&block->flags)->bit1 = 1;
        indexHi = block->data[7] << 8;
        drop = drop_roll(block->data[6] | indexHi, block->data[0], sub->byte54);
        dropItem = drop & 0xF;
        dropGiven = (drop >> 4) & 1;
        dropCount = (drop >> 5) & 0x7F;
        obj_draw_desc_entries(obj, (block->tileX << 12) + 0x800, (block->tileY << 12) - 0x800,
            block->tileZ << 11, 0xC00, dropItem, dropGiven, (u8)1);
        obj_build_message((struct Obj *)obj, 1, dropItem, dropCount, sub->sprite->half2 <= 0x3F);
        if (dropGiven)
        {
            set_flag(gUnk_03000FC0 + 0x38C, 0, (u16)(block->half4 + 0x1360), 1);
            if (!(block->flags & 1))
            {
                u32 *tile = (u32 *)tile_ptr_at(obj->world304, block->tileX, block->tileY);
                layer3_entries_by_group(obj->world304, (*tile << 1) >> 30);
            }
        }
    }
    if (sub->entryIndex33E != -1)
    {
        struct PairSub *linked = obj->entries[sub->entryIndex33E];
        if ((linked->state20E & 0x38) == 0x18)
        {
            obj_reset_movement((struct Obj *)linked);
            attach_sprite_setup((struct UnitObj *)sub);
        }
        else
            motion_obj_set_move_target((struct FieldObj *)linked, 0x30, -1, obj->move100);
    }
}

struct ByteBit6
{
    u8 lo : 6;
    u8 bit6 : 1;
    u8 hi : 1;
};

struct HalfBit7
{
    u16 lo : 7;
    u16 bit7 : 1;
    u16 hi : 8;
};

struct BitsLo6
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct BitsB4
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct BitsMid246
{
    u8 lo2 : 2;
    u8 mid : 3;
    u8 hi : 3;
};

struct Bits3
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 rest : 5;
};

/* PairSub.dir24 and the byte after it read as a halfword: a two-bit field at bit 7 */
struct Input24Half
{
    u32 lo : 7;
    u32 b7 : 2;
    u32 hi : 7;
} __attribute__((packed, aligned(2)));


enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* PairObj.flagsFB bit 2: half gravity, slower jumps */
#define PAIR_SLOW_JUMP 4
/* the gravity of a pair jump, halved by PAIR_SLOW_JUMP */
#define PAIR_JUMP_GRAVITY 0xEE

/*
 * A and B start state 0x40 (B jumps onto A): the pair keeps B's pixel spot, and B jumps
 * 20 pixels plus the height A stands above it, landing on A's spot in MOVE_BY_FRAMES
 * (12 frames, 18 when slow).
 */
void pair_b_jump_onto_a_40(struct PairObj *obj)
{
    u32 bit3 = 8;
    struct PairSub **slotA;
    struct PairSub **slotB;
    struct PairSub *subA;
    struct PairSub *subB;
    struct PairSub *subA2;
    struct PairSub *subB2;
    struct PairSub *subA3;
    struct PairSub *subB3;
    struct PairSub *jumper;
    s32 jumpHeight;
    u32 gravity;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    slotB = &obj->subB;
    obj->pixX = (*slotB)->posX / 0x100;
    obj->pixY = (*slotB)->posY / 0x100;
    subB = *slotB;
    slotA = &obj->subA;
    subA = *slotA;
    subA->state4 = 0x40;
    subB->state4 = 0x40;
    subB2 = *slotB;
    subA2 = *slotA;
    ((struct HalfBit6 *)&subA2->flags351)->bit6 = 1;
    ((struct HalfBit6 *)&subB2->flags351)->bit6 = 1;
    subB3 = *slotB;
    subA3 = *slotA;
    subA3->flags358 |= bit3;
    ((struct HalfBit3 *)&subB3->flags358)->bit3 = 1;
    jumper = *slotB;
    jumpHeight = ((*slotA)->posZ - jumper->posZ) / 0x100 + 20;
    gravity = PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31);
    motion_obj_set_move_target((struct FieldObj *)jumper, jumpHeight, gravity, obj->move100);
    contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_FRAMES, 0, (*slotA)->posX / 0x100, (*slotA)->posY / 0x100, 0,
        (obj->flagsFB & PAIR_SLOW_JUMP) ? 18 : 12);
    ((struct HalfBit7 *)&((u8 *)obj)[0x20B])->bit7 = 1;
    set_slot_value(0x2B, -1);
}

extern u16 gTableKindHalf[];

/* Pair jump: the two parts of a pair (subA and subB) share their state4 and step through one jump
   together. 0x3B waits for the sprite to reach its mark and loads the jump record; 0x3C starts the
   move; 0x3D waits for the landing and clears the flags of both parts; 0x40 to 0x45 run the jump
   with the player's input (the 0x41 case starts the move, 0x42 to 0x45 finish it and reset the
   state). The pair's timer ends the jump when it runs out. */
void pair_state_step(struct PairObj *obj)
{
    switch ((s16)obj->subA->state4)
    {
    case 0x3B:
    {
        struct PairSub **slot;
        struct PairSub **slotB;
        struct PairSub *subA;
        struct PairSub *subB;
        struct PairSprite *sprite;

        slot = &obj->subB;
        motion_obj_step_motion((struct FieldObj *)(*slot));
        if (!(((u8 *)obj)[0x209] & 0x40))
        {
            struct PairSub *jumper = *slot;

            if (jumper->posZ + jumper->posZB < obj->subA->posZ + obj->subA->posZB)
                jumper->posZB = obj->subA->posZ + obj->subA->posZB - jumper->posZ;
        }
        slotB = &obj->subB;
        sprite = (struct PairSprite *)(*slotB)->sprite;
        if (sprite->unk2A == obj->flagsFB >> 3)
        {
            if (sprite->unk23 == 3)
            {
                struct PairSub **slotA = &obj->subA;

                ((struct Lo3Bits *)&(*slotA)->stateBits214)->lo3 = 4;
                obj_set_id((struct UnitObj *)(*slotA), 0x1042);
            }
            if (((struct PairSprite *)(*slotB)->sprite)->unk23 == 6)
            {
                struct PairSub **slotA = &obj->subA;

                ((struct Lo3Bits *)&(*slotA)->stateBits214)->lo3 = 3;
                obj_set_id((struct UnitObj *)(*slotA), 0x1043);
                ((struct ByteBit6 *)&(*slotA)->mode352)->bit6 = 1;
            }
            ((struct PairSprite *)obj->subA->sprite)->half6 = gTableKindHalf[((struct PairSprite *)(*slotB)->sprite)->unk23];
        }
        slot = &obj->subB;
        if (!(((struct PairSprite *)(*slot)->sprite)->flags12 & 8))
            break;
        obj->field26E = 20;
        obj_load_record((struct RecObj *)(struct PairSprite *)(*slot)->sprite, ((struct PairSprite *)(*slot)->sprite)->byte21 + 5, 0, (void (*)(void *, s32))0, 0);
        subB = *slot;
        subA = obj->subA;
        subA->state4 = 0x3C;
        subB->state4 = 0x3C;
        break;
    }
    case 0x3C:
    {
        struct PairSub **slotA;
        struct PairSub **slotB;
        struct PairSub *subA;
        struct PairSub *subB;
        struct PairSub *subA2;
        struct PairSub *subB2;
        s32 move;

        if (--obj->field26E != 0)
            break;
        slotB = &obj->subB;
        ((struct Lo3Bits *)&(*slotB)->stateBits214)->lo3 = 3;
        obj_set_id((struct UnitObj *)(*slotB), 0x1001);
        subB = *slotB;
        slotA = &obj->subA;
        subA = *slotA;
        move = obj->move100 >> (((u32)obj->flagsFB << 29) >> 31);
        subA->move23E = move;
        subB->move23E = move;
        subA->move260 = move;
        subB->move260 = move;
        ((struct ByteBit6 *)&(*slotB)->flags212)->bit6 = 0;
        ((struct PairSprite *)(*slotA)->sprite)->half6 = 0x100;
        ((struct ByteBit6 *)&(*slotB)->flags20D)->bit6 = 0;
        if (!(((u8 *)obj)[0x209] & 0x40))
            contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_SPEED, 0, (*slotA)->posX / 0x100, (*slotA)->posY / 0x100,
                (*slotA)->posZ / 0x100, (u16)obj->move100);
        subB2 = obj->subB;
        subA2 = obj->subA;
        subA2->state4 = 0x3D;
        subB2->state4 = 0x3D;
        break;
    }
    case 0x3D:
    {
        struct PairSub **slot;

        slot = &obj->subB;
        if ((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slot)) == 0 && (*slot)->posZB == 0) || obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
        {
            struct PairSub **slotA;
            struct PairSub **slotB;
            struct PairSub *subA;
            struct PairSub *subB;
            struct PairSub *subA2;
            struct PairSub *subB2;
            struct PairSub *subA3;
            struct PairSub *subB3;
            struct PairSub *subA4;
            struct PairSub *subB4;
            s32 move;

            slotB = &obj->subB;
            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB)) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_finish_move_step((struct FieldObj *)(*slotB));
            subB = *slotB;
            slotA = &obj->subA;
            subA = *slotA;
            subA->state4 = 0;
            subB->state4 = 0;
            subB2 = *slotB;
            subA2 = *slotA;
            ((struct HalfBit3 *)&subA2->flags358)->bit3 = 0;
            ((struct HalfBit3 *)&subB2->flags358)->bit3 = 0;
            subB3 = *slotB;
            subA3 = *slotA;
            ((struct HalfBit6 *)&subA3->flags351)->bit6 = 0;
            ((struct HalfBit6 *)&subB3->flags351)->bit6 = 0;
            ((struct BitsLo5 *)&(*slotB)->flags20D)->bit5 = 0;
            ((struct BitsLo5 *)&(*slotB)->flags20D)->bit6 = 1;
            ((struct Bits1 *)&(*slotB)->flags35A)->b1 = 0;
            ((struct HalfBit3 *)&((u8 *)obj)[0x20A])->bit3 = 0;
            ((u8 *)obj)[0x20B] &= 0x7F;
            subB4 = *slotB;
            subA4 = *slotA;
            move = 0x100 >> (((u32)obj->flagsFB << 29) >> 31);
            subA4->move23E = move;
            subB4->move23E = move;
            subA4->move260 = move;
            subB4->move260 = move;
            pair_turn_and_sample((struct SceneObj *)obj, 0);
            if (((u8 *)obj)[0x20A] & 2)
                pair_sub_jump_state_3e(obj, (struct PairSub *)(*slotA));
        }
        else
        {
            advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)obj->entries);
            obj_advance_motion((struct FieldObj *)(*slot));
            update_linked_pos((struct Obj *)(*slot), (struct Obj **)obj->entries, 0, 0);
        }
        break;
    }
    case 0x40:
    case 0x41:
    case 0x42:
    case 0x43:
    case 0x44:
    case 0x45:
    {
        struct PairSub *ledger;
        struct PairSub **slot;
        struct PairSub *sub;
        struct VtSlot *entry;

        ledger = obj->subA;
        if (ledger->flags35B & 0x10)
        {
            obj_scan_contacts((struct TileObj *)ledger, (struct TileObj **)((u8 *)obj + 0x30), obj->entryCount - 2);
            if (obj_probe_ledge((struct LedgeObj *)ledger) != 0)
            {
                struct PairFrames *frames = (struct PairFrames *)ledger->frames;

                if (frames->byte0 != 7)
                    ((struct Lo7Bits *)&frames->byte16)->lo7 |= 1;
            }
        }
        slot = &obj->subB;
        motion_obj_step_motion((struct FieldObj *)(*slot));
        advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)obj->entries);
        if (((u8 *)obj)[0x20A] & 2)
        {
            motion_obj_step_motion((struct FieldObj *)(*slot));
            advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)obj->entries);
        }
        pair_call_entry_routine(obj, (struct PairSub *)(*slot));
        obj_advance_motion((struct FieldObj *)(*slot));
        sub = *slot;
        entry = &((struct PairVtbl *)sub->routines)->step68;
        entry->fn((u8 *)sub + entry->offset);
        update_linked_pos((struct Obj *)(*slot), (struct Obj **)obj->entries, 0, 0);
        switch ((s16)(*slot)->state4)
        {
        case 0x40:
        {
            struct PairSub **slotB;
            struct PairSub *subB;

            slotB = &obj->subB;
            subB = *slotB;
            if (subB->moveLeft258 < 0)
            {
                obj->subA->state4 = 0x41;
                subB->state4 = 0x41;
            }
            subB = *slotB;
            if ((((struct Input24Half *)&subB->dir24)->b7 & 1) || (((struct Input24Bits *)&subB->dir24)->b15 & 1))
            {
                obj->subA->state4 = 0x43;
                subB->state4 = 0x43;
                obj_finish_move_step((struct FieldObj *)(*slotB));
            }
            else if (*(u16 *)&subB->dir24 & 0x7878)
            {
                obj->subA->state4 = 0x42;
                subB->state4 = 0x42;
                obj_finish_move_step((struct FieldObj *)(*slotB));
            }
            break;
        }
        case 0x41:
        {
            struct PairSub **slotB;
            struct PairSub **slotA;
            struct PairSub **slotB2;
            struct PairSub *subA;
            struct PairSub *subB;
            u8 stuck;

            slotB = &obj->subB;
            stuck = obj_flags_2b5_07_set((struct FieldObj *)(*slotB));
            if (stuck != 0)
                break;
            motion_obj_set_move_target((struct FieldObj *)(*slotB), 0x14, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
            contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_FRAMES, 0, (s16)(u16)obj->pixX, (s16)(u16)obj->pixY, 0,
                (obj->flagsFB & PAIR_SLOW_JUMP) ? 18 : 12);
            slotA = &obj->subA;
            (*slotA)->field23B = 0;
            slotB2 = &obj->subB;
            ((struct Move20CBits *)&(*slotB2)->flags20C)->kind = 1;
            ((struct Lo3Bits *)&(*slotB2)->stateBits214)->lo3 = 2;
            subB = *slotB2;
            subA = *slotA;
            subA->state4 = 0x44;
            subB->state4 = 0x44;
            break;
        }
        case 0x42:
        case 0x44:
        {
            struct PairSub *subB = obj->subB;

            if (subB->moveLeft258 < 0)
            {
                subB->state4++;
                obj->subA->state4++;
            }
        }
        case 0x43:
        case 0x45:
        {
            struct PairSub **slotA;
            struct PairSub **slotB;
            struct PairSub *subA;
            struct PairSub *subB;
            struct PairSub *subA2;
            struct PairSub *subB2;
            struct PairSub *subA3;
            struct PairSub *subB3;
            struct PairSub *subA4;
            struct PairSub *subB4;
            s32 move;

            slotB = &obj->subB;
            subB = *slotB;
            if (subB->posZB > 0 && subB->unk29 == -1)
                break;
            slotA = &obj->subA;
            subA = *slotA;
            subA->state4 = 0;
            subB->state4 = 0;
            subB2 = *slotB;
            subA2 = *slotA;
            ((struct HalfBit3 *)&subA2->flags358)->bit3 = 0;
            ((struct HalfBit3 *)&subB2->flags358)->bit3 = 0;
            subB3 = *slotB;
            subA3 = *slotA;
            ((struct HalfBit6 *)&subA3->flags351)->bit6 = 0;
            ((struct HalfBit6 *)&subB3->flags351)->bit6 = 0;
            ((struct Lo3Bits *)&(*slotB)->stateBits214)->lo3 = 3;
            obj_finish_move_step((struct FieldObj *)(*slotB));
            subB4 = *slotB;
            subA4 = *slotA;
            move = 0x100 >> (((u32)obj->flagsFB << 29) >> 31);
            subA4->move23E = move;
            subB4->move23E = move;
            subA4->move260 = move;
            subB4->move260 = move;
            ((u8 *)obj)[0x20B] &= 0x7F;
            pair_turn_and_sample((struct SceneObj *)obj, 0);
            if (((u8 *)obj)[0x20A] & 2)
                pair_sub_jump_state_3e(obj, (struct PairSub *)(*slotA));
            break;
        }
        }
        break;
    }
    }
    if ((u16)(obj->subA->state4 - 0x3B) <= 1)
    {
        if (--obj->timer272 == 0)
            set_slot_value(0x38, -1);
    }
}

/*
 * Switches a pair's active part (entries[sub->index33E]) to its next state: the entry is taken off
 * the sprite link and made inactive, the pair faces the other way, and the part is set to animation
 * frame 9 and state 0x46 (its partner too, when the pair flag 0x10 is set). The part is then moved onto
 * the entry's position and given object id 0x1045, the pair's mid state becomes 4, and it turns and
 * samples its facing. The slot value 0x38 is cleared at the end.
 */
void pair_switch_active_part(struct PairObj *obj, struct PairSub *sub)
{
    obj_set_active((struct FieldObj *)obj->entries[sub->entryIndex33E], 0);
    obj_set_sprite_link((struct FieldObj *)obj->entries[sub->entryIndex33E], 0);
    obj->entryIdx26A = sub->entryIndex33E;
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    ((struct PairFrames *)sub->frames)->byte0 = 9;
    sub->state4 = 0x46;
    sub->flags351 |= 0x40;
    if ((obj->flags208 & 0x10) != 0)
    {
        ((struct PairFrames *)sub->partner->frames)->byte0 = 9;
        sub->partner->flags351 |= 0x40;
    }
    ((struct BitsB4 *)&sub->flags35B)->bit4 = 0;
    ((struct BitsB4 *)&sub->flags35B)->bit6 = 1;
    ((struct BitsLo5 *)&sub->flags20D)->bit5 = 0;
    ((struct Bits3 *)&sub->flags210)->b1 = 1;
    ((struct Bits3 *)&sub->flags210)->b2 = 1;
    sub->flags351 |= 0x80;
    ((u8 *)obj)[0x20B] |= 0x80;
    ((struct BitsLo6 *)&sub->mode352)->bit6 = 0;
    sub->posX = obj->entries[sub->entryIndex33E]->posX;
    sub->posY = obj->entries[sub->entryIndex33E]->posY;
    sub->field355 = 4;
    obj_set_id((struct UnitObj *)sub, 0x1045);
    ((struct BitsMid246 *)&obj->state246)->mid = 4;
    pair_turn_and_sample((struct SceneObj *)obj, 0);
    set_slot_value(0x38, -1);
}

/* Sets up sub-part `part` of pair `pair` for its state 0x48: faces the pair, marks the part, and when
   the pair's flag 0x10 is set also marks the part's partner. Then it sets the part's object id and move
   target, and sets its attached values; the pair's flag 0x80 and slot 0x46 are set last. */
void pair_part_start_move(struct PairObj *pair, struct PairSub *part)
{
    update_pair_facing((struct FollowObj *)pair, 1, 1);
    part->state4 = 0x48;
    ((struct BitsLo6 *)&part->flags351)->bit6 = 1;
    if ((pair->flags208 & 0x10) != 0)
    {
        if ((part->mode352 & 0x80) != 0)
        {
            pair_shift_advance(pair, 2);
        }
        ((struct BitsLo6 *)&part->partner->flags351)->bit6 = 1;
    }
    obj_set_id((struct UnitObj *)part, 0x1002);
    motion_obj_set_move_target((struct FieldObj *)part, 0x18, 0x75, pair->move100);
    obj_setup_aux_1045((struct UnitObj *)part);
    part->attached36C->prio20 = (pair->flagsFB >> 3) << ((((u32)((u8 *)pair)[0x20A]) << 30) >> 31);
    ((u8 *)pair)[0x20B] |= 0x80;
    set_slot_value(0x46, -1);
}

/*
 * A and B start state 0x49: both get flags351 bit 6 and flags358 bit 3; B takes object id 0x1025
 * (state214 = 4, sprite mode 1) and its sprite's unk20 becomes flagsFB >> 3, doubled when bit 1 of
 * the pair's byte 0x20A is set. Plays sound 0x3C.
 */
void set_sub_pair_state_49(struct PairObj *obj)
{
    struct PairSub **slotA;
    struct PairSub **slotB;
    struct PairSub *subA;
    struct PairSub *subB;
    struct PairSub *subA2;
    struct PairSub *subB2;
    struct PairSub *subA3;
    struct PairSub *subB3;
    struct Bit3Byte { u8 lo3 : 3; u8 bit3 : 1; u8 rest : 4; };
    u32 bit6 = 0x40;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    slotB = &obj->subB;
    subB = *slotB;
    slotA = &obj->subA;
    subA = *slotA;
    subA->state4 = 0x49;
    subB->state4 = 0x49;
    subB2 = *slotB;
    subA2 = *slotA;
    subA2->flags351 |= bit6;
    subB2->flags351 |= bit6;
    subB3 = *slotB;
    subA3 = *slotA;
    ((struct Bit3Byte *)&subA3->flags358)->bit3 = 1;
    ((struct Bit3Byte *)&subB3->flags358)->bit3 = 1;
    ((struct BitsLo5 *)&(*slotB)->flags20D)->bit5 = 1;
    ((struct Lo3Bits *)&(*slotB)->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)(*slotB), 0x1025);
    ((struct ModeBits *)&((struct PairSprite *)(*slotB)->sprite)->flags12)->mode = 1;
    ((struct ByteBit6 *)&(*slotB)->flags212)->bit6 = 1;
    ((struct PairSprite *)(*slotB)->sprite)->prio20 = (obj->flagsFB >> 3) << ((((u32)((u8 *)obj)[0x20A]) << 30) >> 31);
    ((u8 *)obj)[0x20B] |= 0x80;
    set_slot_value(0x3C, -1);
}

/*
 * A and B start state 0x51 (B jumps onto A): A takes object id 0x1045, the pair keeps B's pixel
 * spot and B's offset from A, and B jumps 26 pixels plus the height A stands above it, landing on
 * A's spot in MOVE_BY_FRAMES (10 frames, 16 when slow).
 */
void pair_b_jump_onto_a_51(struct PairObj *obj)
{
    struct PairSub **slotA;
    struct PairSub **slotB;
    struct PairSub *subA;
    struct PairSub *subB;
    struct PairSub *subA2;
    struct PairSub *subB2;
    struct PairSub *subA3;
    struct PairSub *subB3;
    struct PairSub *jumper;
    struct PairFrames *framesA;
    struct PairFrames *framesB;
    s32 jumpHeight;
    u32 gravity;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    slotA = &obj->subA;
    obj_set_id((struct UnitObj *)(*slotA), 0x1045);
    ((struct Bits1 *)&obj->state246)->b1 = 0;
    slotB = &obj->subB;
    obj->pixX = (*slotB)->posX / 0x100;
    obj->pixY = (*slotB)->posY / 0x100;
    obj->relX = (u16)obj->pixX - (*slotA)->posX / 0x100;
    obj->relY = (u16)obj->pixY - (*slotA)->posY / 0x100;
    framesB = (struct PairFrames *)(*slotB)->frames;
    framesA = (struct PairFrames *)(*slotA)->frames;
    framesA->byte0 = 10;
    framesB->byte0 = 10;
    subB = *slotB;
    subA = *slotA;
    subA->state4 = 0x51;
    subB->state4 = 0x51;
    subB2 = *slotB;
    subA2 = *slotA;
    ((struct HalfBit6 *)&subA2->flags351)->bit6 = 1;
    ((struct HalfBit6 *)&subB2->flags351)->bit6 = 1;
    subB3 = *slotB;
    subA3 = *slotA;
    ((struct HalfBit3 *)&subA3->flags358)->bit3 = 1;
    ((struct HalfBit3 *)&subB3->flags358)->bit3 = 1;
    jumper = *slotB;
    jumpHeight = ((*slotA)->posZ - jumper->posZ) / 0x100 + 26;
    gravity = PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31);
    motion_obj_set_move_target((struct FieldObj *)jumper, jumpHeight, gravity, obj->move100);
    contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_FRAMES, 0, (*slotA)->posX / 0x100, (*slotA)->posY / 0x100, 0,
        (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
    ((struct HalfBit7 *)&((u8 *)obj)[0x20B])->bit7 = 1;
    set_slot_value(0x2B, -1);
}

/*
 * Pair states 0x49-0x4B, where B climbs onto A: 0x49 waits until B's sprite reaches frame 3
 * and then starts 0x4A; 0x4A counts the timer down and moves B to A's spot; 0x4B waits for
 * that move to land and returns both parts to state 0. 0x4D-0x50 go to pair_b_state_4d_64_step.
 */
void pair_state_a_49_4c(struct PairObj *obj)
{
    switch ((s16)obj->subA->state4)
    {
    case 0x49:
    {
        struct PairSub **bSlot;
        struct PairSub **slotA;
        struct PairSub **slotB;
        struct PairSub *subA;
        struct PairSub *subB;
        struct PairSprite *bSprite;

        bSlot = &obj->subB;
        motion_obj_step_motion((struct FieldObj *)(*bSlot));
        if (((u8 *)obj)[0x20A] & 2)
            motion_obj_step_motion((struct FieldObj *)(*bSlot));
        if (!(((u8 *)obj)[0x209] & 0x40))
        {
            struct PairSub *jumper = *bSlot;

            if (jumper->posZ + jumper->posZB < obj->subA->posZ + obj->subA->posZB)
                jumper->posZB = obj->subA->posZ + obj->subA->posZB - jumper->posZ;
        }
        slotB = &obj->subB;
        bSprite = (struct PairSprite *)(*slotB)->sprite;
        if (bSprite->unk23 != 3)
            break;
        if (bSprite->unk2A > (u32)(obj->flagsFB >> 3))
            break;
        obj->field26E = 20;
        obj_load_record((struct RecObj *)(struct PairSprite *)(*slotB)->sprite, ((struct PairSprite *)(*slotB)->sprite)->byte21 + 10, 0, (void (*)(void *, s32))0, 0);
        slotA = &obj->subA;
        obj_set_id((struct UnitObj *)(*slotA), 0x1002);
        obj_setup_aux_1045((struct UnitObj *)(*slotA));
        subB = *slotB;
        subA = *slotA;
        subA->state4 = 0x4A;
        subB->state4 = 0x4A;
        break;
    }
    case 0x4A:
    {
        struct PairSub **slotA;
        struct PairSub **slotB;
        struct PairSub *subA;
        struct PairSub *subB;
        struct PairSub *subA2;
        struct PairSub *subB2;
        u16 timer;

        timer = (u16)obj->field26E;
        obj->field26E = timer - 1;
        if (((u8 *)obj)[0x20A] & 2)
            obj->field26E = timer - 2;
        if ((s16)(u16)obj->field26E > 0)
            break;
        slotB = &obj->subB;
        ((struct Lo3Bits *)&(*slotB)->stateBits214)->lo3 = 3;
        obj_set_id((struct UnitObj *)(*slotB), 0x1001);
        ((struct ByteBit6 *)&(*slotB)->flags212)->bit6 = 0;
        slotA = &obj->subA;
        ((struct Lo3Bits *)&(*slotA)->stateBits214)->lo3 = 3;
        unlink_d54((struct ObjNode *)(*slotA)->attached36C);
        (*slotA)->flags351 &= 0x7F;
        ((struct ByteBit6 *)&(*slotB)->flags20D)->bit6 = 0;
        subB = *slotB;
        subA = *slotA;
        subA->move23E = obj->move100;
        subB->move23E = obj->move100;
        subA->move260 = obj->move100;
        subB->move260 = obj->move100;
        if (!(((u8 *)obj)[0x209] & 0x40))
            contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_SPEED, 0, (*slotA)->posX / 0x100, (*slotA)->posY / 0x100,
                (*slotA)->posZ / 0x100, (u16)obj->move100);
        subB2 = obj->subB;
        subA2 = obj->subA;
        subA2->state4 = 0x4B;
        subB2->state4 = 0x4B;
        break;
    }
    case 0x4B:
    {
        struct PairSub **slot;

        slot = &obj->subB;
        if ((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slot)) == 0 && (*slot)->posZB == 0) || obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
        {
            struct PairSub **slotA;
            struct PairSub **slotB;
            struct PairSub *subA;
            struct PairSub *subB;
            struct PairSub *subA2;
            struct PairSub *subB2;
            struct PairSub *subA3;
            struct PairSub *subB3;
            struct PairFrames *framesA;
            struct PairFrames *framesB;

            slotB = &obj->subB;
            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB)) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_finish_move_step((struct FieldObj *)(*slotB));
            ((u8 *)obj)[0x208] |= 1;
            ((struct BitsMid246 *)&obj->state246)->mid = 0;
            ((struct BitsLo5 *)&(*slotB)->flags20D)->bit5 = 0;
            ((struct BitsLo5 *)&(*slotB)->flags20D)->bit6 = 1;
            ((struct Bits1 *)&(*slotB)->flags35A)->b1 = 0;
            ((u8 *)obj)[0x20B] &= 0x7F;
            pair_turn_and_sample((struct SceneObj *)obj, 0);
            framesB = (struct PairFrames *)(*slotB)->frames;
            slotA = &obj->subA;
            framesA = (struct PairFrames *)(*slotA)->frames;
            framesA->byte0 = 0;
            framesB->byte0 = 0;
            subB = *slotB;
            subA = *slotA;
            subA->state4 = 0;
            subB->state4 = 0;
            subB2 = *slotB;
            subA2 = *slotA;
            ((struct HalfBit3 *)&subA2->flags358)->bit3 = 0;
            ((struct HalfBit3 *)&subB2->flags358)->bit3 = 0;
            subB3 = *slotB;
            subA3 = *slotA;
            ((struct HalfBit6 *)&subA3->flags351)->bit6 = 0;
            ((struct HalfBit6 *)&subB3->flags351)->bit6 = 0;
            ((struct BitsB4 *)&(*slotA)->flags35B)->bit6 = 0;
            ((struct PairFrames *)(*slotA)->frames)->cnt10 = ((struct PairFrames *)(*slotA)->frames)->byte12;
            ((struct PairFrames *)(*slotA)->frames)->byte12 = 0xFF;
            advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)(*slotA), 0, 0);
        }
        else
        {
            advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)obj->entries);
            obj_advance_motion((struct FieldObj *)(*slot));
            update_linked_pos((struct Obj *)(*slot), (struct Obj **)obj->entries, 0, 0);
        }
        break;
    }
    case 0x4D:
    case 0x4E:
    case 0x4F:
    case 0x50:
        pair_b_state_4d_64_step(obj);
        break;
    }
}

/*
 * A and B start state 0x56 (B hops back off A, undoing pair_b_jump_onto_a_51): B jumps 4 pixels and moves
 * by the offset the pair saved (relX, relY) in MOVE_BY_FRAMES (10 frames, 16 when slow). A's
 * unk23B is cleared, B gets flags20F bit 2, the pair clears flags208 bits 15-16. Plays sound 0x2B.
 */
void pair_b_hop_off_a_56(struct PairObj *obj)
{
    struct PairSub **slotA;
    struct PairSub **slotB;
    struct PairSub *jumper = obj->subB;
    u32 flags;
    struct PairSub *subA;
    struct PairSub *subB;
    u32 gravity = PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31);
    motion_obj_set_move_target((struct FieldObj *)jumper, 4, gravity, obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 1, obj->relX, obj->relY, 0,
        (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
    slotA = &obj->subA;
    (*slotA)->field23B = 0;
    slotB = &obj->subB;
    flags = (*slotB)->flags20F;
    flags |= 4;
    (*slotB)->flags20F = flags;
    subB = *slotB;
    subA = *slotA;
    subA->state4 = 0x56;
    subB->state4 = 0x56;
    *(u32 *)&obj->flags208 &= 0xFFFE7FFF;
    ((u8 *)obj)[0x20B] |= 0x80;
    set_slot_value(0x2B, -1);
}

extern const u8 gNibbleDirTable[];
extern const struct CountRecord gCountRecordTable[];

/* Pair jump, the second half: the pair's B part (subB) runs its own states (0x51 to 0x57, and the
   counts of 5 to 12 for the landing and the timed actions) while subA follows it. 0x55 carries
   subB along with subA's movement and runs the stage that matches its frame; 0x54 and 0x57
   end the jump and reset both parts. */
void pair_b_state_step(struct PairObj *obj)
{
    struct PairSub **slotB;

    switch ((s16)obj->subB->state4)
    {
    case 0x51:
    case 0x52:
    case 0x53:
    case 0x54:
    case 0x56:
    case 0x57:
    {
        struct PairSub **slot = &obj->subB;

        motion_obj_step_motion((struct FieldObj *)(*slot));
        advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)obj->entries);
        break;
    }
    case 0x55:
    {
        u32 idx = (*obj->keysD0 & 0xF0) >> 4;
        u8 dir = gNibbleDirTable[idx];

        if (dir != 0xFF)
            obj->subB->dir2 = dir;
        break;
    }
    }

    {
        struct PairSub **slotA = &obj->subA;
        struct PairSub *subA;
        struct VtSlot *entry;

        pair_call_entry_routine(obj, (struct PairSub *)(*slotA));
        obj_advance_motion((struct FieldObj *)(*slotA));
        subA = *slotA;
        entry = &((struct PairVtbl *)subA->routines)->step68;
        entry->fn((u8 *)subA + entry->offset);
        update_linked_pos((struct Obj *)(*slotA), (struct Obj **)obj->entries, 0, 0);
    }

    switch ((s16)obj->subB->state4)
    {
    case 5:
    {
        struct PairSub **slotB2;
        struct PairSub *subB;
        struct PairSub *subB2;
        struct PairSprite *sprite;
        u32 group;
        u32 kind;
        u32 record;

        slotB2 = &obj->subB;
        if (find_obj_contact((struct TileObj *)(*slotB2), 0, (struct TileObj **)obj->entries, obj->entryCount) == 0)
        {
            if (probe_obj_cells((struct TileObj *)(*slotB2), 0) != 0)
                (*slotB2)->state4 = (((struct PairSprite *)(*slotB2)->sprite)->unk23 == 3) ? 6 : 7;
        }
        else
        {
            (*slotB2)->state4 = (((struct PairSprite *)(*slotB2)->sprite)->unk23 == 3) ? 8 : 9;
        }
        slotB = &obj->subB;
        subB = *slotB;
        if (((struct PairSprite *)subB->sprite)->flags12 & 8)
            subB->state4 = 7;
        subB2 = *slotB;
        if ((s16)subB2->state4 == 5)
            break;
        sprite = (struct PairSprite *)subB2->sprite;
        group = sprite->byte21;
        kind = sprite->unk23;
        record = group + 5;
        if (kind == 3)
            record += 5;
        obj_load_record((struct RecObj *)sprite, record, 0, (void (*)(void *, s32))0, 0);
        (*slotB)->field355 = 20;
        break;
    }
    case 6:
    case 7:
    case 8:
    case 9:
    {
        struct PairSub *subB;
        s8 *count;

        slotB = &obj->subB;
        subB = *slotB;
        if ((s16)subB->state4 > 7)
            subB->state4 -= 2;
        count = &(*slotB)->field355;
        if (*count == 0)
            break;
        if (--*count != 0)
            break;
        obj_start_state((struct Obj *)(*slotB));
        (*slotB)->state4 = 0x55;
        ((struct ByteBit6 *)&obj->subA->flags351)->bit6 = 0;
        break;
    }
    case 10:
    {
        s8 *count;
        u16 *keys;
        struct PairSub *subB;

        count = &obj->subB->field355;
        if (*count <= 0x3B)
        {
            const struct CountRecord *rec;
            u32 i;

            (*count)++;
            rec = gCountRecordTable;
            for (i = 0; i < 4; i++, rec++)
            {
                if (rec->count == (s8)obj->subB->field355)
                {
                    obj_load_record((struct RecObj *)obj->subB->attached36C, rec->record, 0, (void (*)(void *, s32))0, 0);
                    if ((s8)obj->subB->field355 == 0x3B)
                    {
                        sound_stop_song(obj->subB->byte54 == 0 ? 0x157 : 0x87);
                        set_slot_value(obj->subB->byte54 == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        keys = obj->keysD0;
        slotB = &obj->subB;
        if (*keys & ((struct PairFrames *)(*slotB)->frames)->half4)
            break;
        subB = *slotB;
        if ((s8)subB->field355 <= 0x3B)
        {
            obj_enter_stage3_unlink((struct UnitObj *)subB);
            (*slotB)->state4 = 0x55;
            ((struct ByteBit6 *)&obj->subA->flags351)->bit6 = 0;
            break;
        }
        sound_stop_song(subB->byte54 == 0 ? 0x158 : 0x156);
        (*slotB)->state4 = 0xB;
        ((struct PairVtbl *)(*slotB)->routines)->step38.fn((u8 *)*slotB + ((struct PairVtbl *)(*slotB)->routines)->step38.offset, 1);
        ((struct ModeBits *)&((struct PairSprite *)(*slotB)->sprite)->flags12)->mode = 1;
        set_slot_value((*slotB)->byte54 == 0 ? 0x9C : 0x9A, -1);
        break;
    }
    case 11:
    {
        struct PairSub **slotB2;
        struct PairSub *subB;

        slotB = &obj->subB;
        subB = *slotB;
        if (!(((struct PairSprite *)subB->sprite)->flags12 & 8))
            break;
        if (find_obj_contact((struct TileObj *)subB, 1, (struct TileObj **)obj->entries, obj->entryCount) != 0 || probe_obj_cells((struct TileObj *)(*slotB), 1) != 0)
            (*slotB)->field355 = 5;
        else
            (*slotB)->field355 = 0x28;
        slotB2 = &obj->subB;
        ((struct Lo3Bits *)&(*slotB2)->stateBits214)->lo3 = 0;
        (*slotB2)->state4 = 0xC;
        obj_load_record((struct RecObj *)(*slotB2)->attached36C, 5, 0, (void (*)(void *, s32))0, 0);
        ((struct ModeBits *)&(*slotB2)->attached36C->flags12)->mode = 1;
        break;
    }
    case 12:
    {
        struct PairSprite *sprite;
        s8 *count;

        sprite = obj->subB->attached36C;
        if (sprite->byte21 == 5 && (sprite->flags12 & 8))
            obj_load_record((struct RecObj *)sprite, 6, 0, (void (*)(void *, s32))0, 0);
        slotB = &obj->subB;
        count = &(*slotB)->field355;
        if (*count == 0)
            break;
        if (--*count != 0)
            break;
        obj_enter_stage3_unlink((struct UnitObj *)(*slotB));
        (*slotB)->state4 = 0x55;
        ((struct ByteBit6 *)&obj->subA->flags351)->bit6 = 0;
        break;
    }
    }

    {
        struct PairSub **slotB3 = &obj->subB;
        struct PairSub *subB;
        struct VtSlot *entry;

        pair_call_entry_routine(obj, (struct PairSub *)(*slotB3));
        obj_advance_motion((struct FieldObj *)(*slotB3));
        subB = *slotB3;
        entry = &((struct PairVtbl *)subB->routines)->step68;
        entry->fn((u8 *)subB + entry->offset);
        update_linked_pos((struct Obj *)(*slotB3), (struct Obj **)obj->entries, 0, 0);

        switch ((s16)(*slotB3)->state4)
        {
        case 0x51:
        {
            struct PairSub **slot;
            struct PairSub *part;

            slot = &obj->subB;
            part = *slot;
            if (part->moveLeft258 < 0)
            {
                obj->subA->state4 = 0x52;
                part->state4 = 0x52;
            }
            part = *slot;
            if ((((struct Input24Half *)&part->dir24)->b7 & 1) || (((struct Input24Bits *)&part->dir24)->b15 & 1))
            {
                obj->subA->state4 = 0x54;
                part->state4 = 0x54;
                obj_finish_move_step((struct FieldObj *)(*slot));
            }
            else if (*(u16 *)&part->dir24 & 0x7878)
            {
                obj->subA->state4 = 0x53;
                part->state4 = 0x53;
                obj_finish_move_step((struct FieldObj *)(*slot));
            }
            break;
        }
        case 0x52:
        {
            struct PairSub **slotB2;
            struct PairSub *jumper;
            struct PairSub *subA;
            struct PairSub *part;

            slotB2 = &obj->subB;
            jumper = *slotB2;
            if (jumper->posZ + jumper->posZB <= obj->subA->posZ + obj->subA->posZB + 0x1600)
                jumper->posZB = obj->subA->posZ + obj->subA->posZB + 0x1600 - jumper->posZ;
            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB2)) != 0)
                break;
            obj_reset_move_state((struct FieldObj *)(*slotB2));
            (*slotB2)->posZB = obj->subA->posZB + 0x1700;
            ((u8 *)obj)[0x20B] &= 0x7F;
            ((struct Bits3 *)&(*slotB2)->flags20F)->b2 = 0;
            *(u32 *)&obj->flags208 = (*(u32 *)&obj->flags208 & 0xFFFE7FFF) | 0x10000;
            part = *slotB2;
            subA = obj->subA;
            subA->state4 = 0x55;
            part->state4 = 0x55;
            break;
        }
        case 0x55:
        {
            struct PairSub *part;

            obj->subB->posX += obj->subA->posX - obj->subA->unk34;
            obj->subB->posY += obj->subA->posY - obj->subA->unk38;
            obj->subB->posZ += obj->subA->posZ - obj->subA->unk3C;
            obj->subB->posZB += obj->subA->posZB - obj->subA->unk40;
            if (obj->byte12A != 2)
                break;
            if (obj_test_mode((struct Obj *)obj, 0))
                reset_slot_50((struct SceneObj *)obj);
            if (!obj_test_mode((struct Obj *)obj, 1))
                break;
            part = obj->subB;
            switch (((struct PairFrames *)part->frames)->frame)
            {
            case 1:
                obj_enter_stage4_slot((struct UnitObj *)part, (obj->flagsFB >> 2) & 1);
                ((struct ByteBit6 *)&obj->subA->flags351)->bit6 = 1;
                break;
            case 2:
                obj_enter_stage4_aux((struct UnitObj *)part);
                ((struct ByteBit6 *)&obj->subA->flags351)->bit6 = 1;
                break;
            case 9:
                pair_b_hop_off_a_56(obj);
                break;
            }
            break;
        }
        case 0x53:
        case 0x56:
        {
            struct PairSub *part = obj->subB;

            if (part->moveLeft258 < 0)
            {
                part->state4++;
                obj->subA->state4++;
            }
        }
        case 0x54:
        case 0x57:
        {
            u8 *state;
            struct PairSub **slotB4;
            struct PairSub **slotA2;
            struct PairFrames *framesA;
            struct PairFrames *framesB;
            struct PairSub *part;
            struct PairSub *subA;
            struct PairSub *subB1;
            struct PairSub *subA2;
            struct PairSub *subB2;
            struct PairSub *subA3;
            struct PairSub *subB3;

            state = &obj->state246;
            if (!(*state & 2))
            {
                if (obj_compare_depth((struct FieldObj *)obj->subB, (struct FieldObj *)obj->subA) != 0)
                {
                    obj->subB->posX = obj->subB->unk34;
                    obj->subB->posY = obj->subB->unk38;
                    obj->subB->posZ = obj->subB->unk3C;
                    obj->subB->posZB = obj->subB->unk40;
                    obj_finish_move_step((struct FieldObj *)obj->subB);
                    ((struct Bits1 *)state)->b1 = 1;
                }
            }
            slotB4 = &obj->subB;
            part = *slotB4;
            if (part->posZB > 0 && part->unk29 == -1)
                break;
            obj_finish_move_step((struct FieldObj *)part);
            obj_reset_move_state((struct FieldObj *)(*slotB4));
            framesB = (struct PairFrames *)(*slotB4)->frames;
            slotA2 = &obj->subA;
            framesA = (struct PairFrames *)(*slotA2)->frames;
            framesA->byte0 = 9;
            framesB->byte0 = 9;
            subB1 = *slotB4;
            subA = *slotA2;
            subA->state4 = 0;
            subB1->state4 = 0;
            subB2 = *slotB4;
            subA2 = *slotA2;
            ((struct HalfBit3 *)&subA2->flags358)->bit3 = 0;
            ((struct HalfBit3 *)&subB2->flags358)->bit3 = 0;
            subB3 = *slotB4;
            subA3 = *slotA2;
            ((struct HalfBit6 *)&subA3->flags351)->bit6 = 0;
            ((struct HalfBit6 *)&subB3->flags351)->bit6 = 0;
            ((struct Lo3Bits *)&(*slotB4)->stateBits214)->lo3 = 3;
            obj_set_id((struct UnitObj *)(*slotA2), 0x1046);
            ((u8 *)obj)[0x20B] &= 0x7F;
            pair_turn_and_sample((struct SceneObj *)obj, 0);
            if (((u8 *)obj)[0x20A] & 2)
                pair_part_start_move(obj, *slotA2);
            else
                advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)(*slotB4), 1, 0);
            break;
        }
        }
    }
}
