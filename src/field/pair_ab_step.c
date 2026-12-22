/* Pair starts for states 0x59 and 0x65 and the B-part step for states 0x59 to 0x6A. */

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
#include "struct/bit4.h"
#include "struct/pair_vtbl.h"
#include "structs.h"
#include "field/pair_ab_step.h"
#include "field/pair_state_4d_64.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "scene/entity_update.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "struct/pair_aux.h"
#include "struct/cell_attr.h"
#include "scene/scene_obj_state.h"
#include "struct/party.h"
#include "globals.h"
#include "struct/field_obj.h"

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

extern u16 gScaleTable130c[];
extern u16 gScaleTable132c[];
extern s8 gSprite06Offsets[];
extern s8 gPairZoomStepTable[];

/* Room.flagsFB bit 2: half gravity, slower jumps */
#define PAIR_SLOW_JUMP 4
/* the gravity of a pair jump, halved by PAIR_SLOW_JUMP */
#define PAIR_JUMP_GRAVITY 0xEE
/* the partner's zoom steps while the mover is lifted (17 entries at 0x083A0E89) */
#define ZOOM_STEPS (gPairZoomStepTable + 1)

/* Facing, slot shift and animation step for A at the start of a pair state. */
static inline void pair_start_anim(struct Room *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    obj_shift_state_slots(obj->subA);
    advance_anim_frame(obj, obj->subA, 0, 0);
}

/*
 * A and B start state 0x59, or 0x5C when the pair action is 2 (then the other part's helper sprite
 * is unlinked when it still shows kind 0x54). When A belongs to group 0, A stays and B jumps (and
 * the pair takes its facing and animation step first), otherwise B stays and A jumps. The jumping
 * part takes object id 0x103F, turns half around in group 1 and jumps 16 pixels; both frame bytes
 * become 0x0B, +0x272 gets the step delay and the pair action becomes 2.
 */
void pair_ab_jump_start(struct Room *obj)
{
    struct FieldObj *a;
    struct FieldObj *other;
    struct FieldObj *mover;

    a = obj->subA;
    if (a->index == 0)
    {
        other = a;
        mover = obj->subB;
        pair_start_anim(obj);
    }
    else
    {
        other = obj->subB;
        mover = a;
    }
    if (obj->state246.bits.mode == 2)
    {
        struct PairAux *aux;

        other->action = 0x5C;
        mover->action = 0x5C;
        aux = (struct PairAux *)((struct PairSprite *)other->u.bro.attached);
        if (!(aux->flags12 & 0x20) && aux->kind16 == 0x54)
            unlink_d54((struct Sprite *)aux);
        obj->timer272 = !(obj->flagsFB & PAIR_SLOW_JUMP) ? 0x1E : 0x14;
    }
    else
    {
        other->action = 0x59;
        mover->action = 0x59;
        obj->timer272 = !(obj->flagsFB & PAIR_SLOW_JUMP) ? 0xA : 0x14;
    }
    {
        struct PairFrames *fm = (struct PairFrames *)((u8 *)mover->u.bro.slot);
        ((struct PairFrames *)((u8 *)other->u.bro.slot))->count = 0xB;
        fm->count = 0xB;
    }
    ((struct Bit6 *)&other->u.bro.touch.bytes.b351)->bit6 = 1;
    ((struct Bit6 *)&mover->u.bro.touch.bytes.b351)->bit6 = 1;
    ((struct Bit3 *)&other->u.bro.flags.bytes.b358)->bit3 = 1;
    ((struct Bit3 *)&mover->u.bro.flags.bytes.b358)->bit3 = 1;
    mover->flags.bits.airborne = 1;
    mover->u.bro.flags.bits.onTileCorners = 1;
    ((struct Bit6 *)&mover->flags.bytes.b212)->bit6 = 1;
    ((struct Bit0 *)&obj->flags208)->b0 = 0;
    ((struct Bit7 *)&obj->flags20B)->bit7 = 1;
    ((struct StateLo3 *)&mover->flags.bytes.b214)->lo3 = 1;
    if (obj->subA->index == 1)
        mover->touch.bits.dir += 4;
    obj_set_id((struct FieldObj *)mover, 0x103F);
    motion_obj_set_move_target((struct FieldObj *)mover, 16,
                               PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    ((struct PairSprite *)mover->sprite)->flags12.bits.mode = 1;
    ((struct PairSprite *)mover->sprite)->prio20 = (obj->flagsFB >> 3) << (((u32)obj->flags20A << 30) >> 31);
    obj->state246.bits.mode = 2;
    set_slot_value(0x3C, -1);
}

/*
 * A and B start state 0x65 (B jumps over to A): the pair keeps B's pixel spot, B's position is
 * rounded down to whole pixels and saved; when B is within 4 pixels of A on both axes it snaps to
 * A's spot. B then jumps 0x30 pixels plus the height A stands above it (at most the overlap of their
 * tops when their layer bits meet) and moves onto A's spot in MOVE_BY_FRAMES.
 */
void pair_b_jump_to_a_65(struct Room *obj)
{
    s32 limit;
    struct FieldObj *a;
    struct FieldObj *b;
    s32 aTop;
    s32 bTop;
    s32 height;

    pair_start_anim(obj);
    obj->state246.bits.bit1 = 0;
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    obj->subB->posX &= ~0xFF;
    obj->subB->posY &= ~0xFF;
    obj->subB->prev.posX = obj->subB->posX;
    obj->subB->prev.posY = obj->subB->posY;
    if (obj->subB->posX >= obj->subA->posX - 0x400 && obj->subB->posX <= obj->subA->posX + 0x400 &&
        obj->subB->posY >= obj->subA->posY - 0x400 && obj->subB->posY <= obj->subA->posY + 0x400)
    {
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
    }
    {
        struct FieldObj *b = obj->subB;
        obj->subA->action = 0x65;
        b->action = 0x65;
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
    limit = 0x30;
    a = obj->subA;
    aTop = a->posZ + a->zOffset;
    b = obj->subB;
    bTop = b->posZ + b->zOffset;
    if (aTop > bTop && (a->touch.bits.layers & b->touch.bits.layers) != 0)
        limit = aTop - bTop + 0x30;
    height = ((obj->subA->posZ + obj->subA->zOffset) - (obj->subB->posZ + obj->subB->zOffset)) / 0x100 + 0x30;
    if (height > limit)
        height = limit;
    motion_obj_set_move_target((struct FieldObj *)obj->subB, height,
                               (obj->flagsFB & PAIR_SLOW_JUMP) ? 0x35 : 0x6B, obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100,
                            obj->subA->posY / 0x100, 0, (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
    ((struct Bit7 *)&obj->flags20B)->bit7 = 1;
    set_slot_value(0x2B, -1);
}

/*
 * Pair states 0x59 to 0x6A of B. Above 100 (0x65 to 0x6A, B jumps onto A): both parts move and run
 * their method 0x68; 0x65 starts the jump or lands B on A (0x68), 0x68 drops B onto A's spot, 0x66
 * and 0x69 count up once the target is reached, and 0x67/0x6A put B back where it was if it sank
 * below A and return both parts to state 0. The lower states (0x59 to 0x60) run with the part of
 * group 0 staying (partner) and the other one moving (mover): 0x59/0x5A load the throw animation and
 * start the throw, 0x5B lands it, 0x5C to 0x5F zoom the partner's sprite and lift the mover, 0x60
 * lands it; 0x61 to 0x64 go to pair_b_state_4d_64_step. The pair's delay +0x272 ends 0x59/0x5A
 * (slot 0) and 0x5C to 0x5F (slot 0xD6).
 */
void pair_ab_step_59_6a(struct Room *obj)
{
    struct FieldObj *b;

    b = obj->subB;
    if ((s16)b->action > 100)
    {
        switch ((s16)b->action)
        {
        case 0x65:
        case 0x66:
        case 0x67:
        case 0x69:
        case 0x6A:
        {
            struct FieldObj **slotA;

            motion_obj_step_motion((struct FieldObj *)b);
            advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)obj->entries);
            slotA = &obj->subA;
            motion_obj_step_motion((struct FieldObj *)(*slotA));
            if (obj->flags20A & 2)
            {
                motion_obj_step_motion((struct FieldObj *)obj->subB);
                advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)obj->entries);
                motion_obj_step_motion((struct FieldObj *)(*slotA));
            }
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

        {
            struct FieldObj **slotB = &obj->subB;
            struct FieldObj *subB;
            struct PairVtSlot *entry;

            obj_advance_motion((struct FieldObj *)(*slotB));
            pair_call_entry_routine(obj, *slotB);
            subB = *slotB;
            entry = &((struct PairVtbl *)((u8 *)subB->klass))->step68;
            entry->fn((u8 *)subB + entry->offset);
            update_linked_pos((*slotB), obj->entries, 0, 0);

            switch ((s16)(*slotB)->action)
            {
            case 0x65:
            {
                {
                    struct FieldObj **slotB2 = &obj->subB;
                    struct FieldObj *subB2 = *slotB2;

                    if (subB2->speedZ < 0 &&
                        ((((struct Input24Half *)(struct DirByte *)&subB2->touch)->b7 & 1) ||
                         (((struct Input24Bits *)(struct DirByte *)&subB2->touch)->b15 & 1)))
                    {
                        u16 frames;

                        obj->subA->action = 0x67;
                        subB2->action = 0x67;
                        frames = (*slotB2)->moveTime;
                        obj_finish_move_step((struct FieldObj *)(*slotB2));
                        contacts_obj_start_move((struct MoveObj *)(*slotB2), MOVE_BY_FRAMES, 0, obj->pixX,
                                                obj->pixY, 0, frames);
                        obj_set_id((struct FieldObj *)(*slotB2), 0x1002);
                        ((struct StateLo3 *)&(*slotB2)->flags.bytes.b214)->lo3 = 2;
                    }
                }
                {
                    struct FieldObj **slotB2 = &obj->subB;
                    struct FieldObj *subB2 = *slotB2;

                    if ((s16)subB2->action != 0x67 && (*(u16 *)(struct DirByte *)&subB2->touch & 0x7878))
                    {
                        obj->subA->action = 0x66;
                        subB2->action = 0x66;
                        obj_finish_move_step((struct FieldObj *)(*slotB2));
                        obj_set_id((struct FieldObj *)(*slotB2), 0x1002);
                    }
                }
                if (!(obj->flags20A & 2))
                {
                    struct FieldObj **slotA = &obj->subA;
                    s32 idx = (*slotA)->jumpFrame;

                    if (idx == -1 && obj_test_mode(obj, 0))
                    {
                        motion_obj_set_move_target((struct FieldObj *)(*slotA), 0x20, 0x75, obj->move100);
                        set_slot_value(0x2F, idx);
                    }
                }
                {
                    struct FieldObj **slotB2 = &obj->subB;
                    struct FieldObj *subB2 = *slotB2;
                    struct FieldObj **slotA;
                    struct FieldObj *subA2;

                    if ((s16)subB2->action != 0x65)
                        break;
                    slotA = &obj->subA;
                    subA2 = *slotA;
                    if (subA2->jumpFrame != -1 && subB2->jumpFrame != -1 &&
                        subB2->posZ + subB2->zOffset <= subA2->posZ + subA2->zOffset)
                    {
                        s32 height;

                        height = 0x40 - (subB2->zOffset - subA2->jumpStartOffset) / 0x100;
                        subB2->touch.bits.dir = subA2->touch.bits.dir;
                        (*slotB2)->heading = (*slotA)->heading;
                        obj_set_id((struct FieldObj *)(*slotB2), 0x104A);
                        motion_obj_set_move_target((struct FieldObj *)(*slotB2), height,
                                                   (obj->flagsFB & PAIR_SLOW_JUMP) ? 0x30 : 0x61,
                                                   obj->move100);
                        (*slotA)->speedZ = 0;
                        if (gParty->bros[1].hp > 1)
                        {
                            if (gParty->coins < 0x270F)
                                gParty->coins++;
                            gParty->bros[1].hp--;
                            draw_desc_with_offset(obj, *slotA, 1, (u8)1, 0, (u8)0);
                            set_slot_value(0x2C, -1);
                        }
                        else
                        {
                            set_slot_value(0x104, -1);
                        }
                    }
                }
                {
                    struct FieldObj **slotA = &obj->subA;
                    struct FieldObj **slotB2;
                    struct FieldObj *subA2;
                    struct FieldObj *subB2;

                    ((struct PairVtbl *)((u8 *)(*slotA)->klass))
                        ->step38.fn(
                            (u8 *)*slotA + ((struct PairVtbl *)((u8 *)(*slotA)->klass))->step38.offset, 1);
                    subA2 = *slotA;
                    if (subA2->jumpFrame != -1)
                        break;
                    slotB2 = &obj->subB;
                    subB2 = *slotB2;
                    if (subB2->speedZ >= 0)
                        break;
                    if (subB2->posZ + subB2->zOffset > subA2->posZ + subA2->zOffset + subA2->boxHeight)
                        break;
                    obj_set_id((struct FieldObj *)subB2, 0x1002);
                    obj->subB->zOffset =
                        obj->subA->posZ + obj->subA->zOffset + obj->subA->boxHeight - obj->subB->posZ;
                    {
                        struct FieldObj *subB3 = *slotB2;
                        struct FieldObj *subA3 = *slotA;

                        ((struct Bit6 *)&subA3->u.bro.touch.bytes.b351)->bit6 = 1;
                        ((struct Bit6 *)&subB3->u.bro.touch.bytes.b351)->bit6 = 1;
                    }
                    {
                        struct FieldObj *subB3 = *slotB2;
                        struct FieldObj *subA3 = *slotA;

                        subA3->action = 0x68;
                        subB3->action = 0x68;
                    }
                }
                break;
            }
            case 0x68:
            {
                {
                    struct FieldObj **slotB2 = &obj->subB;

                    motion_obj_set_move_target((struct FieldObj *)(*slotB2), 4,
                                               PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
                                               obj->move100);
                    contacts_obj_start_move((struct MoveObj *)(*slotB2), MOVE_BY_FRAMES, 0, obj->pixX,
                                            obj->pixY, 0, (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
                }
                {
                    struct FieldObj **slotB2 = &obj->subB;
                    struct FieldObj *subB2;

                    ((struct Move20CBits *)&(*slotB2)->flags.bytes.b20C)->kind = 1;
                    ((struct StateLo3 *)&(*slotB2)->flags.bytes.b214)->lo3 = 2;
                    subB2 = *slotB2;
                    obj->subA->action = 0x69;
                    subB2->action = 0x69;
                }
                break;
            }
            case 0x66:
            case 0x69:
            {
                struct FieldObj *subB2 = obj->subB;

                if (subB2->speedZ < 0)
                {
                    subB2->action++;
                    obj->subA->action++;
                }
            }
            case 0x67:
            case 0x6A:
            {
                struct FieldObj **slotA;
                struct FieldObj **slotB2;
                struct FieldObj *subA2;
                struct FieldObj *subB2;
                struct FieldObj *subA3;
                struct FieldObj *subB3;
                struct FieldObj *subA4;
                struct FieldObj *subB4;
                u8 *state;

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
                        ((struct Bit1 *)state)->b1 = 1;
                    }
                }
                slotB2 = &obj->subB;
                subB2 = *slotB2;
                if (subB2->zOffset > 0 && subB2->prev.standingOn == -1)
                    break;
                slotA = &obj->subA;
                subA2 = *slotA;
                subA2->action = 0;
                subB2->action = 0;
                subB3 = *slotB2;
                subA3 = *slotA;
                ((struct HalfBit3 *)&subA3->u.bro.flags.bytes.b358)->bit3 = 0;
                ((struct HalfBit3 *)&subB3->u.bro.flags.bytes.b358)->bit3 = 0;
                subB4 = *slotB2;
                subA4 = *slotA;
                ((struct HalfBit6 *)&subA4->u.bro.touch.bytes.b351)->bit6 = 0;
                ((struct HalfBit6 *)&subB4->u.bro.touch.bytes.b351)->bit6 = 0;
                ((struct StateLo3 *)&(*slotB2)->flags.bytes.b214)->lo3 = 3;
                obj_finish_move_step((struct FieldObj *)(*slotB2));
                {
                    struct FieldObj *subB5 = *slotB2;

                    subB5->heading = subB5->touch.bits.dir << 5;
                }
                pair_turn_and_sample(obj, 0);
                obj->flags20B &= 0x7F;
                if (obj->flags20A & 2)
                    pair_ab_jump_start(obj);
                break;
            }
            }
        }
    }
    else
    {
        struct FieldObj *a;
        struct FieldObj *partner;
        struct FieldObj *mover;
        s32 state;

        a = obj->subA;
        if (a->index == 0)
        {
            partner = a;
            mover = b;
        }
        else
        {
            partner = b;
            mover = a;
        }
        pair_call_entry_routine(obj, partner);
        state = (s16)mover->action;
        if (state == 0x5E)
        {
            mover->zOffset += 0x400 << (((u32)obj->flags20A << 30) >> 31);
        }
        else if (state == 0x59 || state == 0x5C || (state == 0x5F && !(mover->flags.bytes.b214 & 7)))
        {
            motion_obj_step_motion((struct FieldObj *)mover);
            if (obj->flags20A & 2)
                motion_obj_step_motion((struct FieldObj *)mover);
            if (!(obj->flags209 & 0x40) && mover->posZ + mover->zOffset < partner->posZ + partner->zOffset)
                mover->zOffset = partner->posZ + partner->zOffset - mover->posZ;
        }
        pair_call_entry_routine(obj, mover);

        switch ((s16)obj->subB->action)
        {
        case 0x59:
        {
            struct FieldObj **slotB;
            struct FieldObj **slotA;
            struct FieldObj *subB;
            struct FieldObj *subA;
            struct PairSprite *sprite;
            s8 *link;

            slotB = &obj->subB;
            subB = *slotB;
            link = &subB->linkIndex;
            if (*link == -1)
                *link = ((u8)subB->u.bro.prevLinkIndex);
            sprite = ((struct PairSprite *)(*slotB)->sprite);
            if (sprite->unk2A == obj->flagsFB >> 3)
                ((struct PairSprite *)obj->subA->sprite)->half6 = gScaleTable130c[sprite->unk23];
            slotA = &obj->subA;
            subA = *slotA;
            if (((struct PairSprite *)subA->sprite)->half6 <= 0xFF)
                subA->spriteOfsY = 0xFF;
            if (!(((struct PairSprite *)(*slotB)->sprite)->flags12.byte & 8))
                break;
            obj->timer26E = 0x14;
            obj_load_record((struct Sprite *)((struct PairSprite *)(*slotB)->sprite),
                            ((struct PairSprite *)(*slotB)->sprite)->byte21 + 5, 0, NULL, 0);
            subB = *slotB;
            subA = *slotA;
            subA->action = 0x5A;
            subB->action = 0x5A;
            break;
        }
        case 0x5A:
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
            ((struct StateLo3 *)&(*slotB)->flags.bytes.b214)->lo3 = 3;
            obj_set_id((struct FieldObj *)(*slotB), 0x1002);
            slotA = &obj->subA;
            obj_set_id((struct FieldObj *)(*slotA), 0x1028);
            subB = *slotB;
            subA = *slotA;
            move = 0x200 >> (((u32)obj->flagsFB << 29) >> 31);
            subA->moveSpeed = move;
            subB->moveSpeed = move;
            subA->walkSpeed = move;
            subB->walkSpeed = move;
            ((struct PairSprite *)(*slotA)->sprite)->half6 = 0x100;
            (*slotA)->spriteOfsY = 0;
            ((struct Bit6 *)&(*slotB)->flags.bytes.b212)->bit6 = 0;
            (*slotB)->flags.bits.unk20D_6 = 0;
            if (!(obj->flags209 & 0x40))
                contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_SPEED, 0, (*slotA)->posX / 0x100,
                                        (*slotA)->posY / 0x100, ((*slotA)->posZ + (*slotA)->zOffset) / 0x100,
                                        obj->move100);
            subB2 = obj->subB;
            subA2 = obj->subA;
            subA2->action = 0x5B;
            subB2->action = 0x5B;
            break;
        }
        case 0x5B:
        {
            struct FieldObj **slot;

            slot = &obj->subB;
            if ((overlaps_entry_lists(obj, (*slot)) == 0 &&
                 ((*slot)->zOffset == 0 || (*slot)->standingOn != -1)) ||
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
                ((struct Bit3 *)&(*slotA)->u.bro.flags.bytes.b35B)->bit3 = 1;
                obj->flags20B &= 0x7F;
                ((struct HalfBit3 *)&obj->flags20A)->bit3 = 0;
                update_linked_pos((*slotB), obj->entries, 0, 0);
                pair_turn_and_sample(obj, 0);
            }
            else
            {
                advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)obj->entries);
                obj_advance_motion((struct FieldObj *)(*slot));
                update_linked_pos((*slot), obj->entries, 0, 0);
            }
            break;
        }
        case 0x5C:
        {
            s8 *link;

            link = &mover->linkIndex;
            if (*link == -1)
                *link = ((u8)mover->u.bro.prevLinkIndex);
            if (((struct PairSprite *)mover->sprite)->unk2A == (obj->flagsFB >> 3)
                                                                   << (((u32)obj->flags20A << 30) >> 31))
                ((struct PairSprite *)partner->sprite)->half6 =
                    gScaleTable132c[((struct PairSprite *)obj->subB->sprite)->unk23];
            if (((struct PairSprite *)partner->sprite)->half6 <= 0xFF)
                partner->spriteOfsY = 0xFF;
            if (!(((struct PairSprite *)mover->sprite)->flags12.byte & 8))
                break;
            partner->action = 0x5D;
            mover->action = 0x5D;
            ((struct StateLo3 *)&mover->flags.bytes.b214)->lo3 = 0;
            ((struct PairSprite *)mover->sprite)->flags12.bits.mode = 1;
            ((struct PairSprite *)partner->sprite)->flags12.bits.mode = 1;
            ((struct StateLo3 *)&partner->flags.bytes.b214)->lo3 = 3;
            obj_set_id((struct FieldObj *)partner, 0x1001);
            ((struct PairSprite *)partner->sprite)->half6 = gSprite06Offsets[0] << 4;
            ((struct PairSprite *)partner->sprite)->half4 = ZOOM_STEPS[0] << 4;
            obj->timer26E = 0;
            break;
        }
        case 0x5D:
        {
            struct PairSprite *sprite;
            s8 *steps;

            sprite = ((struct PairSprite *)partner->sprite);
            steps = ZOOM_STEPS;
            sprite->half4 = steps[obj->timer26E] << 4;
        }
            obj->timer26E += 1 << (((u32)obj->flags20A << 30) >> 31);
            if ((u16)obj->timer26E <= 0x10)
                break;
            partner->action = 0x5E;
            mover->action = 0x5E;
            ((struct StateLo3 *)&mover->flags.bytes.b214)->lo3 = 0;
            obj->timer26E = 0;
            obj->count270 = 0;
            mover->flags.bits.unk20D_6 = 0;
            break;
        case 0x5E:
            ((struct PairSprite *)partner->sprite)->half6 = gSprite06Offsets[obj->timer26E] << 4;
            if (((struct PairSprite *)partner->sprite)->half6 > 0xFF)
                partner->spriteOfsY = 0;
            if ((u16)obj->timer26E <= 0x10)
                obj->timer26E += 1 << (((u32)obj->flags20A << 30) >> 31);
            obj->count270 += 0x400 << (((u32)obj->flags20A << 30) >> 31);
            if (obj->count270 <= 0x11FF)
                break;
            partner->action = 0x5F;
            mover->action = 0x5F;
            ((struct StateLo3 *)&mover->flags.bytes.b214)->lo3 = 1;
            ((struct PairSprite *)mover->sprite)->prio20 =
                -((obj->flagsFB >> 3) << (((u32)obj->flags20A << 30) >> 31));
            mover->flags.bits.unk20D_6 = 1;
            break;
        case 0x5F:
            ((struct PairSprite *)partner->sprite)->half6 = gSprite06Offsets[obj->timer26E] << 4;
            if (((struct PairSprite *)partner->sprite)->half6 > 0xFF)
                partner->spriteOfsY = 0;
            if (!(mover->flags.bytes.b214 & 7))
            {
                if (!(obj->flags209 & 0x40))
                {
                    s32 posZB = partner->posZ + partner->zOffset - mover->posZ;

                    if (mover->zOffset <= posZB)
                    {
                        mover->zOffset = posZB;
                        mover->jumpFrame = -1;
                    }
                }
            }
            else if (obj->timer26E == 0xE)
            {
                ((struct StateLo3 *)&mover->flags.bytes.b214)->lo3 = 0;
                obj_set_id((struct FieldObj *)mover, 0x1002);
                ((struct Bit6 *)&mover->flags.bytes.b212)->bit6 = 0;
                obj_init_motion((struct FieldObj *)mover, 0, -1, -1);
                mover->jumpStartZ = partner->posZ;
            }
            if ((u16)obj->timer26E <= 0x10)
            {
                obj->timer26E += 1 << (((u32)obj->flags20A << 30) >> 31);
                if ((u16)obj->timer26E <= 0x10)
                    break;
            }
            if (mover->jumpFrame != -1)
                break;
            {
                struct FieldObj *subB;
                struct FieldObj **slotA;
                struct FieldObj *subA;

                ((struct StateLo3 *)&mover->flags.bytes.b214)->lo3 = 3;
                subB = obj->subB;
                slotA = &obj->subA;
                subA = *slotA;
                subA->moveSpeed = obj->move100;
                subB->moveSpeed = obj->move100;
                subA->walkSpeed = obj->move100;
                subB->walkSpeed = obj->move100;
                ((struct PairSprite *)partner->sprite)->half6 = 0x100;
                partner->spriteOfsY = 0;
                if ((*slotA)->index == 0 && !(obj->flags209 & 0x40))
                {
                    mover->flags.bits.unk20D_6 = 0;
                    contacts_obj_start_move((struct MoveObj *)mover, MOVE_BY_SPEED, 0, partner->posX / 0x100,
                                            partner->posY / 0x100, (partner->posZ + partner->zOffset) / 0x100,
                                            obj->move100);
                }
                partner->action = 0x60;
                mover->action = 0x60;
            }
            break;
        case 0x60:
            if ((overlaps_entry_lists(obj, mover) == 0 && (mover->zOffset == 0 || mover->standingOn != -1)) ||
                obj_flags_2b5_07_set((struct FieldObj *)mover) == 0)
            {
                if (obj_flags_2b5_07_set((struct FieldObj *)mover) == 1)
                {
                    mover->posX &= ~0xFF;
                    mover->posY &= ~0xFF;
                }
                obj_finish_move_step((struct FieldObj *)mover);
                {
                    struct PairFrames *fm = (struct PairFrames *)((u8 *)mover->u.bro.slot);
                    ((struct PairFrames *)((u8 *)partner->u.bro.slot))->count = 0;
                    fm->count = 0;
                }
                partner->action = 0;
                mover->action = 0;
                ((struct HalfBit3 *)&partner->u.bro.flags.bytes.b358)->bit3 = 0;
                ((struct HalfBit3 *)&mover->u.bro.flags.bytes.b358)->bit3 = 0;
                ((struct HalfBit6 *)&partner->u.bro.touch.bytes.b351)->bit6 = 0;
                ((struct HalfBit6 *)&mover->u.bro.touch.bytes.b351)->bit6 = 0;
                mover->flags.bits.airborne = 0;
                mover->flags.bits.unk20D_6 = 1;
                mover->u.bro.flags.bits.onTileCorners = 0;
                ((struct HalfBit3 *)&partner->u.bro.flags.bytes.b35B)->bit3 = 0;
                ((struct HalfBit3 *)&obj->flags20A)->bit3 = 0;
                obj->flags20B &= 0x7F;
                ((struct Bit0 *)&obj->flags208)->b0 = 1;
                obj->state246.bits.mode = 0;
                ((struct Bit4 *)&obj->flags20B)->bit4 = 0;
                update_linked_pos(mover, obj->entries, 0, 0);
                pair_turn_and_sample(obj, 0);
                if (mover->zOffset < 0)
                    mover->zOffset = 0;
            }
            else
            {
                advance_obj_motion((struct FieldObj *)mover, (struct ShapeRef **)obj->entries);
                obj_advance_motion((struct FieldObj *)mover);
                update_linked_pos(mover, obj->entries, 0, 0);
            }
            break;
        case 0x61:
        case 0x62:
        case 0x63:
        case 0x64:
            pair_b_state_4d_64_step(obj);
            break;
        }
        if ((u16)(obj->subB->action - 0x59) <= 1)
        {
            if (--obj->timer272 == 0)
                set_slot_value(0, -1);
        }
        else if ((u16)(obj->subB->action - 0x5C) <= 3)
        {
            if (--obj->timer272 == 0)
                set_slot_value(0xD6, -1);
        }
    }
}
