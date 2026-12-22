/* Pair move starts for states 0x3B to 0x51, the pair jump step and the B-part climb states. */

#include "global.h"
#include "struct/bit1_bits.h"
#include "struct/bit6_bits.h"
#include "struct/bit4_bits.h"
#include "struct/hit_entry.h"
#include "struct/room.h"
#include "struct/field_obj.h"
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
#include "globals.h"

u16 drop_roll(u32 item, u32 kind, u32 group);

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
        advance_anim_frame(obj, obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

/* (pair_sub_state_3e) The sub object jumps into state 0x3E. If it is right under an unhit block,
   the block is marked hit, its drop is rolled for this brother and shown, and its save flag is set. */
void pair_sub_jump_state_3e(struct Room *obj, struct FieldObj *sub)
{
    u32 blockIndex;
    struct HitEntry *block;
    u32 drop;
    u16 dropItem;
    u8 dropGiven;
    u32 dropCount;
    u32 indexHi;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    ((struct Bit4Bits *)&sub->u.bro.flags.bytes.b35B)->bit4 = 0;
    sub->flags.bits.unk210_1 = 1;
    sub->flags.bits.passesLedges = 1;
    sub->action = 0x3E;
    ((struct Bit6Bits *)&sub->u.bro.touch.bytes.b351)->bit6 = 1;
    if (obj->flags208 & 0x10)
    {
        if (sub->u.bro.touch.bytes.b352 & 0x80)
            pair_shift_advance(obj, 2);
        ((struct Bit6Bits *)&sub->u.bro.partner->u.bro.touch.bytes.b351)->bit6 = 1;
    }
    ((struct Bit6Bits *)&sub->u.bro.touch.bytes.b352)->bit6 = 0;
    ((struct StateLo3 *)&sub->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)sub, 0x1044);
    ((struct PairSprite *)sub->sprite)->flags12.bits.mode = 1;
    ((struct PairSprite *)sub->sprite)->prio20 = (obj->flagsFB >> 3) << (((u32)obj->flags20A << 30) >> 31);
    ((struct Bit7Bits *)&obj->flags20B)->bit7 = 1;
    set_slot_value(0x38, -1);
    if (obj->flags20A & 2)
        return;

    /* -1: no block; bit 7 set: near a block but not right under it */
    blockIndex = obj_find_hit_entry(obj, (struct Desc *)sub);
    if (blockIndex != -1 && !(blockIndex & 0x80))
    {
        block = &obj->hits[blockIndex];
        ((struct Bit1Bits *)&block->flags)->bit1 = 1;
        indexHi = block->data[7] << 8;
        drop = drop_roll(block->data[6] | indexHi, block->data[0], sub->index);
        dropItem = drop & 0xF;
        dropGiven = (drop >> 4) & 1;
        dropCount = (drop >> 5) & 0x7F;
        obj_draw_desc_entries(obj, (block->tileX << 12) + 0x800, (block->tileY << 12) - 0x800,
                              block->tileZ << 11, 0xC00, dropItem, dropGiven, (u8)1);
        obj_build_message(obj, 1, dropItem, dropCount, ((struct PairSprite *)sub->sprite)->posY <= 0x3F);
        if (dropGiven)
        {
            set_flag(gSaveData + 0x38C, NULL, (block->half4 + 0x1360), 1);
            if (!(block->flags & 1))
            {
                u32 *tile = (u32 *)tile_ptr_at(obj->map304, block->tileX, block->tileY);
                layer3_entries_by_group(obj->map304, (*tile << 1) >> 30);
            }
        }
    }
    if (sub->u.bro.blockIndex != -1)
    {
        struct FieldObj *linked = obj->entries[sub->u.bro.blockIndex];
        if ((linked->flags.bytes.b20E & 0x38) == 0x18)
        {
            obj_reset_movement(linked);
            attach_sprite_setup((struct FieldObj *)sub);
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

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* Room.flagsFB bit 2: half gravity, slower jumps */
#define PAIR_SLOW_JUMP 4
/* the gravity of a pair jump, halved by PAIR_SLOW_JUMP */
#define PAIR_JUMP_GRAVITY 0xEE

/*
 * A and B start state 0x40 (B jumps onto A): the pair keeps B's pixel spot, and B jumps
 * 20 pixels plus the height A stands above it, landing on A's spot in MOVE_BY_FRAMES
 * (12 frames, 18 when slow).
 */
void pair_b_jump_onto_a_40(struct Room *obj)
{
    u32 bit3 = 8;
    struct FieldObj **slotA;
    struct FieldObj **slotB;
    struct FieldObj *subA;
    struct FieldObj *subB;
    struct FieldObj *subA2;
    struct FieldObj *subB2;
    struct FieldObj *subA3;
    struct FieldObj *subB3;
    struct FieldObj *jumper;
    s32 jumpHeight;
    u32 gravity;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    slotB = &obj->subB;
    obj->pixX = (*slotB)->posX / 0x100;
    obj->pixY = (*slotB)->posY / 0x100;
    subB = *slotB;
    slotA = &obj->subA;
    subA = *slotA;
    subA->action = 0x40;
    subB->action = 0x40;
    subB2 = *slotB;
    subA2 = *slotA;
    ((struct HalfBit6 *)&subA2->u.bro.touch.bytes.b351)->bit6 = 1;
    ((struct HalfBit6 *)&subB2->u.bro.touch.bytes.b351)->bit6 = 1;
    subB3 = *slotB;
    subA3 = *slotA;
    subA3->u.bro.flags.bytes.b358 |= bit3;
    ((struct HalfBit3 *)&subB3->u.bro.flags.bytes.b358)->bit3 = 1;
    jumper = *slotB;
    jumpHeight = ((*slotA)->posZ - jumper->posZ) / 0x100 + 20;
    gravity = PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31);
    motion_obj_set_move_target((struct FieldObj *)jumper, jumpHeight, gravity, obj->move100);
    contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_FRAMES, 0, (*slotA)->posX / 0x100,
                            (*slotA)->posY / 0x100, 0, (obj->flagsFB & PAIR_SLOW_JUMP) ? 18 : 12);
    ((struct HalfBit7 *)&((u8 *)obj)[0x20B])->bit7 = 1;
    set_slot_value(0x2B, -1);
}

extern u16 gTableKindHalf[];

/* Pair jump: the two parts of a pair (subA and subB) share their state4 and step through one jump
   together. 0x3B waits for the sprite to reach its mark and loads the jump record; 0x3C starts the
   move; 0x3D waits for the landing and clears the flags of both parts; 0x40 to 0x45 run the jump
   with the player's input (the 0x41 case starts the move, 0x42 to 0x45 finish it and reset the
   state). The pair's timer ends the jump when it runs out. */
void pair_state_step(struct Room *obj)
{
    switch ((s16)obj->subA->action)
    {
    case 0x3B:
    {
        struct FieldObj **slot;
        struct FieldObj **slotB;
        struct FieldObj *subA;
        struct FieldObj *subB;
        struct PairSprite *sprite;

        slot = &obj->subB;
        motion_obj_step_motion((struct FieldObj *)(*slot));
        if (!(((u8 *)obj)[0x209] & 0x40))
        {
            struct FieldObj *jumper = *slot;

            if (jumper->posZ + jumper->zOffset < obj->subA->posZ + obj->subA->zOffset)
                jumper->zOffset = obj->subA->posZ + obj->subA->zOffset - jumper->posZ;
        }
        slotB = &obj->subB;
        sprite = ((struct PairSprite *)(*slotB)->sprite);
        if (sprite->unk2A == obj->flagsFB >> 3)
        {
            if (sprite->unk23 == 3)
            {
                struct FieldObj **slotA = &obj->subA;

                ((struct Lo3Bits *)&(*slotA)->flags.bytes.b214)->lo3 = 4;
                obj_set_id((struct FieldObj *)(*slotA), 0x1042);
            }
            if (((struct PairSprite *)(*slotB)->sprite)->unk23 == 6)
            {
                struct FieldObj **slotA = &obj->subA;

                ((struct Lo3Bits *)&(*slotA)->flags.bytes.b214)->lo3 = 3;
                obj_set_id((struct FieldObj *)(*slotA), 0x1043);
                ((struct ByteBit6 *)&(*slotA)->u.bro.touch.bytes.b352)->bit6 = 1;
            }
            ((struct PairSprite *)obj->subA->sprite)->half6 =
                gTableKindHalf[((struct PairSprite *)(*slotB)->sprite)->unk23];
        }
        slot = &obj->subB;
        if (!(((struct PairSprite *)(*slot)->sprite)->flags12.byte & 8))
            break;
        obj->timer26E = 20;
        obj_load_record((struct Sprite *)((struct PairSprite *)(*slot)->sprite),
                        ((struct PairSprite *)(*slot)->sprite)->byte21 + 5, 0, NULL, 0);
        subB = *slot;
        subA = obj->subA;
        subA->action = 0x3C;
        subB->action = 0x3C;
        break;
    }
    case 0x3C:
    {
        struct FieldObj **slotA;
        struct FieldObj **slotB;
        struct FieldObj *subA;
        struct FieldObj *subB;
        struct FieldObj *subA2;
        struct FieldObj *subB2;
        s32 move;

        if (--obj->timer26E != 0)
            break;
        slotB = &obj->subB;
        ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 3;
        obj_set_id((struct FieldObj *)(*slotB), 0x1001);
        subB = *slotB;
        slotA = &obj->subA;
        subA = *slotA;
        move = obj->move100 >> (((u32)obj->flagsFB << 29) >> 31);
        subA->moveSpeed = move;
        subB->moveSpeed = move;
        subA->walkSpeed = move;
        subB->walkSpeed = move;
        ((struct ByteBit6 *)&(*slotB)->flags.bytes.b212)->bit6 = 0;
        ((struct PairSprite *)(*slotA)->sprite)->half6 = 0x100;
        (*slotB)->flags.bits.unk20D_6 = 0;
        if (!(((u8 *)obj)[0x209] & 0x40))
            contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_SPEED, 0, (*slotA)->posX / 0x100,
                                    (*slotA)->posY / 0x100, (*slotA)->posZ / 0x100, obj->move100);
        subB2 = obj->subB;
        subA2 = obj->subA;
        subA2->action = 0x3D;
        subB2->action = 0x3D;
        break;
    }
    case 0x3D:
    {
        struct FieldObj **slot;

        slot = &obj->subB;
        if ((overlaps_entry_lists(obj, (*slot)) == 0 && (*slot)->zOffset == 0) ||
            obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
        {
            struct FieldObj **slotA;
            struct FieldObj **slotB;
            struct FieldObj *subA;
            struct FieldObj *subB;
            struct FieldObj *subA2;
            struct FieldObj *subB2;
            struct FieldObj *subA3;
            struct FieldObj *subB3;
            struct FieldObj *subA4;
            struct FieldObj *subB4;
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
            subA->action = 0;
            subB->action = 0;
            subB2 = *slotB;
            subA2 = *slotA;
            ((struct HalfBit3 *)&subA2->u.bro.flags.bytes.b358)->bit3 = 0;
            ((struct HalfBit3 *)&subB2->u.bro.flags.bytes.b358)->bit3 = 0;
            subB3 = *slotB;
            subA3 = *slotA;
            ((struct HalfBit6 *)&subA3->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct HalfBit6 *)&subB3->u.bro.touch.bytes.b351)->bit6 = 0;
            (*slotB)->flags.bits.airborne = 0;
            (*slotB)->flags.bits.unk20D_6 = 1;
            (*slotB)->u.bro.flags.bits.onTileCorners = 0;
            ((struct HalfBit3 *)&((u8 *)obj)[0x20A])->bit3 = 0;
            ((u8 *)obj)[0x20B] &= 0x7F;
            subB4 = *slotB;
            subA4 = *slotA;
            move = 0x100 >> (((u32)obj->flagsFB << 29) >> 31);
            subA4->moveSpeed = move;
            subB4->moveSpeed = move;
            subA4->walkSpeed = move;
            subB4->walkSpeed = move;
            pair_turn_and_sample(obj, 0);
            if (((u8 *)obj)[0x20A] & 2)
                pair_sub_jump_state_3e(obj, *slotA);
        }
        else
        {
            advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)obj->entries);
            obj_advance_motion((struct FieldObj *)(*slot));
            update_linked_pos((*slot), obj->entries, 0, 0);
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
        struct FieldObj *ledger;
        struct FieldObj **slot;
        struct FieldObj *sub;
        struct PairVtSlot *entry;

        ledger = obj->subA;
        if (ledger->u.bro.flags.bytes.b35B & 0x10)
        {
            obj_scan_contacts((struct TileObj *)ledger, (struct TileObj **)((u8 *)obj + 0x30),
                              obj->entryCount - 2);
            if (obj_probe_ledge((struct FieldObj *)ledger) != 0)
            {
                struct PairFrames *frames = (struct PairFrames *)((u8 *)ledger->u.bro.slot);

                if (frames->count != 7)
                    frames->lo16 |= 1;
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
        pair_call_entry_routine(obj, *slot);
        obj_advance_motion((struct FieldObj *)(*slot));
        sub = *slot;
        entry = &((struct PairVtbl *)((u8 *)sub->klass))->step68;
        entry->fn((u8 *)sub + entry->offset);
        update_linked_pos((*slot), obj->entries, 0, 0);
        switch ((s16)(*slot)->action)
        {
        case 0x40:
        {
            struct FieldObj **slotB;
            struct FieldObj *subB;

            slotB = &obj->subB;
            subB = *slotB;
            if (subB->speedZ < 0)
            {
                obj->subA->action = 0x41;
                subB->action = 0x41;
            }
            subB = *slotB;
            if ((((struct Input24Half *)(struct DirByte *)&subB->touch)->b7 & 1) ||
                (((struct Input24Bits *)(struct DirByte *)&subB->touch)->b15 & 1))
            {
                obj->subA->action = 0x43;
                subB->action = 0x43;
                obj_finish_move_step((struct FieldObj *)(*slotB));
            }
            else if (*(u16 *)(struct DirByte *)&subB->touch & 0x7878)
            {
                obj->subA->action = 0x42;
                subB->action = 0x42;
                obj_finish_move_step((struct FieldObj *)(*slotB));
            }
            break;
        }
        case 0x41:
        {
            struct FieldObj **slotB;
            struct FieldObj **slotA;
            struct FieldObj **slotB2;
            struct FieldObj *subA;
            struct FieldObj *subB;
            u8 stuck;

            slotB = &obj->subB;
            stuck = obj_flags_2b5_07_set((struct FieldObj *)(*slotB));
            if (stuck != 0)
                break;
            motion_obj_set_move_target((struct FieldObj *)(*slotB), 0x14,
                                       PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
            contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_FRAMES, 0, (s16)obj->pixX,
                                    (s16)obj->pixY, 0, (obj->flagsFB & PAIR_SLOW_JUMP) ? 18 : 12);
            slotA = &obj->subA;
            (*slotA)->spriteOfsY = 0;
            slotB2 = &obj->subB;
            ((struct Move20CBits *)&(*slotB2)->flags.bytes.b20C)->kind = 1;
            ((struct Lo3Bits *)&(*slotB2)->flags.bytes.b214)->lo3 = 2;
            subB = *slotB2;
            subA = *slotA;
            subA->action = 0x44;
            subB->action = 0x44;
            break;
        }
        case 0x42:
        case 0x44:
        {
            struct FieldObj *subB = obj->subB;

            if (subB->speedZ < 0)
            {
                subB->action++;
                obj->subA->action++;
            }
        }
        case 0x43:
        case 0x45:
        {
            struct FieldObj **slotA;
            struct FieldObj **slotB;
            struct FieldObj *subA;
            struct FieldObj *subB;
            struct FieldObj *subA2;
            struct FieldObj *subB2;
            struct FieldObj *subA3;
            struct FieldObj *subB3;
            struct FieldObj *subA4;
            struct FieldObj *subB4;
            s32 move;

            slotB = &obj->subB;
            subB = *slotB;
            if (subB->zOffset > 0 && subB->prev.standingOn == -1)
                break;
            slotA = &obj->subA;
            subA = *slotA;
            subA->action = 0;
            subB->action = 0;
            subB2 = *slotB;
            subA2 = *slotA;
            ((struct HalfBit3 *)&subA2->u.bro.flags.bytes.b358)->bit3 = 0;
            ((struct HalfBit3 *)&subB2->u.bro.flags.bytes.b358)->bit3 = 0;
            subB3 = *slotB;
            subA3 = *slotA;
            ((struct HalfBit6 *)&subA3->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct HalfBit6 *)&subB3->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 3;
            obj_finish_move_step((struct FieldObj *)(*slotB));
            subB4 = *slotB;
            subA4 = *slotA;
            move = 0x100 >> (((u32)obj->flagsFB << 29) >> 31);
            subA4->moveSpeed = move;
            subB4->moveSpeed = move;
            subA4->walkSpeed = move;
            subB4->walkSpeed = move;
            ((u8 *)obj)[0x20B] &= 0x7F;
            pair_turn_and_sample(obj, 0);
            if (((u8 *)obj)[0x20A] & 2)
                pair_sub_jump_state_3e(obj, *slotA);
            break;
        }
        }
        break;
    }
    }
    if ((u16)(obj->subA->action - 0x3B) <= 1)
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
void pair_switch_active_part(struct Room *obj, struct FieldObj *sub)
{
    obj_set_active(obj->entries[sub->u.bro.blockIndex], 0);
    obj_set_sprite_link(obj->entries[sub->u.bro.blockIndex], 0);
    obj->slotUse.bits.entryIdx = sub->u.bro.blockIndex;
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    ((struct PairFrames *)((u8 *)sub->u.bro.slot))->count = 9;
    sub->action = 0x46;
    sub->u.bro.touch.bytes.b351 |= 0x40;
    if ((obj->flags208 & 0x10) != 0)
    {
        ((struct PairFrames *)((u8 *)sub->u.bro.partner->u.bro.slot))->count = 9;
        sub->u.bro.partner->u.bro.touch.bytes.b351 |= 0x40;
    }
    ((struct BitsB4 *)&sub->u.bro.flags.bytes.b35B)->bit4 = 0;
    ((struct BitsB4 *)&sub->u.bro.flags.bytes.b35B)->bit6 = 1;
    sub->flags.bits.airborne = 0;
    sub->flags.bits.unk210_1 = 1;
    sub->flags.bits.passesLedges = 1;
    sub->u.bro.touch.bytes.b351 |= 0x80;
    ((u8 *)obj)[0x20B] |= 0x80;
    ((struct BitsLo6 *)&sub->u.bro.touch.bytes.b352)->bit6 = 0;
    sub->posX = ((struct FieldObj *)obj->entries[sub->u.bro.blockIndex])->posX;
    sub->posY = ((struct FieldObj *)obj->entries[sub->u.bro.blockIndex])->posY;
    sub->u.bro.counter = 4;
    obj_set_id((struct FieldObj *)sub, 0x1045);
    obj->state246.bits.mode = 4;
    pair_turn_and_sample(obj, 0);
    set_slot_value(0x38, -1);
}

/* Sets up sub-part `part` of pair `pair` for its state 0x48: faces the pair, marks the part, and when
   the pair's flag 0x10 is set also marks the part's partner. Then it sets the part's object id and move
   target, and sets its attached values; the pair's flag 0x80 and slot 0x46 are set last. */
void pair_part_start_move(struct Room *pair, struct FieldObj *part)
{
    update_pair_facing((struct FollowObj *)pair, 1, 1);
    part->action = 0x48;
    ((struct BitsLo6 *)&part->u.bro.touch.bytes.b351)->bit6 = 1;
    if ((pair->flags208 & 0x10) != 0)
    {
        if ((part->u.bro.touch.bytes.b352 & 0x80) != 0)
        {
            pair_shift_advance(pair, 2);
        }
        ((struct BitsLo6 *)&part->u.bro.partner->u.bro.touch.bytes.b351)->bit6 = 1;
    }
    obj_set_id((struct FieldObj *)part, 0x1002);
    motion_obj_set_move_target((struct FieldObj *)part, 0x18, 0x75, pair->move100);
    obj_setup_aux_1045((struct FieldObj *)part);
    ((struct PairSprite *)part->u.bro.attached)->prio20 = (pair->flagsFB >> 3)
                                                          << ((((u32)((u8 *)pair)[0x20A]) << 30) >> 31);
    ((u8 *)pair)[0x20B] |= 0x80;
    set_slot_value(0x46, -1);
}

/*
 * A and B start state 0x49: both get flags351 bit 6 and flags358 bit 3; B takes object id 0x1025
 * (state214 = 4, sprite mode 1) and its sprite's unk20 becomes flagsFB >> 3, doubled when bit 1 of
 * the pair's byte 0x20A is set. Plays sound 0x3C.
 */
void set_sub_pair_state_49(struct Room *obj)
{
    struct FieldObj **slotA;
    struct FieldObj **slotB;
    struct FieldObj *subA;
    struct FieldObj *subB;
    struct FieldObj *subA2;
    struct FieldObj *subB2;
    struct FieldObj *subA3;
    struct FieldObj *subB3;

    struct Bit3Byte
    {
        u8 lo3 : 3;
        u8 bit3 : 1;
        u8 rest : 4;
    };

    u32 bit6 = 0x40;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    slotB = &obj->subB;
    subB = *slotB;
    slotA = &obj->subA;
    subA = *slotA;
    subA->action = 0x49;
    subB->action = 0x49;
    subB2 = *slotB;
    subA2 = *slotA;
    subA2->u.bro.touch.bytes.b351 |= bit6;
    subB2->u.bro.touch.bytes.b351 |= bit6;
    subB3 = *slotB;
    subA3 = *slotA;
    ((struct Bit3Byte *)&subA3->u.bro.flags.bytes.b358)->bit3 = 1;
    ((struct Bit3Byte *)&subB3->u.bro.flags.bytes.b358)->bit3 = 1;
    (*slotB)->flags.bits.airborne = 1;
    ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)(*slotB), 0x1025);
    ((struct PairSprite *)(*slotB)->sprite)->flags12.bits.mode = 1;
    ((struct ByteBit6 *)&(*slotB)->flags.bytes.b212)->bit6 = 1;
    ((struct PairSprite *)(*slotB)->sprite)->prio20 = (obj->flagsFB >> 3)
                                                      << ((((u32)((u8 *)obj)[0x20A]) << 30) >> 31);
    ((u8 *)obj)[0x20B] |= 0x80;
    set_slot_value(0x3C, -1);
}

/*
 * A and B start state 0x51 (B jumps onto A): A takes object id 0x1045, the pair keeps B's pixel
 * spot and B's offset from A, and B jumps 26 pixels plus the height A stands above it, landing on
 * A's spot in MOVE_BY_FRAMES (10 frames, 16 when slow).
 */
void pair_b_jump_onto_a_51(struct Room *obj)
{
    struct FieldObj **slotA;
    struct FieldObj **slotB;
    struct FieldObj *subA;
    struct FieldObj *subB;
    struct FieldObj *subA2;
    struct FieldObj *subB2;
    struct FieldObj *subA3;
    struct FieldObj *subB3;
    struct FieldObj *jumper;
    struct PairFrames *framesA;
    struct PairFrames *framesB;
    s32 jumpHeight;
    u32 gravity;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    slotA = &obj->subA;
    obj_set_id((struct FieldObj *)(*slotA), 0x1045);
    obj->state246.bits.bit1 = 0;
    slotB = &obj->subB;
    obj->pixX = (*slotB)->posX / 0x100;
    obj->pixY = (*slotB)->posY / 0x100;
    obj->relX = obj->pixX - (*slotA)->posX / 0x100;
    obj->relY = obj->pixY - (*slotA)->posY / 0x100;
    framesB = (struct PairFrames *)((u8 *)(*slotB)->u.bro.slot);
    framesA = (struct PairFrames *)((u8 *)(*slotA)->u.bro.slot);
    framesA->count = 10;
    framesB->count = 10;
    subB = *slotB;
    subA = *slotA;
    subA->action = 0x51;
    subB->action = 0x51;
    subB2 = *slotB;
    subA2 = *slotA;
    ((struct HalfBit6 *)&subA2->u.bro.touch.bytes.b351)->bit6 = 1;
    ((struct HalfBit6 *)&subB2->u.bro.touch.bytes.b351)->bit6 = 1;
    subB3 = *slotB;
    subA3 = *slotA;
    ((struct HalfBit3 *)&subA3->u.bro.flags.bytes.b358)->bit3 = 1;
    ((struct HalfBit3 *)&subB3->u.bro.flags.bytes.b358)->bit3 = 1;
    jumper = *slotB;
    jumpHeight = ((*slotA)->posZ - jumper->posZ) / 0x100 + 26;
    gravity = PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31);
    motion_obj_set_move_target((struct FieldObj *)jumper, jumpHeight, gravity, obj->move100);
    contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_FRAMES, 0, (*slotA)->posX / 0x100,
                            (*slotA)->posY / 0x100, 0, (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
    ((struct HalfBit7 *)&((u8 *)obj)[0x20B])->bit7 = 1;
    set_slot_value(0x2B, -1);
}

/*
 * Pair states 0x49-0x4B, where B climbs onto A: 0x49 waits until B's sprite reaches frame 3
 * and then starts 0x4A; 0x4A counts the timer down and moves B to A's spot; 0x4B waits for
 * that move to land and returns both parts to state 0. 0x4D-0x50 go to pair_b_state_4d_64_step.
 */
void pair_state_a_49_4c(struct Room *obj)
{
    switch ((s16)obj->subA->action)
    {
    case 0x49:
    {
        struct FieldObj **bSlot;
        struct FieldObj **slotA;
        struct FieldObj **slotB;
        struct FieldObj *subA;
        struct FieldObj *subB;
        struct PairSprite *bSprite;

        bSlot = &obj->subB;
        motion_obj_step_motion((struct FieldObj *)(*bSlot));
        if (((u8 *)obj)[0x20A] & 2)
            motion_obj_step_motion((struct FieldObj *)(*bSlot));
        if (!(((u8 *)obj)[0x209] & 0x40))
        {
            struct FieldObj *jumper = *bSlot;

            if (jumper->posZ + jumper->zOffset < obj->subA->posZ + obj->subA->zOffset)
                jumper->zOffset = obj->subA->posZ + obj->subA->zOffset - jumper->posZ;
        }
        slotB = &obj->subB;
        bSprite = ((struct PairSprite *)(*slotB)->sprite);
        if (bSprite->unk23 != 3)
            break;
        if (bSprite->unk2A > (u32)(obj->flagsFB >> 3))
            break;
        obj->timer26E = 20;
        obj_load_record((struct Sprite *)((struct PairSprite *)(*slotB)->sprite),
                        ((struct PairSprite *)(*slotB)->sprite)->byte21 + 10, 0, NULL, 0);
        slotA = &obj->subA;
        obj_set_id((struct FieldObj *)(*slotA), 0x1002);
        obj_setup_aux_1045((struct FieldObj *)(*slotA));
        subB = *slotB;
        subA = *slotA;
        subA->action = 0x4A;
        subB->action = 0x4A;
        break;
    }
    case 0x4A:
    {
        struct FieldObj **slotA;
        struct FieldObj **slotB;
        struct FieldObj *subA;
        struct FieldObj *subB;
        struct FieldObj *subA2;
        struct FieldObj *subB2;
        u16 timer;

        timer = obj->timer26E;
        obj->timer26E = timer - 1;
        if (((u8 *)obj)[0x20A] & 2)
            obj->timer26E = timer - 2;
        if ((s16)obj->timer26E > 0)
            break;
        slotB = &obj->subB;
        ((struct Lo3Bits *)&(*slotB)->flags.bytes.b214)->lo3 = 3;
        obj_set_id((struct FieldObj *)(*slotB), 0x1001);
        ((struct ByteBit6 *)&(*slotB)->flags.bytes.b212)->bit6 = 0;
        slotA = &obj->subA;
        ((struct Lo3Bits *)&(*slotA)->flags.bytes.b214)->lo3 = 3;
        unlink_d54((struct Sprite *)((struct PairSprite *)(*slotA)->u.bro.attached));
        (*slotA)->u.bro.touch.bytes.b351 &= 0x7F;
        (*slotB)->flags.bits.unk20D_6 = 0;
        subB = *slotB;
        subA = *slotA;
        subA->moveSpeed = obj->move100;
        subB->moveSpeed = obj->move100;
        subA->walkSpeed = obj->move100;
        subB->walkSpeed = obj->move100;
        if (!(((u8 *)obj)[0x209] & 0x40))
            contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_SPEED, 0, (*slotA)->posX / 0x100,
                                    (*slotA)->posY / 0x100, (*slotA)->posZ / 0x100, obj->move100);
        subB2 = obj->subB;
        subA2 = obj->subA;
        subA2->action = 0x4B;
        subB2->action = 0x4B;
        break;
    }
    case 0x4B:
    {
        struct FieldObj **slot;

        slot = &obj->subB;
        if ((overlaps_entry_lists(obj, (*slot)) == 0 && (*slot)->zOffset == 0) ||
            obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
        {
            struct FieldObj **slotA;
            struct FieldObj **slotB;
            struct FieldObj *subA;
            struct FieldObj *subB;
            struct FieldObj *subA2;
            struct FieldObj *subB2;
            struct FieldObj *subA3;
            struct FieldObj *subB3;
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
            obj->state246.bits.mode = 0;
            (*slotB)->flags.bits.airborne = 0;
            (*slotB)->flags.bits.unk20D_6 = 1;
            (*slotB)->u.bro.flags.bits.onTileCorners = 0;
            ((u8 *)obj)[0x20B] &= 0x7F;
            pair_turn_and_sample(obj, 0);
            framesB = (struct PairFrames *)((u8 *)(*slotB)->u.bro.slot);
            slotA = &obj->subA;
            framesA = (struct PairFrames *)((u8 *)(*slotA)->u.bro.slot);
            framesA->count = 0;
            framesB->count = 0;
            subB = *slotB;
            subA = *slotA;
            subA->action = 0;
            subB->action = 0;
            subB2 = *slotB;
            subA2 = *slotA;
            ((struct HalfBit3 *)&subA2->u.bro.flags.bytes.b358)->bit3 = 0;
            ((struct HalfBit3 *)&subB2->u.bro.flags.bytes.b358)->bit3 = 0;
            subB3 = *slotB;
            subA3 = *slotA;
            ((struct HalfBit6 *)&subA3->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct HalfBit6 *)&subB3->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct BitsB4 *)&(*slotA)->u.bro.flags.bytes.b35B)->bit6 = 0;
            ((struct PairFrames *)((u8 *)(*slotA)->u.bro.slot))->cnt10 =
                ((struct PairFrames *)((u8 *)(*slotA)->u.bro.slot))->byte12;
            ((struct PairFrames *)((u8 *)(*slotA)->u.bro.slot))->byte12 = 0xFF;
            advance_anim_frame(obj, (*slotA), 0, 0);
        }
        else
        {
            advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)obj->entries);
            obj_advance_motion((struct FieldObj *)(*slot));
            update_linked_pos((*slot), obj->entries, 0, 0);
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
void pair_b_hop_off_a_56(struct Room *obj)
{
    struct FieldObj **slotA;
    struct FieldObj **slotB;
    struct FieldObj *jumper = obj->subB;
    struct FieldObj *subA;
    struct FieldObj *subB;
    u32 gravity = PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31);
    motion_obj_set_move_target((struct FieldObj *)jumper, 4, gravity, obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 1, obj->relX, obj->relY, 0,
                            (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
    slotA = &obj->subA;
    (*slotA)->spriteOfsY = 0;
    slotB = &obj->subB;
    (*slotB)->flags.bits.fixedPriority = 1;
    subB = *slotB;
    subA = *slotA;
    subA->action = 0x56;
    subB->action = 0x56;
    *(u32 *)&obj->flags208 &= 0xFFFE7FFF;
    ((u8 *)obj)[0x20B] |= 0x80;
    set_slot_value(0x2B, -1);
}

extern const struct CountRecord gCountRecordTable[];

/* Pair jump, the second half: the pair's B part (subB) runs its own states (0x51 to 0x57, and the
   counts of 5 to 12 for the landing and the timed actions) while subA follows it. 0x55 carries
   subB along with subA's movement and runs the stage that matches its frame; 0x54 and 0x57
   end the jump and reset both parts. */
void pair_b_state_step(struct Room *obj)
{
    struct FieldObj **slotB;

    switch ((s16)obj->subB->action)
    {
    case 0x51:
    case 0x52:
    case 0x53:
    case 0x54:
    case 0x56:
    case 0x57:
    {
        struct FieldObj **slot = &obj->subB;

        motion_obj_step_motion((struct FieldObj *)(*slot));
        advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)obj->entries);
        break;
    }
    case 0x55:
    {
        u32 idx = (*obj->keys & 0xF0) >> 4;
        u8 dir = gNibbleDirTable[idx];

        if (dir != 0xFF)
            obj->subB->heading = dir;
        break;
    }
    }

    {
        struct FieldObj **slotA = &obj->subA;
        struct FieldObj *subA;
        struct PairVtSlot *entry;

        pair_call_entry_routine(obj, *slotA);
        obj_advance_motion((struct FieldObj *)(*slotA));
        subA = *slotA;
        entry = &((struct PairVtbl *)((u8 *)subA->klass))->step68;
        entry->fn((u8 *)subA + entry->offset);
        update_linked_pos((*slotA), obj->entries, 0, 0);
    }

    switch ((s16)obj->subB->action)
    {
    case 5:
    {
        struct FieldObj **slotB2;
        struct FieldObj *subB;
        struct FieldObj *subB2;
        struct PairSprite *sprite;
        u32 group;
        u32 kind;
        u32 record;

        slotB2 = &obj->subB;
        if (find_obj_contact((struct TileObj *)(*slotB2), 0, (struct TileObj **)obj->entries,
                             obj->entryCount) == 0)
        {
            if (probe_obj_cells((struct TileObj *)(*slotB2), 0) != 0)
                (*slotB2)->action = (((struct PairSprite *)(*slotB2)->sprite)->unk23 == 3) ? 6 : 7;
        }
        else
        {
            (*slotB2)->action = (((struct PairSprite *)(*slotB2)->sprite)->unk23 == 3) ? 8 : 9;
        }
        slotB = &obj->subB;
        subB = *slotB;
        if (((struct PairSprite *)subB->sprite)->flags12.byte & 8)
            subB->action = 7;
        subB2 = *slotB;
        if ((s16)subB2->action == 5)
            break;
        sprite = ((struct PairSprite *)subB2->sprite);
        group = sprite->byte21;
        kind = sprite->unk23;
        record = group + 5;
        if (kind == 3)
            record += 5;
        obj_load_record((struct Sprite *)sprite, record, 0, NULL, 0);
        (*slotB)->u.bro.counter = 20;
        break;
    }
    case 6:
    case 7:
    case 8:
    case 9:
    {
        struct FieldObj *subB;
        s8 *count;

        slotB = &obj->subB;
        subB = *slotB;
        if ((s16)subB->action > 7)
            subB->action -= 2;
        count = &(*slotB)->u.bro.counter;
        if (*count == 0)
            break;
        if (--*count != 0)
            break;
        obj_start_state((*slotB));
        (*slotB)->action = 0x55;
        ((struct ByteBit6 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
        break;
    }
    case 10:
    {
        s8 *count;
        u16 *keys;
        struct FieldObj *subB;

        count = &obj->subB->u.bro.counter;
        if (*count <= 0x3B)
        {
            const struct CountRecord *rec;
            u32 i;

            (*count)++;
            rec = gCountRecordTable;
            for (i = 0; i < 4; i++, rec++)
            {
                if (rec->count == obj->subB->u.bro.counter)
                {
                    obj_load_record((struct Sprite *)((struct PairSprite *)obj->subB->u.bro.attached),
                                    rec->record, 0, NULL, 0);
                    if (obj->subB->u.bro.counter == 0x3B)
                    {
                        sound_stop_song(obj->subB->index == 0 ? 0x157 : 0x87);
                        set_slot_value(obj->subB->index == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        keys = obj->keys;
        slotB = &obj->subB;
        if (*keys & ((struct PairFrames *)((u8 *)(*slotB)->u.bro.slot))->keys)
            break;
        subB = *slotB;
        if (subB->u.bro.counter <= 0x3B)
        {
            obj_enter_stage3_unlink((struct FieldObj *)subB);
            (*slotB)->action = 0x55;
            ((struct ByteBit6 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
            break;
        }
        sound_stop_song(subB->index == 0 ? 0x158 : 0x156);
        (*slotB)->action = 0xB;
        ((struct PairVtbl *)((u8 *)(*slotB)->klass))
            ->step38.fn((u8 *)*slotB + ((struct PairVtbl *)((u8 *)(*slotB)->klass))->step38.offset, 1);
        ((struct PairSprite *)(*slotB)->sprite)->flags12.bits.mode = 1;
        set_slot_value((*slotB)->index == 0 ? 0x9C : 0x9A, -1);
        break;
    }
    case 11:
    {
        struct FieldObj **slotB2;
        struct FieldObj *subB;

        slotB = &obj->subB;
        subB = *slotB;
        if (!(((struct PairSprite *)subB->sprite)->flags12.byte & 8))
            break;
        if (find_obj_contact((struct TileObj *)subB, 1, (struct TileObj **)obj->entries, obj->entryCount) !=
                0 ||
            probe_obj_cells((struct TileObj *)(*slotB), 1) != 0)
            (*slotB)->u.bro.counter = 5;
        else
            (*slotB)->u.bro.counter = 0x28;
        slotB2 = &obj->subB;
        ((struct Lo3Bits *)&(*slotB2)->flags.bytes.b214)->lo3 = 0;
        (*slotB2)->action = 0xC;
        obj_load_record((struct Sprite *)((struct PairSprite *)(*slotB2)->u.bro.attached), 5, 0, NULL, 0);
        ((struct PairSprite *)(*slotB2)->u.bro.attached)->flags12.bits.mode = 1;
        break;
    }
    case 12:
    {
        struct PairSprite *sprite;
        s8 *count;

        sprite = ((struct PairSprite *)obj->subB->u.bro.attached);
        if (sprite->byte21 == 5 && (sprite->flags12.byte & 8))
            obj_load_record((struct Sprite *)sprite, 6, 0, NULL, 0);
        slotB = &obj->subB;
        count = &(*slotB)->u.bro.counter;
        if (*count == 0)
            break;
        if (--*count != 0)
            break;
        obj_enter_stage3_unlink((struct FieldObj *)(*slotB));
        (*slotB)->action = 0x55;
        ((struct ByteBit6 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
        break;
    }
    }

    {
        struct FieldObj **slotB3 = &obj->subB;
        struct FieldObj *subB;
        struct PairVtSlot *entry;

        pair_call_entry_routine(obj, *slotB3);
        obj_advance_motion((struct FieldObj *)(*slotB3));
        subB = *slotB3;
        entry = &((struct PairVtbl *)((u8 *)subB->klass))->step68;
        entry->fn((u8 *)subB + entry->offset);
        update_linked_pos((*slotB3), obj->entries, 0, 0);

        switch ((s16)(*slotB3)->action)
        {
        case 0x51:
        {
            struct FieldObj **slot;
            struct FieldObj *part;

            slot = &obj->subB;
            part = *slot;
            if (part->speedZ < 0)
            {
                obj->subA->action = 0x52;
                part->action = 0x52;
            }
            part = *slot;
            if ((((struct Input24Half *)(struct DirByte *)&part->touch)->b7 & 1) ||
                (((struct Input24Bits *)(struct DirByte *)&part->touch)->b15 & 1))
            {
                obj->subA->action = 0x54;
                part->action = 0x54;
                obj_finish_move_step((struct FieldObj *)(*slot));
            }
            else if (*(u16 *)(struct DirByte *)&part->touch & 0x7878)
            {
                obj->subA->action = 0x53;
                part->action = 0x53;
                obj_finish_move_step((struct FieldObj *)(*slot));
            }
            break;
        }
        case 0x52:
        {
            struct FieldObj **slotB2;
            struct FieldObj *jumper;
            struct FieldObj *subA;
            struct FieldObj *part;

            slotB2 = &obj->subB;
            jumper = *slotB2;
            if (jumper->posZ + jumper->zOffset <= obj->subA->posZ + obj->subA->zOffset + 0x1600)
                jumper->zOffset = obj->subA->posZ + obj->subA->zOffset + 0x1600 - jumper->posZ;
            if (obj_flags_2b5_07_set((struct FieldObj *)(*slotB2)) != 0)
                break;
            obj_reset_move_state((struct FieldObj *)(*slotB2));
            (*slotB2)->zOffset = obj->subA->zOffset + 0x1700;
            ((u8 *)obj)[0x20B] &= 0x7F;
            (*slotB2)->flags.bits.fixedPriority = 0;
            *(u32 *)&obj->flags208 = (*(u32 *)&obj->flags208 & 0xFFFE7FFF) | 0x10000;
            part = *slotB2;
            subA = obj->subA;
            subA->action = 0x55;
            part->action = 0x55;
            break;
        }
        case 0x55:
        {
            struct FieldObj *part;

            obj->subB->posX += obj->subA->posX - obj->subA->prev.posX;
            obj->subB->posY += obj->subA->posY - obj->subA->prev.posY;
            obj->subB->posZ += obj->subA->posZ - obj->subA->prev.posZ;
            obj->subB->zOffset += obj->subA->zOffset - obj->subA->prev.zOffset;
            if (obj->phase12A != 2)
                break;
            if (obj_test_mode(obj, 0))
                reset_slot_50(obj);
            if (!obj_test_mode(obj, 1))
                break;
            part = obj->subB;
            switch (((struct PairFrames *)((u8 *)part->u.bro.slot))->frame)
            {
            case 1:
                obj_enter_stage4_slot((struct FieldObj *)part, (obj->flagsFB >> 2) & 1);
                ((struct ByteBit6 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 1;
                break;
            case 2:
                obj_enter_stage4_aux((struct FieldObj *)part);
                ((struct ByteBit6 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 1;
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
            struct FieldObj *part = obj->subB;

            if (part->speedZ < 0)
            {
                part->action++;
                obj->subA->action++;
            }
        }
        case 0x54:
        case 0x57:
        {
            u8 *state;
            struct FieldObj **slotB4;
            struct FieldObj **slotA2;
            struct PairFrames *framesA;
            struct PairFrames *framesB;
            struct FieldObj *part;
            struct FieldObj *subA;
            struct FieldObj *subB1;
            struct FieldObj *subA2;
            struct FieldObj *subB2;
            struct FieldObj *subA3;
            struct FieldObj *subB3;

            state = &obj->state246.byte;
            if (!(*state & 2))
            {
                if (obj_compare_depth((struct FieldObj *)obj->subB, (struct FieldObj *)obj->subA) != 0)
                {
                    obj->subB->posX = obj->subB->prev.posX;
                    obj->subB->posY = obj->subB->prev.posY;
                    obj->subB->posZ = obj->subB->prev.posZ;
                    obj->subB->zOffset = obj->subB->prev.zOffset;
                    obj_finish_move_step((struct FieldObj *)obj->subB);
                    ((struct Bits1 *)state)->b1 = 1;
                }
            }
            slotB4 = &obj->subB;
            part = *slotB4;
            if (part->zOffset > 0 && part->prev.standingOn == -1)
                break;
            obj_finish_move_step((struct FieldObj *)part);
            obj_reset_move_state((struct FieldObj *)(*slotB4));
            framesB = (struct PairFrames *)((u8 *)(*slotB4)->u.bro.slot);
            slotA2 = &obj->subA;
            framesA = (struct PairFrames *)((u8 *)(*slotA2)->u.bro.slot);
            framesA->count = 9;
            framesB->count = 9;
            subB1 = *slotB4;
            subA = *slotA2;
            subA->action = 0;
            subB1->action = 0;
            subB2 = *slotB4;
            subA2 = *slotA2;
            ((struct HalfBit3 *)&subA2->u.bro.flags.bytes.b358)->bit3 = 0;
            ((struct HalfBit3 *)&subB2->u.bro.flags.bytes.b358)->bit3 = 0;
            subB3 = *slotB4;
            subA3 = *slotA2;
            ((struct HalfBit6 *)&subA3->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct HalfBit6 *)&subB3->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct Lo3Bits *)&(*slotB4)->flags.bytes.b214)->lo3 = 3;
            obj_set_id((struct FieldObj *)(*slotA2), 0x1046);
            ((u8 *)obj)[0x20B] &= 0x7F;
            pair_turn_and_sample(obj, 0);
            if (((u8 *)obj)[0x20A] & 2)
                pair_part_start_move(obj, *slotA2);
            else
                advance_anim_frame(obj, (*slotB4), 1, 0);
            break;
        }
        }
    }
}
