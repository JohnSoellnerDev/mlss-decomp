/* Frame-4 step of the pair and the start of its state 0x3B. */

#include "global.h"
#include "struct/room.h"
#include "struct/bit5_bits.h"
#include "struct/bit1_bits.h"
#include "struct/bit3_bits.h"
#include "struct/bit6_bits.h"
#include "struct/bit4_bits.h"
#include "struct/pair_sprite.h"
#include "struct/pair_vt_slot.h"
#include "struct/bit0_bits.h"
#include "struct/bits45.h"
#include "struct/pair_vtbl.h"
#include "struct/vt_slot.h"
#include "structs.h"
#include "field/pair_steps.h"
#include "hero/hero_follow.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "scene/entity_update.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "struct/hit_entry.h"
#include "field/pair_frame4_step.h"
#include "struct/sys.h"
#include "globals.h"
#include "struct/field_obj.h"

/* bits 15-17 of the word at +0x20C of a sub object: its move mode */
struct Sub20CBits
{
    u32 lo15 : 15;
    u32 mode : 3;
    u32 rest : 14;
};

static inline struct Sub20CBits *sub_bits20c(struct FieldObj *sub)
{
    return (struct Sub20CBits *)&((u8 *)&sub->defaultRecord)[0x20C - 0x55];
}

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* Room.flagsFB bit 2: half gravity, slower jumps */
#define PAIR_SLOW_JUMP 4
/* the gravity of a pair jump, halved by PAIR_SLOW_JUMP */
#define PAIR_JUMP_GRAVITY 0xEE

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

void pair_frame4_step(struct Room *obj)
{
    u32 pad;

    switch ((s16)obj->subB->action)
    {
    case 0x1D:
    case 0x1E:
    case 0x1F:
    case 0x20:
    case 0x25:
    case 0x26:
        motion_obj_step_motion((struct FieldObj *)obj->subB);
        advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)obj->entries);
        if (obj->flags20A & 2)
        {
            motion_obj_step_motion((struct FieldObj *)obj->subB);
            advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)obj->entries);
        }
        break;
    case 0x21:
    {
        u8 dir;

        pad = (*obj->keys & 0xF0) >> 4;
        dir = gNibbleDirTable[pad];
        if (dir == 0xFF)
            break;
        obj->subA->heading = dir;
        obj->state246.bits.hi3 = dir >> 5;
        break;
    }
    case 0x22:
        obj->subA->zOffset += 0x200;
        break;
    case 0x23:
        obj->count251--;
        follow_obj_move_step((struct FollowObj *)obj, obj->keys);
        child_forward_obj_step_motion(obj->subA, (struct CtObj **)obj->entries);
        if (obj->subA->speedX != 0 || obj->subA->speedY != 0)
            obj->state246.bits.hi3 = obj->subA->heading >> 5;
        break;
    case 0x24:
        motion_obj_step_motion((struct FieldObj *)obj->subA);
        break;
    case 0x27:
        advance_obj_motion((struct FieldObj *)obj->subA, (struct ShapeRef **)obj->entries);
        break;
    case 0x29:
        obj->count251--;
    case 0x28:
        pad = (*obj->keys & 0xF0) >> 4;
        if (gTileCodeOffsets[pad * 2] != 0 || gTileCodeOffsets[pad * 2 + 1] != 0)
        {
            struct FieldObj *subB;

            obj->field258 = pad;
            subB = obj->subB;
            ((struct Bit6Bits *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct Bit6Bits *)&subB->u.bro.touch.bytes.b351)->bit6 = 0;
        }
        if ((s16)obj->subB->action == 0x29)
        {
            obj->subA->speedX = obj->subA->moveSpeed * gTileCodeOffsets[obj->field258 * 2] / 256;
            obj->subA->speedY = obj->subA->moveSpeed * gTileCodeOffsets[obj->field258 * 2 + 1] / 256;
            child_forward_obj_step_motion(obj->subA, (struct CtObj **)obj->entries);
        }
        break;
    case 0x2A:
        advance_obj_motion((struct FieldObj *)obj->subA, (struct ShapeRef **)obj->entries);
        break;
    case 0x2C:
        follow_obj_move_step((struct FollowObj *)obj, obj->keys);
        child_forward_obj_step_motion(obj->subA, (struct CtObj **)obj->entries);
        if (obj->subA->speedX != 0 || obj->subA->speedY != 0)
            obj->state246.bits.hi3 = obj->subA->heading >> 5;
        break;
    }

    pair_call_entry_routine(obj, obj->subA);
    obj_advance_motion((struct FieldObj *)obj->subA);
    {
        struct FieldObj *sub = obj->subA;
        struct PairVtSlot *entry = &((struct PairVtbl *)((u8 *)sub->klass))->step68;

        entry->fn((u8 *)sub + entry->offset);
    }
    if ((s16)obj->subA->action != 0x22)
        update_linked_pos(obj->subA, obj->entries, 0, 0);

    if ((obj->subB->action >= 0x21 && obj->subB->action <= 0x24) ||
        (obj->subB->action >= 0x27 && obj->subB->action <= 0x29) ||
        (obj->subB->action >= 0x2A && obj->subB->action <= 0x2C))
    {
        if ((s16)obj->subB->action > 0x21)
        {
            if (--obj->field252 == 0)
            {
                obj->subA->touch.bits.dir++;
                if ((s16)obj->subB->action > 0x29)
                {
                    obj->field252 = 2;
                }
                else
                {
                    obj->field252 = (s16)obj->subA->action > 0x27 ? 1 : 2;
                    obj->field252 <<= ((u32)obj->flagsFB << 29) >> 31;
                }
            }
        }
        obj->subB->touch.bits.onUpperFloor = obj->subA->touch.bits.onUpperFloor;
        obj->subB->heading = obj->subA->heading;
        obj->subB->touch.bits.dir = obj->subA->touch.bits.dir;
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
        obj->subB->posZ = obj->subA->posZ;
        obj->subB->zOffset = obj->subA->zOffset + 0x2000;
        obj->subB->cellX = ((u32)obj->subA->cellX);
        obj->subB->cellY = ((u32)obj->subA->cellY);
    }
    else
    {
        pair_call_entry_routine(obj, obj->subB);
        obj_advance_motion((struct FieldObj *)obj->subB);
        {
            struct FieldObj *sub = obj->subB;
            struct PairVtSlot *entry = &((struct PairVtbl *)((u8 *)sub->klass))->step68;

            entry->fn((u8 *)sub + entry->offset);
        }
        update_linked_pos(obj->subB, obj->entries, 0, 0);
    }

    switch ((s16)obj->subB->action)
    {
    case 0x1D:
        if (obj->subB->speedZ < 0)
        {
            struct FieldObj *sub = obj->subB;

            if (((((u32) * (u16 *)(struct DirByte *)&sub->touch) << 23) >> 30) & 1 ||
                ((*(u32 *)(struct DirByte *)&sub->touch << 15) >> 30) & 1)
            {
                u16 frames;

                obj->subA->action = 0x20;
                sub->action = 0x20;
                frames = obj->subB->moveTime;
                obj_finish_move_step((struct FieldObj *)obj->subB);
                contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY,
                                        0, frames);
                ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 2;
            }
            else
            {
                obj->subA->action = 0x1E;
                sub->action = 0x1E;
            }
        }
        if ((s16)obj->subB->action == 0x20)
            break;
        if ((*(u16 *)(struct DirByte *)&obj->subB->touch & 0x7878) == 0)
            break;
        {
            struct FieldObj *subB = obj->subB;

            obj->subA->action = 0x1F;
            subB->action = 0x1F;
        }
        obj_finish_move_step((struct FieldObj *)obj->subB);
        break;
    case 0x1E:
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB))
            break;
        sub_bits20c(obj->subB)->mode = 0;
        {
            struct FieldObj *subB = obj->subB;

            obj->subA->action = 0x21;
            subB->action = 0x21;
        }
        break;
    case 0x21:
        if ((obj->flags20A & 2) || obj_test_mode(obj, 0))
        {
            motion_obj_set_move_target((struct FieldObj *)obj->subB, 4,
                                       PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
            contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                                    (obj->flagsFB & PAIR_SLOW_JUMP) ? 0xE : 8);
            sub_bits20c(obj->subB)->mode = 1;
            ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 2;
            obj->subA->heading = *(u8 *)(struct DirByte *)&obj->subA->touch << 5;
            ((struct StateLo3 *)&obj->subA->flags.bytes.b214)->lo3 = 3;
            obj->subB->linkIndex = obj->subA->linkIndex;
            {
                struct FieldObj *subB = obj->subB;

                obj->subA->action = 0x25;
                subB->action = 0x25;
            }
            set_slot_value(0x2B, -1);
        }
        else if (obj_test_mode(obj, 1))
        {
            obj->field252 = 2 << (((u32)obj->flagsFB << 29) >> 31);
            obj->field254 = obj->subA->posZ + obj->subA->zOffset + 0xC00;
            obj->subA->flags.bits.unk20D_6 = 0;
            {
                struct FieldObj *subB = obj->subB;

                ((struct Bit3Bits *)&obj->subA->u.bro.touch.bytes.b353)->bit3 = 0;
                ((struct Bit3Bits *)&subB->u.bro.touch.bytes.b353)->bit3 = 0;
            }
            {
                struct FieldObj *subB = obj->subB;

                ((struct Bits45 *)&obj->subA->u.bro.touch.bytes.b353)->b45 = 0;
                ((struct Bits45 *)&subB->u.bro.touch.bytes.b353)->b45 = 0;
            }
            {
                struct FieldObj *subB = obj->subB;

                ((struct StateLo3 *)&obj->subA->flags.bytes.b214)->lo3 = 2;
                ((struct StateLo3 *)&subB->flags.bytes.b214)->lo3 = 2;
            }
            {
                struct FieldObj *subB = obj->subB;

                obj->subA->action = 0x22;
                subB->action = 0x22;
            }
            set_slot_value(0x5D, -1);
        }
        break;
    case 0x22:
    {
        struct FieldObj *subA = obj->subA;
        s32 z = subA->posZ;

        if (z + subA->zOffset < obj->field254)
            break;
        subA->zOffset = obj->field254 - z;
        obj->count251 = 0x30 << (((u32)obj->flagsFB << 29) >> 31);
        {
            struct FieldObj *subB = obj->subB;

            ((struct Bit6Bits *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct Bit6Bits *)&subB->u.bro.touch.bytes.b351)->bit6 = 0;
        }
        obj->subA->jumpStartZ = obj->subA->posZ;
        obj->subA->jumpStartOffset = obj->subA->zOffset;
        obj->subA->moveSpeed = 0x200 >> (((u32)obj->flagsFB << 29) >> 31);
        obj->subA->boxHeight = obj->subA->boxHeight + obj->subB->boxHeight - 0x800;
        obj->subA->tileBoxHeight = obj->subA->tileBoxHeight + obj->subB->tileBoxHeight - 0x800;
        {
            struct FieldObj *subB = obj->subB;

            obj->subA->action = 0x23;
            subB->action = 0x23;
        }
        break;
    }
    case 0x29:
        if ((obj->subA->u.bro.contact.byte & 0x7F) == 0x7F)
        {
            obj->subB->flags.bits.autoPriority = 1;
            obj->subA->flags.bits.autoPriority = 1;
        }
    case 0x23:
        if ((obj->flags20A & 2) == 0 && (s8)obj->count251 != 0)
            break;
        obj->subA->flags.bits.unk20D_6 = 1;
        obj->subA->moveSpeed = obj->move100;
        {
            struct FieldObj *subB = obj->subB;

            ((struct Bit6Bits *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 1;
            ((struct Bit6Bits *)&subB->u.bro.touch.bytes.b351)->bit6 = 1;
        }
        {
            struct FieldObj *subB = obj->subB;

            obj->subA->action = 0x24;
            subB->action = 0x24;
        }
        break;
    case 0x24:
    case 0x2C:
    {
        struct FieldObj *sub;
        s32 x;
        s32 y;
        s32 baseY;
        s32 vy;
        u32 dir;

        if (obj->subA->jumpFrame != -1)
            break;
        if (obj->subA->standingOn != -1 &&
            (((struct FieldObj *)obj->entries[obj->subA->standingOn])->flags.bytes.b20E & 0x38) == 0x18)
            break;
        {
            struct FieldObj *subB = obj->subB;

            subB->touch.bits.dir = obj->subA->touch.bits.dir = obj->state246.bits.hi3;
        }
        {
            struct FieldObj *subB = obj->subB;

            subB->heading = obj->subA->heading = obj->state246.bits.hi3 << 5;
        }
        update_facing_bits(obj->subA);
        sub = obj->subB;
        x = sub->posX / 0x100 + gDirVectors[(dir = sub->touch.bits.dir, dir ^= 4) * 2] / 16;
        vy = gDirVectors[dir * 2 + 1];
        baseY = sub->posY / 0x100;
        if (obj->subA->u.bro.touch.bytes.b353 & 0x30)
            y = baseY + vy / 32;
        else
            y = baseY + vy / 16;
        motion_obj_set_move_target((struct FieldObj *)obj->subB, 4,
                                   PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, x, y, 0,
                                (obj->flagsFB & PAIR_SLOW_JUMP) ? 0xE : 8);
        sub_bits20c(obj->subB)->mode = 1;
        {
            struct FieldObj *subB = obj->subB;

            ((struct Bit3Bits *)&obj->subA->u.bro.touch.bytes.b353)->bit3 = 1;
            ((struct Bit3Bits *)&subB->u.bro.touch.bytes.b353)->bit3 = 1;
        }
        obj->subB->speedX = obj->subB->speedY = 0;
        obj->subA->speedX = obj->subA->speedY = 0;
        obj->subA->boxHeight = obj->subA->boxHeight - obj->subB->boxHeight + 0x800;
        obj->subA->tileBoxHeight = obj->subA->tileBoxHeight - obj->subB->tileBoxHeight + 0x800;
        obj->subA->heading = *(u8 *)(struct DirByte *)&obj->subA->touch << 5;
        ((struct StateLo3 *)&obj->subA->flags.bytes.b214)->lo3 = 3;
        obj->subB->linkIndex = obj->subA->linkIndex;
        {
            struct FieldObj *subB = obj->subB;

            obj->subA->action = 0x25;
            subB->action = 0x25;
        }
        set_slot_value(0x2B, -1);
        break;
    }
    case 0x1F:
        if (obj->subB->speedZ < 0)
        {
            obj_finish_move_step((struct FieldObj *)obj->subB);
            contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                                    (obj->flagsFB & PAIR_SLOW_JUMP) ? 0xE : 8);
            ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 2;
        }
    case 0x25:
        if (obj->subB->speedZ < 0)
        {
            obj->subB->action++;
            obj->subA->action++;
        }
    case 0x20:
    case 0x26:
    {
        u8 turn;
        u32 zero;

        if (!obj->state246.bits.bit1 &&
            obj_compare_depth((struct FieldObj *)obj->subB, (struct FieldObj *)obj->subA))
        {
            obj->subB->posX = obj->subB->prev.posX & ~0xFF;
            obj->subB->posY = obj->subB->prev.posY & ~0xFF;
            obj->subB->zOffset += obj->subB->posZ;
            obj->subB->posZ = obj->subB->prev.posZ;
            obj->subB->zOffset -= obj->subB->posZ;
            obj_finish_move_step((struct FieldObj *)obj->subB);
            obj->subB->linkIndex = ((u8)obj->subB->u.bro.prevLinkIndex);
            obj->state246.bits.bit1 = 1;
        }
        if (obj->subB->jumpFrame != -1)
            break;
        turn = 0;
        if ((s16)obj->subB->action == 0x26)
            turn = 1;
        *((u8 *)obj->subB->u.bro.slot) = *((u8 *)obj->subA->u.bro.slot) = zero = 0;
        obj->subB->action = obj->subA->action = zero;
        {
            struct FieldObj *subB = obj->subB;

            ((struct Bit3Bits *)&obj->subA->u.bro.flags.bytes.b358)->bit3 = 0;
            ((struct Bit3Bits *)&subB->u.bro.flags.bytes.b358)->bit3 = 0;
        }
        {
            struct FieldObj *subB = obj->subB;

            ((struct Bit6Bits *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct Bit6Bits *)&subB->u.bro.touch.bytes.b351)->bit6 = 0;
        }
        ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 3;
        obj_finish_move_step((struct FieldObj *)obj->subB);
        obj->subB->heading = *(u8 *)(struct DirByte *)&obj->subB->touch << 5;
        ((struct Bit7Bits *)&obj->flags20B)->bit7 = 0;
        if (turn)
            pair_turn_and_sample(obj, 0);
        break;
    }
    case 0x27:
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subA))
            break;
        {
            struct FieldObj *subB = obj->subB;

            obj->subA->action = 0x28;
            subB->action = 0x28;
        }
        obj->count251 = 0x14;
        obj->field252 = 1;
        break;
    case 0x28:
    {
        struct Sys *sys = &gSys;

        if ((sys->keys[0].pressed & 0xF0) == 0)
            break;
        {
            struct FieldObj *subB = obj->subB;

            obj->subA->action = 0x29;
            subB->action = 0x29;
        }
        obj->subA->moveSpeed = 0x300 >> (((u32)obj->flagsFB << 29) >> 31);
        obj->count251 = 0x40;
        sound_stop_song(0x8E);
        set_slot_value(0x5D, -1);
        break;
    }
    case 0x2A:
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subA))
            break;
        {
            struct FieldObj *subB = obj->subB;

            obj->subA->action = 0x2B;
            subB->action = 0x2B;
        }
        obj->timer26E = 8;
        obj->speed25A = 0x80;
        break;
    case 0x2B:
        obj->subA->zOffset += obj->speed25A;
        if (obj->subA->posZ + obj->subA->zOffset >= obj->field254)
        {
            {
                struct FieldObj *subB = obj->subB;

                obj->subA->action = 0x2C;
                subB->action = 0x2C;
            }
            obj->subA->flags.bits.unk20D_6 = 1;
            ((struct FieldObj *)obj->entries[obj->field25C])->flags.bits.autoPriority = 1;
            ((struct Bit0Bits *)&((struct FieldObj *)obj->entries[obj->field25C])->flags.bytes.b217)->bit0 =
                1;
            obj->subB->flags.bits.autoPriority = 1;
            obj->subA->flags.bits.autoPriority = 1;
            obj_init_motion((struct FieldObj *)obj->subA, 0x11A, 10, -1);
            {
                struct FieldObj *subB = obj->subB;

                ((struct Bit6Bits *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
                ((struct Bit6Bits *)&subB->u.bro.touch.bytes.b351)->bit6 = 0;
            }
            break;
        }
        if (obj->speed25A > 0x1FF)
            break;
        if (--obj->timer26E != 0)
            break;
        switch (obj->speed25A)
        {
        case 0x80:
            obj->speed25A = 0x100;
            break;
        case 0x100:
            obj->speed25A = 0x200;
            break;
        }
        obj->timer26E = 8;
        break;
    }
}

/*
 * A and B start state 0x3B: both step their animation, take frame 6 and state 0x3B; B gets object
 * id 0x1025 and a move target of height 0x10 (speed 0xEE, halved when flagFB bit 2 is set), A's
 * frame byte 0x10 moves to 0x12, slot 0x3C is set and field272 becomes 10 (20 with flagFB bit 2).
 */
void pair_start_state_3b(struct Room *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);
    {
        u8 *framesB = (u8 *)obj->subB->u.bro.slot;
        *((u8 *)obj->subA->u.bro.slot) = 6;
        *framesB = 6;
    }
    {
        struct FieldObj *subB = obj->subB;
        obj->subA->action = 0x3B;
        subB->action = 0x3B;
    }
    {
        struct FieldObj *subB = obj->subB;
        ((struct Bit6Bits *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 1;
        ((struct Bit6Bits *)&subB->u.bro.touch.bytes.b351)->bit6 = 1;
    }
    {
        struct FieldObj *subB = obj->subB;
        ((struct Bit3Bits *)&obj->subA->u.bro.flags.bytes.b358)->bit3 = 1;
        ((struct Bit3Bits *)&subB->u.bro.flags.bytes.b358)->bit3 = 1;
    }
    /* A's flags */
    ((struct Bit4Bits *)&obj->subA->u.bro.flags.bytes.b35B)->bit4 = 1;
    obj->subA->flags.bits.airborne = 1;
    obj->subA->flags.bits.unk210_1 = 0;
    obj->subA->flags.bits.passesLedges = 0;
    /* B's flags */
    ((struct Bit6Bits *)&obj->subB->flags.bytes.b212)->bit6 = 1;
    obj->subB->flags.bits.airborne = 1;
    obj->subB->u.bro.flags.bits.onTileCorners = 1;
    /* the pair's flags */
    ((struct Bit0Bits *)&obj->flags208)->bit0 = 0;
    ((struct Bit7Bits *)&obj->flags20B)->bit7 = 1;
    /* B starts its move */
    ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)obj->subB, 0x1025);
    motion_obj_set_move_target((struct FieldObj *)obj->subB, 0x10, 0xEE >> (((u32)obj->flagsFB << 29) >> 31),
                               obj->move100);
    ((struct PairSprite *)obj->subB->sprite)->flags12.bits.mode = 1;
    ((u8 *)obj->subA->u.bro.slot)[0x12] = ((u8 *)obj->subA->u.bro.slot)[0x10];
    ((u8 *)obj->subA->u.bro.slot)[0x10] = 0;
    obj->state246.bits.mode = 3;
    set_slot_value(0x3C, -1);
    obj->timer272 = (obj->flagsFB & 4) == 0 ? 0xA : 0x14;
}
