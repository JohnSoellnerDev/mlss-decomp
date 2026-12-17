/* Pair starts for states 0x59 and 0x65 and the B-part step for states 0x59 to 0x6A. */

#include "global.h"
#include "struct/vt_slot.h"
#include "struct/bit5.h"
#include "struct/pair_frames.h"
#include "struct/pair_spr.h"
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

/* PairSub halfword 0x24 (input bits): a two-bit field at bit 7 */
struct Input24Half
{
    u32 lo : 7;
    u32 b7 : 2;
    u32 hi : 7;
} __attribute__((packed, aligned(2)));

/* Party counters read by the pair moves. */
struct PartyCounts
{
    u8 filler0[0x4A];
    u16 count4A;
    u8 filler4C[0x88 - 0x4C];
    u16 count88;
};

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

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

void draw_desc_with_offset(void *obj, void *desc, u32 count, ByteArg flag, s32 offset, ByteArg flagB);
extern struct PartyCounts *gParty;
extern u16 gScaleTable130c[];
extern u16 gScaleTable132c[];
extern s8 gSprite06Offsets[];
extern s8 gUnk_083A0E88[];

/* PairObj.flagsFB bit 2: half gravity, slower jumps */
#define PAIR_SLOW_JUMP 4
/* the gravity of a pair jump, halved by PAIR_SLOW_JUMP */
#define PAIR_JUMP_GRAVITY 0xEE
/* the partner's zoom steps while the mover is lifted (17 entries at 0x083A0E89) */
#define ZOOM_STEPS (gUnk_083A0E88 + 1)

/* Facing, slot shift and animation step for A at the start of a pair state. */
static inline void pair_start_anim(struct PairObj *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    obj_shift_state_slots((struct Obj *)obj->subA);
    advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
}

/*
 * A and B start state 0x59, or 0x5C when the pair action is 2 (then the other part's helper sprite
 * is unlinked when it still shows kind 0x54). When A belongs to group 0, A stays and B jumps (and
 * the pair takes its facing and animation step first), otherwise B stays and A jumps. The jumping
 * part takes object id 0x103F, turns half around in group 1 and jumps 16 pixels; both frame bytes
 * become 0x0B, +0x272 gets the step delay and the pair action becomes 2.
 */
void sub_08035988(struct PairObj *obj)
{
    struct PairSub *a;
    struct PairSub *other;
    struct PairSub *mover;

    a = obj->subA;
    if (a->group54 == 0)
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
    if (((struct Action246 *)&obj->state246)->action == 2)
    {
        struct PairAux *aux;

        other->state4 = 0x5C;
        mover->state4 = 0x5C;
        aux = other->attached36C;
        if (!(aux->flags12 & 0x20) && aux->kind16 == 0x54)
            unlink_d54((struct ObjNode *)aux);
        obj->timer272 = !(obj->flagsFB & PAIR_SLOW_JUMP) ? 0x1E : 0x14;
    }
    else
    {
        other->state4 = 0x59;
        mover->state4 = 0x59;
        obj->timer272 = !(obj->flagsFB & PAIR_SLOW_JUMP) ? 0xA : 0x14;
    }
    {
        struct PairFrames *fm = mover->frames;
        other->frames->byte0 = 0xB;
        fm->byte0 = 0xB;
    }
    ((struct Bit6 *)&other->flags351)->bit6 = 1;
    ((struct Bit6 *)&mover->flags351)->bit6 = 1;
    ((struct Bit3 *)&other->flags358)->bit3 = 1;
    ((struct Bit3 *)&mover->flags358)->bit3 = 1;
    ((struct Bit5 *)&mover->flags20D)->bit5 = 1;
    ((struct Bit1 *)&mover->flags35A)->b1 = 1;
    ((struct Bit6 *)&mover->flags212)->bit6 = 1;
    ((struct Bit0 *)&obj->flags208)->b0 = 0;
    ((struct Bit7 *)&obj->select20B)->bit7 = 1;
    ((struct StateLo3 *)&mover->stateBits214)->lo3 = 1;
    if (obj->subA->group54 == 1)
        mover->dir24.dir += 4;
    obj_set_id((struct UnitObj *)mover, 0x103F);
    motion_obj_set_move_target((struct FieldObj *)mover, 16, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    ((struct ModeBits12 *)&mover->sprite->flags12)->mode = 1;
    mover->sprite->value20 = (obj->flagsFB >> 3) << (((u32)obj->flags20A << 30) >> 31);
    ((struct Action246 *)&obj->state246)->action = 2;
    set_slot_value(0x3C, -1);
}

/*
 * A and B start state 0x65 (B jumps over to A): the pair keeps B's pixel spot, B's position is
 * rounded down to whole pixels and saved; when B is within 4 pixels of A on both axes it snaps to
 * A's spot. B then jumps 0x30 pixels plus the height A stands above it (at most the overlap of their
 * tops when their layer bits meet) and moves onto A's spot in MOVE_BY_FRAMES.
 */
void sub_08035BAC(struct PairObj *obj)
{
    s32 limit;
    struct PairSub *a;
    struct PairSub *b;
    s32 aTop;
    s32 bTop;
    s32 height;

    pair_start_anim(obj);
    ((struct Bit1 *)&obj->state246)->b1 = 0;
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    obj->subB->posX &= ~0xFF;
    obj->subB->posY &= ~0xFF;
    obj->subB->savedX34 = obj->subB->posX;
    obj->subB->savedY38 = obj->subB->posY;
    if (obj->subB->posX >= obj->subA->posX - 0x400 && obj->subB->posX <= obj->subA->posX + 0x400
        && obj->subB->posY >= obj->subA->posY - 0x400 && obj->subB->posY <= obj->subA->posY + 0x400)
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
    if (aTop > bTop && (a->bits26.layer & b->bits26.layer) != 0)
        limit = aTop - bTop + 0x30;
    height = ((obj->subA->posZ + obj->subA->posZB) - (obj->subB->posZ + obj->subB->posZB)) / 0x100 + 0x30;
    if (height > limit)
        height = limit;
    motion_obj_set_move_target((struct FieldObj *)obj->subB, height, (obj->flagsFB & PAIR_SLOW_JUMP) ? 0x35 : 0x6B, obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100, 0,
        (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
    ((struct Bit7 *)&obj->select20B)->bit7 = 1;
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
void pair_ab_step_59_6a(struct PairObj *obj)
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
            struct VtSlot *entry;

            pair_call_entry_routine(obj, *slotA);
            obj_advance_motion((struct FieldObj *)(*slotA));
            subA = *slotA;
            entry = &subA->vt338->step68;
            entry->fn((u8 *)subA + entry->offset);
            update_linked_pos((struct Obj *)(*slotA), (struct Obj **)obj->entries, 0, 0);
        }

        {
            struct PairSub **slotB = &obj->subB;
            struct PairSub *subB;
            struct VtSlot *entry;

            obj_advance_motion((struct FieldObj *)(*slotB));
            pair_call_entry_routine(obj, *slotB);
            subB = *slotB;
            entry = &subB->vt338->step68;
            entry->fn((u8 *)subB + entry->offset);
            update_linked_pos((struct Obj *)(*slotB), (struct Obj **)obj->entries, 0, 0);

            switch ((s16)(*slotB)->state4)
            {
            case 0x65:
            {
                {
                    struct PairSub **slotB2 = &obj->subB;
                    struct PairSub *subB2 = *slotB2;

                    if (subB2->unk258 < 0
                        && ((((struct Input24Half *)&subB2->dir24)->b7 & 1)
                            || (((struct Input24Bits *)&subB2->dir24)->b15 & 1)))
                    {
                        u16 frames;

                        obj->subA->state4 = 0x67;
                        subB2->state4 = 0x67;
                        frames = (*slotB2)->value2DE;
                        obj_finish_move_step((struct FieldObj *)(*slotB2));
                        contacts_obj_start_move((struct MoveObj *)(*slotB2), MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0, frames);
                        obj_set_id((struct UnitObj *)(*slotB2), 0x1002);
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
                        obj_set_id((struct UnitObj *)(*slotB2), 0x1002);
                    }
                }
                if (!(obj->flags20A & 2))
                {
                    struct PairSub **slotA = &obj->subA;
                    s32 idx = (*slotA)->unk25C;

                    if (idx == -1 && obj_test_mode((struct Obj *)obj, 0))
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
                    if (subA2->unk25C != -1 && subB2->unk25C != -1
                        && subB2->posZ + subB2->posZB <= subA2->posZ + subA2->posZB)
                    {
                        s32 height;

                        height = 0x40 - (subB2->posZB - subA2->unk250) / 0x100;
                        subB2->dir24.dir = subA2->dir24.dir;
                        (*slotB2)->dir2 = (*slotA)->dir2;
                        obj_set_id((struct UnitObj *)(*slotB2), 0x104A);
                        motion_obj_set_move_target((struct FieldObj *)(*slotB2), height, (obj->flagsFB & PAIR_SLOW_JUMP) ? 0x30 : 0x61,
                            obj->move100);
                        (*slotA)->unk258 = 0;
                        if (gParty->count4A > 1)
                        {
                            if (gParty->count88 < 0x270F)
                                gParty->count88++;
                            gParty->count4A--;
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

                    (*slotA)->vt338->step38.fn((u8 *)*slotA + (*slotA)->vt338->step38.offset, 1);
                    subA2 = *slotA;
                    if (subA2->unk25C != -1)
                        break;
                    slotB2 = &obj->subB;
                    subB2 = *slotB2;
                    if (subB2->unk258 >= 0)
                        break;
                    if (subB2->posZ + subB2->posZB > subA2->posZ + subA2->posZB + subA2->offset274)
                        break;
                    obj_set_id((struct UnitObj *)subB2, 0x1002);
                    obj->subB->posZB = obj->subA->posZ + obj->subA->posZB + obj->subA->offset274 - obj->subB->posZ;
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

                    motion_obj_set_move_target((struct FieldObj *)(*slotB2), 4, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
                        obj->move100);
                    contacts_obj_start_move((struct MoveObj *)(*slotB2), MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                        (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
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

                if (subB2->unk258 < 0)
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

                state = &obj->state246;
                if (!(*state & 2))
                {
                    if (obj_compare_depth((struct FieldObj *)obj->subB, (struct FieldObj *)obj->subA) != 0)
                    {
                        obj->subB->posX = obj->subB->savedX34;
                        obj->subB->posY = obj->subB->savedY38;
                        obj->subB->posZ = obj->subB->savedZ3C;
                        obj->subB->posZB = obj->subB->savedZB40;
                        obj_finish_move_step((struct FieldObj *)obj->subB);
                        ((struct Bit1 *)state)->b1 = 1;
                    }
                }
                slotB2 = &obj->subB;
                subB2 = *slotB2;
                if (subB2->posZB > 0 && subB2->link29 == -1)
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
                pair_turn_and_sample((struct SceneObj *)obj, 0);
                obj->select20B &= 0x7F;
                if (obj->flags20A & 2)
                    sub_08035988(obj);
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
        if (a->group54 == 0)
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
            struct PairSpr *sprite;
            s8 *link;

            slotB = &obj->subB;
            subB = *slotB;
            link = &subB->link238;
            if (*link == -1)
                *link = subB->default354;
            sprite = (*slotB)->sprite;
            if (sprite->unk2A == obj->flagsFB >> 3)
                obj->subA->sprite->unk6 = gScaleTable130c[sprite->unk23];
            slotA = &obj->subA;
            subA = *slotA;
            if (subA->sprite->unk6 <= 0xFF)
                subA->unk23B = 0xFF;
            if (!((*slotB)->sprite->flags12 & 8))
                break;
            obj->timer26E = 0x14;
            obj_load_record((struct RecObj *)(*slotB)->sprite, (*slotB)->sprite->unk21 + 5, 0, (void (*)(void *, s32))0, 0);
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
            obj_set_id((struct UnitObj *)(*slotB), 0x1002);
            slotA = &obj->subA;
            obj_set_id((struct UnitObj *)(*slotA), 0x1028);
            subB = *slotB;
            subA = *slotA;
            move = 0x200 >> (((u32)obj->flagsFB << 29) >> 31);
            subA->move23E = move;
            subB->move23E = move;
            subA->move260 = move;
            subB->move260 = move;
            (*slotA)->sprite->unk6 = 0x100;
            (*slotA)->unk23B = 0;
            ((struct Bit6 *)&(*slotB)->flags212)->bit6 = 0;
            ((struct Bit6 *)&(*slotB)->flags20D)->bit6 = 0;
            if (!(obj->flags209 & 0x40))
                contacts_obj_start_move((struct MoveObj *)(*slotB), MOVE_BY_SPEED, 0, (*slotA)->posX / 0x100, (*slotA)->posY / 0x100,
                    ((*slotA)->posZ + (*slotA)->posZB) / 0x100, (u16)obj->move100);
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
            if ((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slot)) == 0 && ((*slot)->posZB == 0 || (*slot)->link01 != -1))
                || obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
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
                obj->select20B &= 0x7F;
                ((struct HalfBit3 *)&obj->flags20A)->bit3 = 0;
                update_linked_pos((struct Obj *)(*slotB), (struct Obj **)obj->entries, 0, 0);
                pair_turn_and_sample((struct SceneObj *)obj, 0);
            }
            else
            {
                advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)obj->entries);
                obj_advance_motion((struct FieldObj *)(*slot));
                update_linked_pos((struct Obj *)(*slot), (struct Obj **)obj->entries, 0, 0);
            }
            break;
        }
        case 0x5C:
        {
            s8 *link;

            link = &mover->link238;
            if (*link == -1)
                *link = mover->default354;
            if (mover->sprite->unk2A == (obj->flagsFB >> 3) << (((u32)obj->flags20A << 30) >> 31))
                partner->sprite->unk6 = gScaleTable132c[obj->subB->sprite->unk23];
            if (partner->sprite->unk6 <= 0xFF)
                partner->unk23B = 0xFF;
            if (!(mover->sprite->flags12 & 8))
                break;
            partner->state4 = 0x5D;
            mover->state4 = 0x5D;
            ((struct StateLo3 *)&mover->stateBits214)->lo3 = 0;
            ((struct ModeBits12 *)&mover->sprite->flags12)->mode = 1;
            ((struct ModeBits12 *)&partner->sprite->flags12)->mode = 1;
            ((struct StateLo3 *)&partner->stateBits214)->lo3 = 3;
            obj_set_id((struct UnitObj *)partner, 0x1001);
            partner->sprite->unk6 = gSprite06Offsets[0] << 4;
            partner->sprite->unk4 = ZOOM_STEPS[0] << 4;
            obj->timer26E = 0;
            break;
        }
        case 0x5D:
        {
            struct PairSpr *sprite;
            s8 *steps;

            sprite = partner->sprite;
            steps = ZOOM_STEPS;
            sprite->unk4 = steps[(s16)obj->timer26E] << 4;
        }
            obj->timer26E += 1 << (((u32)obj->flags20A << 30) >> 31);
            if (obj->timer26E <= 0x10)
                break;
            partner->state4 = 0x5E;
            mover->state4 = 0x5E;
            ((struct StateLo3 *)&mover->stateBits214)->lo3 = 0;
            obj->timer26E = 0;
            obj->count270 = 0;
            ((struct Bit6 *)&mover->flags20D)->bit6 = 0;
            break;
        case 0x5E:
            partner->sprite->unk6 = gSprite06Offsets[(s16)obj->timer26E] << 4;
            if (partner->sprite->unk6 > 0xFF)
                partner->unk23B = 0;
            if (obj->timer26E <= 0x10)
                obj->timer26E += 1 << (((u32)obj->flags20A << 30) >> 31);
            obj->count270 += 0x400 << (((u32)obj->flags20A << 30) >> 31);
            if (obj->count270 <= 0x11FF)
                break;
            partner->state4 = 0x5F;
            mover->state4 = 0x5F;
            ((struct StateLo3 *)&mover->stateBits214)->lo3 = 1;
            mover->sprite->value20 = -((obj->flagsFB >> 3) << (((u32)obj->flags20A << 30) >> 31));
            ((struct Bit6 *)&mover->flags20D)->bit6 = 1;
            break;
        case 0x5F:
            partner->sprite->unk6 = gSprite06Offsets[(s16)obj->timer26E] << 4;
            if (partner->sprite->unk6 > 0xFF)
                partner->unk23B = 0;
            if (!(mover->stateBits214 & 7))
            {
                if (!(obj->flags209 & 0x40))
                {
                    s32 posZB = partner->posZ + partner->posZB - mover->posZ;

                    if (mover->posZB <= posZB)
                    {
                        mover->posZB = posZB;
                        mover->unk25C = -1;
                    }
                }
            }
            else if ((s16)obj->timer26E == 0xE)
            {
                ((struct StateLo3 *)&mover->stateBits214)->lo3 = 0;
                obj_set_id((struct UnitObj *)mover, 0x1002);
                ((struct Bit6 *)&mover->flags212)->bit6 = 0;
                obj_init_motion((struct FieldObj *)mover, 0, -1, -1);
                mover->unk24C = partner->posZ;
            }
            if (obj->timer26E <= 0x10)
            {
                obj->timer26E += 1 << (((u32)obj->flags20A << 30) >> 31);
                if (obj->timer26E <= 0x10)
                    break;
            }
            if (mover->unk25C != -1)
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
                partner->sprite->unk6 = 0x100;
                partner->unk23B = 0;
                if ((*slotA)->group54 == 0 && !(obj->flags209 & 0x40))
                {
                    ((struct Bit6 *)&mover->flags20D)->bit6 = 0;
                    contacts_obj_start_move((struct MoveObj *)mover, MOVE_BY_SPEED, 0, partner->posX / 0x100, partner->posY / 0x100,
                        (partner->posZ + partner->posZB) / 0x100, (u16)obj->move100);
                }
                partner->state4 = 0x60;
                mover->state4 = 0x60;
            }
            break;
        case 0x60:
            if ((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)mover) == 0 && (mover->posZB == 0 || mover->link01 != -1))
                || obj_flags_2b5_07_set((struct FieldObj *)mover) == 0)
            {
                if (obj_flags_2b5_07_set((struct FieldObj *)mover) == 1)
                {
                    mover->posX &= ~0xFF;
                    mover->posY &= ~0xFF;
                }
                obj_finish_move_step((struct FieldObj *)mover);
                {
                    struct PairFrames *fm = mover->frames;
                    partner->frames->byte0 = 0;
                    fm->byte0 = 0;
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
                obj->select20B &= 0x7F;
                ((struct Bit0 *)&obj->flags208)->b0 = 1;
                ((struct Action246 *)&obj->state246)->action = 0;
                ((struct Bit4 *)&obj->select20B)->bit4 = 0;
                update_linked_pos((struct Obj *)mover, (struct Obj **)obj->entries, 0, 0);
                pair_turn_and_sample((struct SceneObj *)obj, 0);
                if (mover->posZB < 0)
                    mover->posZB = 0;
            }
            else
            {
                advance_obj_motion((struct FieldObj *)mover, (struct ShapeRef **)obj->entries);
                obj_advance_motion((struct FieldObj *)mover);
                update_linked_pos((struct Obj *)mover, (struct Obj **)obj->entries, 0, 0);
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
