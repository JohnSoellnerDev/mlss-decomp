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
#include "struct/pair_action_bits.h"
#include "scene/scene_obj_state.h"
#include "struct/party.h"
#include "globals.h"
#include "struct/pair_sub.h"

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
    struct PairSub *a;
    struct PairSub *other;
    struct PairSub *mover;

    a = obj->subA;
    if (a->byte54 == 0)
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

        other->state4 = 0x5C;
        mover->state4 = 0x5C;
        aux = (struct PairAux *)other->attached36C;
        if (!(aux->flags12 & 0x20) && aux->kind16 == 0x54)
            unlink_d54((struct Sprite *)aux);
        obj->timer272 = !(obj->flagsFB & PAIR_SLOW_JUMP) ? 0x1E : 0x14;
    }
    else
    {
        other->state4 = 0x59;
        mover->state4 = 0x59;
        obj->timer272 = !(obj->flagsFB & PAIR_SLOW_JUMP) ? 0xA : 0x14;
    }
    {
        struct PairFrames *fm = (struct PairFrames *)mover->frames;
        ((struct PairFrames *)other->frames)->count = 0xB;
        fm->count = 0xB;
    }
    ((struct Bit6 *)&other->flags351)->bit6 = 1;
    ((struct Bit6 *)&mover->flags351)->bit6 = 1;
    ((struct Bit3 *)&other->flags358)->bit3 = 1;
    ((struct Bit3 *)&mover->flags358)->bit3 = 1;
    ((struct Bit5 *)&mover->flags20D)->bit5 = 1;
    ((struct Bit1 *)&mover->flags35A)->b1 = 1;
    ((struct Bit6 *)&mover->flags212)->bit6 = 1;
    ((struct Bit0 *)&obj->flags208)->b0 = 0;
    ((struct Bit7 *)&obj->flags20B)->bit7 = 1;
    ((struct StateLo3 *)&mover->stateBits214)->lo3 = 1;
    if (obj->subA->byte54 == 1)
        mover->dir24.dir += 4;
    obj_set_id((struct FieldObj *)mover, 0x103F);
    motion_obj_set_move_target((struct FieldObj *)mover, 16,
                               PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    mover->sprite->flags12.bits.mode = 1;
    mover->sprite->prio20 = (obj->flagsFB >> 3) << (((u32)obj->flags20A << 30) >> 31);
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
    struct PairSub *a;
    struct PairSub *b;
    s32 aTop;
    s32 bTop;
    s32 height;

    pair_start_anim(obj);
    obj->state246.bits.bit1 = 0;
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    obj->subB->posX &= ~0xFF;
    obj->subB->posY &= ~0xFF;
    obj->subB->unk34 = obj->subB->posX;
    obj->subB->unk38 = obj->subB->posY;
    if (obj->subB->posX >= obj->subA->posX - 0x400 && obj->subB->posX <= obj->subA->posX + 0x400 &&
        obj->subB->posY >= obj->subA->posY - 0x400 && obj->subB->posY <= obj->subA->posY + 0x400)
    {
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
    }
    {
        struct PairSub *b = obj->subB;
        obj->subA->state4 = 0x65;
        b->state4 = 0x65;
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
    limit = 0x30;
    a = obj->subA;
    aTop = a->posZ + a->posZB;
    b = obj->subB;
    bTop = b->posZ + b->posZB;
    if (aTop > bTop && (a->type26.layerBits.layer & b->type26.layerBits.layer) != 0)
        limit = aTop - bTop + 0x30;
    height = ((obj->subA->posZ + obj->subA->posZB) - (obj->subB->posZ + obj->subB->posZB)) / 0x100 + 0x30;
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
    struct PairSub *b;

    b = obj->subB;
    if ((s16)b->state4 > 100)
    {
        switch ((s16)b->state4)
        {
        case 0x65:
        case 0x66:
        case 0x67:
        case 0x69:
        case 0x6A:
        {
            struct PairSub **slotA;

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
            struct PairSub **slotA = &obj->subA;
            struct PairSub *subA;
            struct PairVtSlot *entry;

            pair_call_entry_routine(obj, *slotA);
            obj_advance_motion((struct FieldObj *)(*slotA));
            subA = *slotA;
            entry = &((struct PairVtbl *)subA->routines)->step68;
            entry->fn((u8 *)subA + entry->offset);
            update_linked_pos((*slotA), obj->entries, 0, 0);
        }

        {
            struct PairSub **slotB = &obj->subB;
            struct PairSub *subB;
            struct PairVtSlot *entry;

            obj_advance_motion((struct FieldObj *)(*slotB));
            pair_call_entry_routine(obj, *slotB);
            subB = *slotB;
            entry = &((struct PairVtbl *)subB->routines)->step68;
            entry->fn((u8 *)subB + entry->offset);
            update_linked_pos((*slotB), obj->entries, 0, 0);

            switch ((s16)(*slotB)->state4)
            {
            case 0x65:
            {
                {
                    struct PairSub **slotB2 = &obj->subB;
                    struct PairSub *subB2 = *slotB2;

                    if (subB2->moveLeft258 < 0 && ((((struct Input24Half *)&subB2->dir24)->b7 & 1) ||
                                                   (((struct Input24Bits *)&subB2->dir24)->b15 & 1)))
                    {
                        u16 frames;

                        obj->subA->state4 = 0x67;
                        subB2->state4 = 0x67;
                        frames = (*slotB2)->frames2DE;
                        obj_finish_move_step((struct FieldObj *)(*slotB2));
                        contacts_obj_start_move((struct MoveObj *)(*slotB2), MOVE_BY_FRAMES, 0, obj->pixX,
                                                obj->pixY, 0, frames);
                        obj_set_id((struct FieldObj *)(*slotB2), 0x1002);
                        ((struct StateLo3 *)&(*slotB2)->stateBits214)->lo3 = 2;
                    }
                }
                {
                    struct PairSub **slotB2 = &obj->subB;
                    struct PairSub *subB2 = *slotB2;

                    if ((s16)subB2->state4 != 0x67 && (*(u16 *)&subB2->dir24 & 0x7878))
                    {
                        obj->subA->state4 = 0x66;
                        subB2->state4 = 0x66;
                        obj_finish_move_step((struct FieldObj *)(*slotB2));
                        obj_set_id((struct FieldObj *)(*slotB2), 0x1002);
                    }
                }
                if (!(obj->flags20A & 2))
                {
                    struct PairSub **slotA = &obj->subA;
                    s32 idx = (*slotA)->path25C;

                    if (idx == -1 && obj_test_mode(obj, 0))
                    {
                        motion_obj_set_move_target((struct FieldObj *)(*slotA), 0x20, 0x75, obj->move100);
                        set_slot_value(0x2F, idx);
                    }
                }
                {
                    struct PairSub **slotB2 = &obj->subB;
                    struct PairSub *subB2 = *slotB2;
                    struct PairSub **slotA;
                    struct PairSub *subA2;

                    if ((s16)subB2->state4 != 0x65)
                        break;
                    slotA = &obj->subA;
                    subA2 = *slotA;
                    if (subA2->path25C != -1 && subB2->path25C != -1 &&
                        subB2->posZ + subB2->posZB <= subA2->posZ + subA2->posZB)
                    {
                        s32 height;

                        height = 0x40 - (subB2->posZB - subA2->baseZB250) / 0x100;
                        subB2->dir24.dir = subA2->dir24.dir;
                        (*slotB2)->dir2 = (*slotA)->dir2;
                        obj_set_id((struct FieldObj *)(*slotB2), 0x104A);
                        motion_obj_set_move_target((struct FieldObj *)(*slotB2), height,
                                                   (obj->flagsFB & PAIR_SLOW_JUMP) ? 0x30 : 0x61,
                                                   obj->move100);
                        (*slotA)->moveLeft258 = 0;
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
                    struct PairSub **slotA = &obj->subA;
                    struct PairSub **slotB2;
                    struct PairSub *subA2;
                    struct PairSub *subB2;

                    ((struct PairVtbl *)(*slotA)->routines)
                        ->step38.fn((u8 *)*slotA + ((struct PairVtbl *)(*slotA)->routines)->step38.offset, 1);
                    subA2 = *slotA;
                    if (subA2->path25C != -1)
                        break;
                    slotB2 = &obj->subB;
                    subB2 = *slotB2;
                    if (subB2->moveLeft258 >= 0)
                        break;
                    if (subB2->posZ + subB2->posZB > subA2->posZ + subA2->posZB + subA2->shadow274)
                        break;
                    obj_set_id((struct FieldObj *)subB2, 0x1002);
                    obj->subB->posZB =
                        obj->subA->posZ + obj->subA->posZB + obj->subA->shadow274 - obj->subB->posZ;
                    {
                        struct PairSub *subB3 = *slotB2;
                        struct PairSub *subA3 = *slotA;

                        ((struct Bit6 *)&subA3->flags351)->bit6 = 1;
                        ((struct Bit6 *)&subB3->flags351)->bit6 = 1;
                    }
                    {
                        struct PairSub *subB3 = *slotB2;
                        struct PairSub *subA3 = *slotA;

                        subA3->state4 = 0x68;
                        subB3->state4 = 0x68;
                    }
                }
                break;
            }
            case 0x68:
            {
                {
                    struct PairSub **slotB2 = &obj->subB;

                    motion_obj_set_move_target((struct FieldObj *)(*slotB2), 4,
                                               PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
                                               obj->move100);
                    contacts_obj_start_move((struct MoveObj *)(*slotB2), MOVE_BY_FRAMES, 0, obj->pixX,
                                            obj->pixY, 0, (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
                }
                {
                    struct PairSub **slotB2 = &obj->subB;
                    struct PairSub *subB2;

                    ((struct Move20CBits *)&(*slotB2)->flags20C)->kind = 1;
                    ((struct StateLo3 *)&(*slotB2)->stateBits214)->lo3 = 2;
                    subB2 = *slotB2;
                    obj->subA->state4 = 0x69;
                    subB2->state4 = 0x69;
                }
                break;
            }
            case 0x66:
            case 0x69:
            {
                struct PairSub *subB2 = obj->subB;

                if (subB2->moveLeft258 < 0)
                {
                    subB2->state4++;
                    obj->subA->state4++;
                }
            }
            case 0x67:
            case 0x6A:
            {
                struct PairSub **slotA;
                struct PairSub **slotB2;
                struct PairSub *subA2;
                struct PairSub *subB2;
                struct PairSub *subA3;
                struct PairSub *subB3;
                struct PairSub *subA4;
                struct PairSub *subB4;
                u8 *state;

                state = &obj->state246.byte;
                if (!(*state & 2))
                {
                    if (obj_compare_depth((struct FieldObj *)obj->subB, (struct FieldObj *)obj->subA) != 0)
                    {
                        obj->subB->posX = obj->subB->unk34;
                        obj->subB->posY = obj->subB->unk38;
                        obj->subB->posZ = obj->subB->unk3C;
                        obj->subB->posZB = obj->subB->unk40;
                        obj_finish_move_step((struct FieldObj *)obj->subB);
                        ((struct Bit1 *)state)->b1 = 1;
                    }
                }
                slotB2 = &obj->subB;
                subB2 = *slotB2;
                if (subB2->posZB > 0 && subB2->unk29 == -1)
                    break;
                slotA = &obj->subA;
                subA2 = *slotA;
                subA2->state4 = 0;
                subB2->state4 = 0;
                subB3 = *slotB2;
                subA3 = *slotA;
                ((struct HalfBit3 *)&subA3->flags358)->bit3 = 0;
                ((struct HalfBit3 *)&subB3->flags358)->bit3 = 0;
                subB4 = *slotB2;
                subA4 = *slotA;
                ((struct HalfBit6 *)&subA4->flags351)->bit6 = 0;
                ((struct HalfBit6 *)&subB4->flags351)->bit6 = 0;
                ((struct StateLo3 *)&(*slotB2)->stateBits214)->lo3 = 3;
                obj_finish_move_step((struct FieldObj *)(*slotB2));
                {
                    struct PairSub *subB5 = *slotB2;

                    subB5->dir2 = subB5->dir24.dir << 5;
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
        struct PairSub *a;
        struct PairSub *partner;
        struct PairSub *mover;
        s32 state;

        a = obj->subA;
        if (a->byte54 == 0)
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
        state = (s16)mover->state4;
        if (state == 0x5E)
        {
            mover->posZB += 0x400 << (((u32)obj->flags20A << 30) >> 31);
        }
        else if (state == 0x59 || state == 0x5C || (state == 0x5F && !(mover->stateBits214 & 7)))
        {
            motion_obj_step_motion((struct FieldObj *)mover);
            if (obj->flags20A & 2)
                motion_obj_step_motion((struct FieldObj *)mover);
            if (!(obj->flags209 & 0x40) && mover->posZ + mover->posZB < partner->posZ + partner->posZB)
                mover->posZB = partner->posZ + partner->posZB - mover->posZ;
        }
        pair_call_entry_routine(obj, mover);

        switch ((s16)obj->subB->state4)
        {
        case 0x59:
        {
            struct PairSub **slotB;
            struct PairSub **slotA;
            struct PairSub *subB;
            struct PairSub *subA;
            struct PairSprite *sprite;
            s8 *link;

            slotB = &obj->subB;
            subB = *slotB;
            link = &subB->field238;
            if (*link == -1)
                *link = subB->field354;
            sprite = (*slotB)->sprite;
            if (sprite->unk2A == obj->flagsFB >> 3)
                obj->subA->sprite->half6 = gScaleTable130c[sprite->unk23];
            slotA = &obj->subA;
            subA = *slotA;
            if (subA->sprite->half6 <= 0xFF)
                subA->field23B = 0xFF;
            if (!((*slotB)->sprite->flags12.byte & 8))
                break;
            obj->timer26E = 0x14;
            obj_load_record((struct Sprite *)(*slotB)->sprite, (*slotB)->sprite->byte21 + 5, 0, NULL, 0);
            subB = *slotB;
            subA = *slotA;
            subA->state4 = 0x5A;
            subB->state4 = 0x5A;
            break;
        }
        case 0x5A:
        {
            struct PairSub **slotA;
            struct PairSub **slotB;
            struct PairSub *subA;
            struct PairSub *subB;
            struct PairSub *subA2;
            struct PairSub *subB2;
            s32 move;

            if (--obj->timer26E != 0)
                break;
            slotB = &obj->subB;
            ((struct StateLo3 *)&(*slotB)->stateBits214)->lo3 = 3;
            obj_set_id((struct FieldObj *)(*slotB), 0x1002);
            slotA = &obj->subA;
            obj_set_id((struct FieldObj *)(*slotA), 0x1028);
            subB = *slotB;
            subA = *slotA;
            move = 0x200 >> (((u32)obj->flagsFB << 29) >> 31);
            subA->move23E = move;
            subB->move23E = move;
            subA->move260 = move;
            subB->move260 = move;
            (*slotA)->sprite->half6 = 0x100;
            (*slotA)->field23B = 0;
            ((struct Bit6 *)&(*slotB)->flags212)->bit6 = 0;
            ((struct Bit6 *)&(*slotB)->flags20D)->bit6 = 0;
            if (!(obj->flags209 & 0x40))
                contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_SPEED, 0, (*slotA)->posX / 0x100,
                                        (*slotA)->posY / 0x100, ((*slotA)->posZ + (*slotA)->posZB) / 0x100,
                                        obj->move100);
            subB2 = obj->subB;
            subA2 = obj->subA;
            subA2->state4 = 0x5B;
            subB2->state4 = 0x5B;
            break;
        }
        case 0x5B:
        {
            struct PairSub **slot;

            slot = &obj->subB;
            if ((overlaps_entry_lists(obj, (*slot)) == 0 && ((*slot)->posZB == 0 || (*slot)->unk01 != -1)) ||
                obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
            {
                struct PairSub **slotA;
                struct PairSub **slotB;
                struct PairSub *subA;
                struct PairSub *subB;
                struct PairSub *subA2;
                struct PairSub *subB2;
                struct PairSub *subA3;
                struct PairSub *subB3;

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
                ((struct Bit1 *)&(*slotB)->flags35A)->b1 = 0;
                ((struct Bit3 *)&(*slotA)->flags35B)->bit3 = 1;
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

            link = &mover->field238;
            if (*link == -1)
                *link = mover->field354;
            if (mover->sprite->unk2A == (obj->flagsFB >> 3) << (((u32)obj->flags20A << 30) >> 31))
                partner->sprite->half6 = gScaleTable132c[obj->subB->sprite->unk23];
            if (partner->sprite->half6 <= 0xFF)
                partner->field23B = 0xFF;
            if (!(mover->sprite->flags12.byte & 8))
                break;
            partner->state4 = 0x5D;
            mover->state4 = 0x5D;
            ((struct StateLo3 *)&mover->stateBits214)->lo3 = 0;
            mover->sprite->flags12.bits.mode = 1;
            partner->sprite->flags12.bits.mode = 1;
            ((struct StateLo3 *)&partner->stateBits214)->lo3 = 3;
            obj_set_id((struct FieldObj *)partner, 0x1001);
            partner->sprite->half6 = gSprite06Offsets[0] << 4;
            partner->sprite->half4 = ZOOM_STEPS[0] << 4;
            obj->timer26E = 0;
            break;
        }
        case 0x5D:
        {
            struct PairSprite *sprite;
            s8 *steps;

            sprite = partner->sprite;
            steps = ZOOM_STEPS;
            sprite->half4 = steps[obj->timer26E] << 4;
        }
            obj->timer26E += 1 << (((u32)obj->flags20A << 30) >> 31);
            if ((u16)obj->timer26E <= 0x10)
                break;
            partner->state4 = 0x5E;
            mover->state4 = 0x5E;
            ((struct StateLo3 *)&mover->stateBits214)->lo3 = 0;
            obj->timer26E = 0;
            obj->count270 = 0;
            ((struct Bit6 *)&mover->flags20D)->bit6 = 0;
            break;
        case 0x5E:
            partner->sprite->half6 = gSprite06Offsets[obj->timer26E] << 4;
            if (partner->sprite->half6 > 0xFF)
                partner->field23B = 0;
            if ((u16)obj->timer26E <= 0x10)
                obj->timer26E += 1 << (((u32)obj->flags20A << 30) >> 31);
            obj->count270 += 0x400 << (((u32)obj->flags20A << 30) >> 31);
            if (obj->count270 <= 0x11FF)
                break;
            partner->state4 = 0x5F;
            mover->state4 = 0x5F;
            ((struct StateLo3 *)&mover->stateBits214)->lo3 = 1;
            mover->sprite->prio20 = -((obj->flagsFB >> 3) << (((u32)obj->flags20A << 30) >> 31));
            ((struct Bit6 *)&mover->flags20D)->bit6 = 1;
            break;
        case 0x5F:
            partner->sprite->half6 = gSprite06Offsets[obj->timer26E] << 4;
            if (partner->sprite->half6 > 0xFF)
                partner->field23B = 0;
            if (!(mover->stateBits214 & 7))
            {
                if (!(obj->flags209 & 0x40))
                {
                    s32 posZB = partner->posZ + partner->posZB - mover->posZ;

                    if (mover->posZB <= posZB)
                    {
                        mover->posZB = posZB;
                        mover->path25C = -1;
                    }
                }
            }
            else if (obj->timer26E == 0xE)
            {
                ((struct StateLo3 *)&mover->stateBits214)->lo3 = 0;
                obj_set_id((struct FieldObj *)mover, 0x1002);
                ((struct Bit6 *)&mover->flags212)->bit6 = 0;
                obj_init_motion((struct FieldObj *)mover, 0, -1, -1);
                mover->baseZ24C = partner->posZ;
            }
            if ((u16)obj->timer26E <= 0x10)
            {
                obj->timer26E += 1 << (((u32)obj->flags20A << 30) >> 31);
                if ((u16)obj->timer26E <= 0x10)
                    break;
            }
            if (mover->path25C != -1)
                break;
            {
                struct PairSub *subB;
                struct PairSub **slotA;
                struct PairSub *subA;

                ((struct StateLo3 *)&mover->stateBits214)->lo3 = 3;
                subB = obj->subB;
                slotA = &obj->subA;
                subA = *slotA;
                subA->move23E = obj->move100;
                subB->move23E = obj->move100;
                subA->move260 = obj->move100;
                subB->move260 = obj->move100;
                partner->sprite->half6 = 0x100;
                partner->field23B = 0;
                if ((*slotA)->byte54 == 0 && !(obj->flags209 & 0x40))
                {
                    ((struct Bit6 *)&mover->flags20D)->bit6 = 0;
                    contacts_obj_start_move((struct MoveObj *)mover, MOVE_BY_SPEED, 0, partner->posX / 0x100,
                                            partner->posY / 0x100, (partner->posZ + partner->posZB) / 0x100,
                                            obj->move100);
                }
                partner->state4 = 0x60;
                mover->state4 = 0x60;
            }
            break;
        case 0x60:
            if ((overlaps_entry_lists(obj, mover) == 0 && (mover->posZB == 0 || mover->unk01 != -1)) ||
                obj_flags_2b5_07_set((struct FieldObj *)mover) == 0)
            {
                if (obj_flags_2b5_07_set((struct FieldObj *)mover) == 1)
                {
                    mover->posX &= ~0xFF;
                    mover->posY &= ~0xFF;
                }
                obj_finish_move_step((struct FieldObj *)mover);
                {
                    struct PairFrames *fm = (struct PairFrames *)mover->frames;
                    ((struct PairFrames *)partner->frames)->count = 0;
                    fm->count = 0;
                }
                partner->state4 = 0;
                mover->state4 = 0;
                ((struct HalfBit3 *)&partner->flags358)->bit3 = 0;
                ((struct HalfBit3 *)&mover->flags358)->bit3 = 0;
                ((struct HalfBit6 *)&partner->flags351)->bit6 = 0;
                ((struct HalfBit6 *)&mover->flags351)->bit6 = 0;
                ((struct BitsLo5 *)&mover->flags20D)->bit5 = 0;
                ((struct BitsLo5 *)&mover->flags20D)->bit6 = 1;
                ((struct Bit1 *)&mover->flags35A)->b1 = 0;
                ((struct HalfBit3 *)&partner->flags35B)->bit3 = 0;
                ((struct HalfBit3 *)&obj->flags20A)->bit3 = 0;
                obj->flags20B &= 0x7F;
                ((struct Bit0 *)&obj->flags208)->b0 = 1;
                obj->state246.bits.mode = 0;
                ((struct Bit4 *)&obj->flags20B)->bit4 = 0;
                update_linked_pos(mover, obj->entries, 0, 0);
                pair_turn_and_sample(obj, 0);
                if (mover->posZB < 0)
                    mover->posZB = 0;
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
        if ((u16)(obj->subB->state4 - 0x59) <= 1)
        {
            if (--obj->timer272 == 0)
                set_slot_value(0, -1);
        }
        else if ((u16)(obj->subB->state4 - 0x5C) <= 3)
        {
            if (--obj->timer272 == 0)
                set_slot_value(0xD6, -1);
        }
    }
}
