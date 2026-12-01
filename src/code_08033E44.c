#include "global.h"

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

struct HalfBit3
{
    u16 lo : 3;
    u16 bit3 : 1;
    u16 hi : 12;
};

struct HalfBit6
{
    u16 lo : 6;
    u16 bit6 : 1;
    u16 hi : 9;
};

struct PairSprite
{
    u8 filler0[0x06];
    u16 unk6;
    u8 filler8[0x12 - 0x08];
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 unk20;
    u8 unk21;               /* record group, see pair_state_a_49_4c */
    u8 filler22;
    u8 unk23;
    u8 filler24[0x2A - 0x24];
    s16 unk2A;
};

struct PairFrames
{
    u8 byte0;
    u8 filler1;
    u8 byte2;
    u8 filler3;
    u16 half4;
    u8 filler6[0x10 - 6];
    u8 byte10;
    u8 filler11;
    u8 byte12;
    u8 filler13[0x16 - 0x13];
    u8 byte16;
};

/* A 7-bit field in the low bits of a byte. */
struct Lo7Bits
{
    u8 lo7 : 7;
    u8 bit7 : 1;
} __attribute__((packed));

struct VtSlot
{
    s16 offset;
    u16 filler2;
    void (*fn)();
};

struct PairVtbl
{
    u8 filler0[0x38];
    struct VtSlot step38;
    u8 filler40[0x68 - 0x40];
    struct VtSlot step68;
};

struct PairEntry
{
    u8 filler0[0xC];
    s32 posX;
    s32 posY;
};

struct PairPart
{
    u8 filler0[2];
    u8 dir2;
    u8 filler3;
    u16 state4;
    u8 filler6[0xC - 6];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 unk18;              /* height above posZ */
    u8 filler1C[0x24 - 0x1C];
    u16 input24;
    u16 input26;
    u8 filler28;
    s8 unk29;
    u8 filler2A[0x34 - 0x2A];
    s32 unk34;              /* saved posX, posY, posZ, unk18 */
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 unk54;
    u8 filler55[0x20B - 0x55];
    u8 flags20B;
    u8 flags20C;
    u8 flags20D;
    u8 filler20E[0x20F - 0x20E];
    u8 flags20F;
    u8 flags210;
    u8 filler211;
    u8 flags212;
    u8 filler213;
    u8 state214;
    u8 filler215[0x23B - 0x215];
    u8 unk23B;
    u8 filler23C[0x23E - 0x23C];
    u16 move23E;            /* copies of PairObj.move100 */
    u8 filler240[0x258 - 0x240];
    s32 unk258;
    u8 filler25C[0x260 - 0x25C];
    u16 move260;
    u8 filler262[0x294 - 0x262];
    struct PairSprite *sprite294;
    u8 filler298[0x338 - 0x298];
    struct PairVtbl *vt338;
    u8 filler33C[0x33E - 0x33C];
    s8 index33E;
    u8 filler33F[0x351 - 0x33F];
    u8 flags351;
    u8 mode352;
    u8 filler353[0x355 - 0x353];
    s8 flags355;
    u8 filler356[0x358 - 0x356];
    u8 flags358;
    u8 filler359;
    u8 flags35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct PairFrames *frames368;
    struct PairSprite *attached36C;
    u8 filler370[0x388 - 0x370];
    struct PairPart *partner388;
};

struct PairObj
{
    u8 filler0[0x28];
    struct PairEntry *entries[12];
    u8 filler58[0xD0 - 0x58];
    u16 *keysD0;
    u8 fillerD4[0xFB - 0xD4];
    u8 flagsFB;
    u8 filler0FC[0x100 - 0xFC];
    s16 move100;
    u8 filler102[0x10B - 0x102];
    u8 range10B;
    u8 filler10C[0x12A - 0x10C];
    u8 mode12A;
    u8 filler12B[0x200 - 0x12B];
    struct PairPart *subA;
    struct PairPart *subB;
    u32 flags208;
    u8 filler20C[0x246 - 0x20C];
    u8 state246;
    u8 filler247[0x248 - 0x247];
    u16 pixX;
    u16 pixY;
    s16 relX;
    s16 relY;
    u8 filler250[0x26A - 0x250];
    u16 flags26A : 7;
    u16 entryIdx26A : 6; /* bits 7-12: an entry index */
    u16 flags26A_hi : 3;
    u8 filler26C[0x26E - 0x26C];
    u16 timer26E;
    u8 filler270[0x272 - 0x270];
    u16 timer272;
};

/* A 24.8 fixed-point position word: its fraction byte and whole pixels. */
struct PosFrac
{
    u32 frac : 8;
    u32 pix : 24;
};

struct Lo3Bits
{
    u8 lo3 : 3;
};

struct ModeBits
{
    u8 unk0 : 1;
    u8 mode : 2;
};

struct BitsLo5
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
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

struct Bits1
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct Bits3
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 rest : 5;
};

/* PairPart.input24 read as a halfword: a two-bit field at bit 7 */
struct Input24Half
{
    u32 lo : 7;
    u32 b7 : 2;
    u32 hi : 7;
} __attribute__((packed, aligned(2)));

/* PairPart.input24 read as a word: two-bit fields at bits 7 and 15 */
struct Input24Bits
{
    u32 lo : 7;
    u32 b7 : 2;
    u32 mid : 6;
    u32 b15 : 2;
    u32 hi : 15;
};

/* PairPart word 0x20C: bits 15-17 */
struct Move20CBits
{
    u32 lo : 15;
    u32 kind : 3;
    u32 hi : 14;
};


/* Starts a jump: the launch speed that reaches `height` pixels under `gravity` (-1: the object's defaults). */
void motion_obj_set_move_target(void *obj, s32 height, s32 gravity, s32 speed);
/* Moves obj in a straight line to pixel (x, y, z) (by it when relative == 1); kind: enum MoveKind. */
void contacts_obj_start_move(void *obj, s32 kind, s32 relative, s32 x, s32 y, s32 z, s32 speedOrFrames);

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* PairObj.flagsFB bit 2: half gravity, slower jumps */
#define PAIR_SLOW_JUMP 4
/* the gravity of a pair jump, halved by PAIR_SLOW_JUMP */
#define PAIR_JUMP_GRAVITY 0xEE
void set_slot_value(u32 id, s32 value);
void update_pair_facing(void *obj, u32 reset, u32 enable);
void obj_set_id(void *sub, u32 id);
void obj_setup_aux_1045(void *sub);
void obj_shift_state_slots(void *sub);
void advance_anim_frame(void *obj, void *sub, u32 a, u32 b);
void obj_set_active(void *entry, u32 zero);
void obj_set_sprite_link(void *entry, u32 zero);
void pair_turn_and_sample(void *obj, u32 zero);

/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct PairObj *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((which & 2) != 0)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, (((u32)((u8 *)obj)[0x208]) << 27) >> 31, 0);
    }
}

/*
 * A and B start state 0x40 (B jumps onto A): the pair keeps B's pixel spot, and B jumps
 * 20 pixels plus the height A stands above it, landing on A's spot in MOVE_BY_FRAMES
 * (12 frames, 18 when slow).
 */
void sub_08033E44(struct PairObj *obj)
{
    u32 bit3 = 8;
    struct PairPart **slotA;
    struct PairPart **slotB;
    struct PairPart *subA;
    struct PairPart *subB;
    struct PairPart *subA2;
    struct PairPart *subB2;
    struct PairPart *subA3;
    struct PairPart *subB3;
    struct PairPart *jumper;
    s32 jumpHeight;
    u32 gravity;

    update_pair_facing(obj, 1, 1);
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
    motion_obj_set_move_target(jumper, jumpHeight, gravity, obj->move100);
    contacts_obj_start_move(*slotB, MOVE_BY_FRAMES, 0, (*slotA)->posX / 0x100, (*slotA)->posY / 0x100, 0,
        (obj->flagsFB & PAIR_SLOW_JUMP) ? 18 : 12);
    ((struct HalfBit7 *)&((u8 *)obj)[0x20B])->bit7 = 1;
    set_slot_value(0x2B, -1);
}

void motion_obj_step_motion(void *obj);
void obj_load_record(void *rec, u32 a, s32 b, u32 c, u32 d);
u8 overlaps_entry_lists(void *obj, void *sub);
u8 obj_flags_2b5_07_set(void *sub);
void obj_finish_move_step(void *sub);
void advance_obj_motion(void *sub, void *entries);
void obj_advance_motion(void *sub);
void update_linked_pos(void *sub, void *entries, u8 a, u8 b);
void obj_scan_contacts(void *sub, void *contacts, s32 range);
u8 obj_probe_ledge(void *sub);
void pair_call_entry_routine(struct PairObj *obj, struct PairPart *sub);
void sub_08033BAC(struct PairObj *obj, struct PairPart *sub);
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
        struct PairPart **slot;
        struct PairPart **slotB;
        struct PairPart *subA;
        struct PairPart *subB;
        struct PairSprite *sprite;

        slot = &obj->subB;
        motion_obj_step_motion(*slot);
        if (!(((u8 *)obj)[0x209] & 0x40))
        {
            struct PairPart *jumper = *slot;

            if (jumper->posZ + jumper->unk18 < obj->subA->posZ + obj->subA->unk18)
                jumper->unk18 = obj->subA->posZ + obj->subA->unk18 - jumper->posZ;
        }
        slotB = &obj->subB;
        sprite = (*slotB)->sprite294;
        if (sprite->unk2A == obj->flagsFB >> 3)
        {
            if (sprite->unk23 == 3)
            {
                struct PairPart **slotA = &obj->subA;

                ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 4;
                obj_set_id(*slotA, 0x1042);
            }
            if ((*slotB)->sprite294->unk23 == 6)
            {
                struct PairPart **slotA = &obj->subA;

                ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 3;
                obj_set_id(*slotA, 0x1043);
                ((struct ByteBit6 *)&(*slotA)->mode352)->bit6 = 1;
            }
            obj->subA->sprite294->unk6 = gTableKindHalf[(*slotB)->sprite294->unk23];
        }
        slot = &obj->subB;
        if (!((*slot)->sprite294->flags12 & 8))
            break;
        obj->timer26E = 20;
        obj_load_record((*slot)->sprite294, (*slot)->sprite294->unk21 + 5, 0, 0, 0);
        subB = *slot;
        subA = obj->subA;
        subA->state4 = 0x3C;
        subB->state4 = 0x3C;
        break;
    }
    case 0x3C:
    {
        struct PairPart **slotA;
        struct PairPart **slotB;
        struct PairPart *subA;
        struct PairPart *subB;
        struct PairPart *subA2;
        struct PairPart *subB2;
        s32 move;

        if (--obj->timer26E != 0)
            break;
        slotB = &obj->subB;
        ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 3;
        obj_set_id(*slotB, 0x1001);
        subB = *slotB;
        slotA = &obj->subA;
        subA = *slotA;
        move = obj->move100 >> (((u32)obj->flagsFB << 29) >> 31);
        subA->move23E = move;
        subB->move23E = move;
        subA->move260 = move;
        subB->move260 = move;
        ((struct ByteBit6 *)&(*slotB)->flags212)->bit6 = 0;
        (*slotA)->sprite294->unk6 = 0x100;
        ((struct ByteBit6 *)&(*slotB)->flags20D)->bit6 = 0;
        if (!(((u8 *)obj)[0x209] & 0x40))
            contacts_obj_start_move(*slotB, MOVE_BY_SPEED, 0, (*slotA)->posX / 0x100, (*slotA)->posY / 0x100,
                (*slotA)->posZ / 0x100, (u16)obj->move100);
        subB2 = obj->subB;
        subA2 = obj->subA;
        subA2->state4 = 0x3D;
        subB2->state4 = 0x3D;
        break;
    }
    case 0x3D:
    {
        struct PairPart **slot;

        slot = &obj->subB;
        if ((overlaps_entry_lists(obj, *slot) == 0 && (*slot)->unk18 == 0) || obj_flags_2b5_07_set(*slot) == 0)
        {
            struct PairPart **slotA;
            struct PairPart **slotB;
            struct PairPart *subA;
            struct PairPart *subB;
            struct PairPart *subA2;
            struct PairPart *subB2;
            struct PairPart *subA3;
            struct PairPart *subB3;
            struct PairPart *subA4;
            struct PairPart *subB4;
            s32 move;

            slotB = &obj->subB;
            if (obj_flags_2b5_07_set(*slotB) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_finish_move_step(*slotB);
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
            pair_turn_and_sample(obj, 0);
            if (((u8 *)obj)[0x20A] & 2)
                sub_08033BAC(obj, *slotA);
        }
        else
        {
            advance_obj_motion(*slot, obj->entries);
            obj_advance_motion(*slot);
            update_linked_pos(*slot, obj->entries, 0, 0);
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
        struct PairPart *ledger;
        struct PairPart **slot;
        struct PairPart *sub;
        struct VtSlot *entry;

        ledger = obj->subA;
        if (ledger->flags35B & 0x10)
        {
            obj_scan_contacts(ledger, (u8 *)obj + 0x30, obj->range10B - 2);
            if (obj_probe_ledge(ledger) != 0)
            {
                struct PairFrames *frames = ledger->frames368;

                if (frames->byte0 != 7)
                    ((struct Lo7Bits *)&frames->byte16)->lo7 |= 1;
            }
        }
        slot = &obj->subB;
        motion_obj_step_motion(*slot);
        advance_obj_motion(*slot, obj->entries);
        if (((u8 *)obj)[0x20A] & 2)
        {
            motion_obj_step_motion(*slot);
            advance_obj_motion(*slot, obj->entries);
        }
        pair_call_entry_routine(obj, *slot);
        obj_advance_motion(*slot);
        sub = *slot;
        entry = &sub->vt338->step68;
        entry->fn((u8 *)sub + entry->offset);
        update_linked_pos(*slot, obj->entries, 0, 0);
        switch ((s16)(*slot)->state4)
        {
        case 0x40:
        {
            struct PairPart **slotB;
            struct PairPart *subB;

            slotB = &obj->subB;
            subB = *slotB;
            if (subB->unk258 < 0)
            {
                obj->subA->state4 = 0x41;
                subB->state4 = 0x41;
            }
            subB = *slotB;
            if ((((struct Input24Half *)&subB->input24)->b7 & 1) || (((struct Input24Bits *)&subB->input24)->b15 & 1))
            {
                obj->subA->state4 = 0x43;
                subB->state4 = 0x43;
                obj_finish_move_step(*slotB);
            }
            else if (subB->input24 & 0x7878)
            {
                obj->subA->state4 = 0x42;
                subB->state4 = 0x42;
                obj_finish_move_step(*slotB);
            }
            break;
        }
        case 0x41:
        {
            struct PairPart **slotB;
            struct PairPart **slotA;
            struct PairPart **slotB2;
            struct PairPart *subA;
            struct PairPart *subB;
            u8 stuck;

            slotB = &obj->subB;
            stuck = obj_flags_2b5_07_set(*slotB);
            if (stuck != 0)
                break;
            motion_obj_set_move_target(*slotB, 0x14, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
            contacts_obj_start_move(*slotB, MOVE_BY_FRAMES, 0, (s16)obj->pixX, (s16)obj->pixY, 0,
                (obj->flagsFB & PAIR_SLOW_JUMP) ? 18 : 12);
            slotA = &obj->subA;
            (*slotA)->unk23B = 0;
            slotB2 = &obj->subB;
            ((struct Move20CBits *)&(*slotB2)->flags20C)->kind = 1;
            ((struct Lo3Bits *)&(*slotB2)->state214)->lo3 = 2;
            subB = *slotB2;
            subA = *slotA;
            subA->state4 = 0x44;
            subB->state4 = 0x44;
            break;
        }
        case 0x42:
        case 0x44:
        {
            struct PairPart *subB = obj->subB;

            if (subB->unk258 < 0)
            {
                subB->state4++;
                obj->subA->state4++;
            }
        }
        case 0x43:
        case 0x45:
        {
            struct PairPart **slotA;
            struct PairPart **slotB;
            struct PairPart *subA;
            struct PairPart *subB;
            struct PairPart *subA2;
            struct PairPart *subB2;
            struct PairPart *subA3;
            struct PairPart *subB3;
            struct PairPart *subA4;
            struct PairPart *subB4;
            s32 move;

            slotB = &obj->subB;
            subB = *slotB;
            if (subB->unk18 > 0 && subB->unk29 == -1)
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
            ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 3;
            obj_finish_move_step(*slotB);
            subB4 = *slotB;
            subA4 = *slotA;
            move = 0x100 >> (((u32)obj->flagsFB << 29) >> 31);
            subA4->move23E = move;
            subB4->move23E = move;
            subA4->move260 = move;
            subB4->move260 = move;
            ((u8 *)obj)[0x20B] &= 0x7F;
            pair_turn_and_sample(obj, 0);
            if (((u8 *)obj)[0x20A] & 2)
                sub_08033BAC(obj, *slotA);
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
void sub_08034710(struct PairObj *obj, struct PairPart *sub)
{
    obj_set_active(obj->entries[sub->index33E], 0);
    obj_set_sprite_link(obj->entries[sub->index33E], 0);
    obj->entryIdx26A = sub->index33E;
    update_pair_facing(obj, 1, 1);
    sub->frames368->byte0 = 9;
    sub->state4 = 0x46;
    sub->flags351 |= 0x40;
    if ((((u8 *)obj)[0x208] & 0x10) != 0)
    {
        sub->partner388->frames368->byte0 = 9;
        sub->partner388->flags351 |= 0x40;
    }
    ((struct BitsB4 *)&sub->flags35B)->bit4 = 0;
    ((struct BitsB4 *)&sub->flags35B)->bit6 = 1;
    ((struct BitsLo5 *)&sub->flags20D)->bit5 = 0;
    ((struct Bits3 *)&sub->flags210)->b1 = 1;
    ((struct Bits3 *)&sub->flags210)->b2 = 1;
    sub->flags351 |= 0x80;
    ((u8 *)obj)[0x20B] |= 0x80;
    ((struct BitsLo6 *)&sub->mode352)->bit6 = 0;
    sub->posX = obj->entries[sub->index33E]->posX;
    sub->posY = obj->entries[sub->index33E]->posY;
    sub->flags355 = 4;
    obj_set_id(sub, 0x1045);
    ((struct BitsMid246 *)&obj->state246)->mid = 4;
    pair_turn_and_sample(obj, 0);
    set_slot_value(0x38, -1);
}

/* Sets up sub-part `part` of pair `pair` for its state 0x48: faces the pair, marks the part, and when
   the pair's flag 0x10 is set also marks the part's partner. Then it sets the part's object id and move
   target, and sets its attached values; the pair's flag 0x80 and slot 0x46 are set last. */
void sub_08034884(struct PairObj *pair, struct PairPart *part)
{
    update_pair_facing(pair, 1, 1);
    part->state4 = 0x48;
    ((struct BitsLo6 *)&part->flags351)->bit6 = 1;
    if ((((u8 *)pair)[0x208] & 0x10) != 0)
    {
        if ((part->mode352 & 0x80) != 0)
        {
            pair_shift_advance(pair, 2);
        }
        ((struct BitsLo6 *)&part->partner388->flags351)->bit6 = 1;
    }
    obj_set_id(part, 0x1002);
    motion_obj_set_move_target(part, 0x18, 0x75, pair->move100);
    obj_setup_aux_1045(part);
    part->attached36C->unk20 = (pair->flagsFB >> 3) << ((((u32)((u8 *)pair)[0x20A]) << 30) >> 31);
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
    struct PairPart **slotA;
    struct PairPart **slotB;
    struct PairPart *subA;
    struct PairPart *subB;
    struct PairPart *subA2;
    struct PairPart *subB2;
    struct PairPart *subA3;
    struct PairPart *subB3;
    struct Bit3Byte { u8 lo3 : 3; u8 bit3 : 1; u8 rest : 4; };
    u32 bit6 = 0x40;

    update_pair_facing(obj, 1, 1);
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
    ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 4;
    obj_set_id(*slotB, 0x1025);
    ((struct ModeBits *)&(*slotB)->sprite294->flags12)->mode = 1;
    ((struct ByteBit6 *)&(*slotB)->flags212)->bit6 = 1;
    (*slotB)->sprite294->unk20 = (obj->flagsFB >> 3) << ((((u32)((u8 *)obj)[0x20A]) << 30) >> 31);
    ((u8 *)obj)[0x20B] |= 0x80;
    set_slot_value(0x3C, -1);
}

/*
 * A and B start state 0x51 (B jumps onto A): A takes object id 0x1045, the pair keeps B's pixel
 * spot and B's offset from A, and B jumps 26 pixels plus the height A stands above it, landing on
 * A's spot in MOVE_BY_FRAMES (10 frames, 16 when slow).
 */
void sub_08034A70(struct PairObj *obj)
{
    struct PairPart **slotA;
    struct PairPart **slotB;
    struct PairPart *subA;
    struct PairPart *subB;
    struct PairPart *subA2;
    struct PairPart *subB2;
    struct PairPart *subA3;
    struct PairPart *subB3;
    struct PairPart *jumper;
    struct PairFrames *framesA;
    struct PairFrames *framesB;
    s32 jumpHeight;
    u32 gravity;

    update_pair_facing(obj, 1, 1);
    slotA = &obj->subA;
    obj_set_id(*slotA, 0x1045);
    ((struct Bits1 *)&obj->state246)->b1 = 0;
    slotB = &obj->subB;
    obj->pixX = (*slotB)->posX / 0x100;
    obj->pixY = (*slotB)->posY / 0x100;
    obj->relX = obj->pixX - (*slotA)->posX / 0x100;
    obj->relY = obj->pixY - (*slotA)->posY / 0x100;
    framesB = (*slotB)->frames368;
    framesA = (*slotA)->frames368;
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
    motion_obj_set_move_target(jumper, jumpHeight, gravity, obj->move100);
    contacts_obj_start_move(*slotB, MOVE_BY_FRAMES, 0, (*slotA)->posX / 0x100, (*slotA)->posY / 0x100, 0,
        (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
    ((struct HalfBit7 *)&((u8 *)obj)[0x20B])->bit7 = 1;
    set_slot_value(0x2B, -1);
}


void unlink_d54(void *ctl);
void pair_b_state_4d_64_step(struct PairObj *obj);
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
        struct PairPart **bSlot;
        struct PairPart **slotA;
        struct PairPart **slotB;
        struct PairPart *subA;
        struct PairPart *subB;
        struct PairSprite *bSprite;

        bSlot = &obj->subB;
        motion_obj_step_motion(*bSlot);
        if (((u8 *)obj)[0x20A] & 2)
            motion_obj_step_motion(*bSlot);
        if (!(((u8 *)obj)[0x209] & 0x40))
        {
            struct PairPart *jumper = *bSlot;

            if (jumper->posZ + jumper->unk18 < obj->subA->posZ + obj->subA->unk18)
                jumper->unk18 = obj->subA->posZ + obj->subA->unk18 - jumper->posZ;
        }
        slotB = &obj->subB;
        bSprite = (*slotB)->sprite294;
        if (bSprite->unk23 != 3)
            break;
        if (bSprite->unk2A > (u32)(obj->flagsFB >> 3))
            break;
        obj->timer26E = 20;
        obj_load_record((*slotB)->sprite294, (*slotB)->sprite294->unk21 + 10, 0, 0, 0);
        slotA = &obj->subA;
        obj_set_id(*slotA, 0x1002);
        obj_setup_aux_1045(*slotA);
        subB = *slotB;
        subA = *slotA;
        subA->state4 = 0x4A;
        subB->state4 = 0x4A;
        break;
    }
    case 0x4A:
    {
        struct PairPart **slotA;
        struct PairPart **slotB;
        struct PairPart *subA;
        struct PairPart *subB;
        struct PairPart *subA2;
        struct PairPart *subB2;
        u16 timer;

        timer = obj->timer26E;
        obj->timer26E = timer - 1;
        if (((u8 *)obj)[0x20A] & 2)
            obj->timer26E = timer - 2;
        if ((s16)obj->timer26E > 0)
            break;
        slotB = &obj->subB;
        ((struct Lo3Bits *)&(*slotB)->state214)->lo3 = 3;
        obj_set_id(*slotB, 0x1001);
        ((struct ByteBit6 *)&(*slotB)->flags212)->bit6 = 0;
        slotA = &obj->subA;
        ((struct Lo3Bits *)&(*slotA)->state214)->lo3 = 3;
        unlink_d54((*slotA)->attached36C);
        (*slotA)->flags351 &= 0x7F;
        ((struct ByteBit6 *)&(*slotB)->flags20D)->bit6 = 0;
        subB = *slotB;
        subA = *slotA;
        subA->move23E = obj->move100;
        subB->move23E = obj->move100;
        subA->move260 = obj->move100;
        subB->move260 = obj->move100;
        if (!(((u8 *)obj)[0x209] & 0x40))
            contacts_obj_start_move(*slotB, MOVE_BY_SPEED, 0, (*slotA)->posX / 0x100, (*slotA)->posY / 0x100,
                (*slotA)->posZ / 0x100, (u16)obj->move100);
        subB2 = obj->subB;
        subA2 = obj->subA;
        subA2->state4 = 0x4B;
        subB2->state4 = 0x4B;
        break;
    }
    case 0x4B:
    {
        struct PairPart **slot;

        slot = &obj->subB;
        if ((overlaps_entry_lists(obj, *slot) == 0 && (*slot)->unk18 == 0) || obj_flags_2b5_07_set(*slot) == 0)
        {
            struct PairPart **slotA;
            struct PairPart **slotB;
            struct PairPart *subA;
            struct PairPart *subB;
            struct PairPart *subA2;
            struct PairPart *subB2;
            struct PairPart *subA3;
            struct PairPart *subB3;
            struct PairFrames *framesA;
            struct PairFrames *framesB;

            slotB = &obj->subB;
            if (obj_flags_2b5_07_set(*slotB) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_finish_move_step(*slotB);
            ((u8 *)obj)[0x208] |= 1;
            ((struct BitsMid246 *)&obj->state246)->mid = 0;
            ((struct BitsLo5 *)&(*slotB)->flags20D)->bit5 = 0;
            ((struct BitsLo5 *)&(*slotB)->flags20D)->bit6 = 1;
            ((struct Bits1 *)&(*slotB)->flags35A)->b1 = 0;
            ((u8 *)obj)[0x20B] &= 0x7F;
            pair_turn_and_sample(obj, 0);
            framesB = (*slotB)->frames368;
            slotA = &obj->subA;
            framesA = (*slotA)->frames368;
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
            (*slotA)->frames368->byte10 = (*slotA)->frames368->byte12;
            (*slotA)->frames368->byte12 = 0xFF;
            advance_anim_frame(obj, *slotA, 0, 0);
        }
        else
        {
            advance_obj_motion(*slot, obj->entries);
            obj_advance_motion(*slot);
            update_linked_pos(*slot, obj->entries, 0, 0);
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
 * A and B start state 0x56 (B hops back off A, undoing sub_08034A70): B jumps 4 pixels and moves
 * by the offset the pair saved (relX, relY) in MOVE_BY_FRAMES (10 frames, 16 when slow). A's
 * unk23B is cleared, B gets flags20F bit 2, the pair clears flags208 bits 15-16. Plays sound 0x2B.
 */
void sub_08034FFC(struct PairObj *obj)
{
    struct PairPart **slotA;
    struct PairPart **slotB;
    struct PairPart *jumper = obj->subB;
    u32 flags;
    struct PairPart *subA;
    struct PairPart *subB;
    u32 gravity = PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31);
    motion_obj_set_move_target(jumper, 4, gravity, obj->move100);
    contacts_obj_start_move(obj->subB, MOVE_BY_FRAMES, 1, obj->relX, obj->relY, 0,
        (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
    slotA = &obj->subA;
    (*slotA)->unk23B = 0;
    slotB = &obj->subB;
    flags = (*slotB)->flags20F;
    flags |= 4;
    (*slotB)->flags20F = flags;
    subB = *slotB;
    subA = *slotA;
    subA->state4 = 0x56;
    subB->state4 = 0x56;
    obj->flags208 &= 0xFFFE7FFF;
    ((u8 *)obj)[0x20B] |= 0x80;
    set_slot_value(0x2B, -1);
}

/* a count355 value and the record to load when the counter reaches it */
struct CountRecord
{
    u16 count;
    u16 record;
};

extern const u8 gNibbleDirTable[];
extern const struct CountRecord gCountRecordTable[];
u8 find_obj_contact(void *sub, u32 mode, void *entries, u32 range);
u8 probe_obj_cells(void *sub, u32 mode);
void obj_start_state(void *sub);
void obj_enter_stage3_unlink(void *sub);
void sound_stop_song(u32 song);
void obj_reset_move_state(void *sub);
u8 obj_test_mode(struct PairObj *obj, u32 mode);
void reset_slot_50(struct PairObj *obj);
void obj_enter_stage4_slot(void *sub, u32 slot);
void obj_enter_stage4_aux(void *sub);
s32 obj_compare_depth(void *sub, void *other);

/* Pair jump, the second half: the pair's B part (subB) runs its own states (0x51 to 0x57, and the
   counts of 5 to 12 for the landing and the timed actions) while subA follows it. 0x55 carries
   subB along with subA's movement and runs the stage that matches its frame; 0x54 and 0x57
   end the jump and reset both parts. */
void pair_b_state_step(struct PairObj *obj)
{
    struct PairPart **slotB;

    switch ((s16)obj->subB->state4)
    {
    case 0x51:
    case 0x52:
    case 0x53:
    case 0x54:
    case 0x56:
    case 0x57:
    {
        struct PairPart **slot = &obj->subB;

        motion_obj_step_motion(*slot);
        advance_obj_motion(*slot, obj->entries);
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
        struct PairPart **slotA = &obj->subA;
        struct PairPart *subA;
        struct VtSlot *entry;

        pair_call_entry_routine(obj, *slotA);
        obj_advance_motion(*slotA);
        subA = *slotA;
        entry = &subA->vt338->step68;
        entry->fn((u8 *)subA + entry->offset);
        update_linked_pos(*slotA, obj->entries, 0, 0);
    }

    switch ((s16)obj->subB->state4)
    {
    case 5:
    {
        struct PairPart **slotB2;
        struct PairPart *subB;
        struct PairPart *subB2;
        struct PairSprite *sprite;
        u32 group;
        u32 kind;
        u32 record;

        slotB2 = &obj->subB;
        if (find_obj_contact(*slotB2, 0, obj->entries, obj->range10B) == 0)
        {
            if (probe_obj_cells(*slotB2, 0) != 0)
                (*slotB2)->state4 = ((*slotB2)->sprite294->unk23 == 3) ? 6 : 7;
        }
        else
        {
            (*slotB2)->state4 = ((*slotB2)->sprite294->unk23 == 3) ? 8 : 9;
        }
        slotB = &obj->subB;
        subB = *slotB;
        if (subB->sprite294->flags12 & 8)
            subB->state4 = 7;
        subB2 = *slotB;
        if ((s16)subB2->state4 == 5)
            break;
        sprite = subB2->sprite294;
        group = sprite->unk21;
        kind = sprite->unk23;
        record = group + 5;
        if (kind == 3)
            record += 5;
        obj_load_record(sprite, record, 0, 0, 0);
        (*slotB)->flags355 = 20;
        break;
    }
    case 6:
    case 7:
    case 8:
    case 9:
    {
        struct PairPart *subB;
        s8 *count;

        slotB = &obj->subB;
        subB = *slotB;
        if ((s16)subB->state4 > 7)
            subB->state4 -= 2;
        count = &(*slotB)->flags355;
        if (*count == 0)
            break;
        if (--*count != 0)
            break;
        obj_start_state(*slotB);
        (*slotB)->state4 = 0x55;
        ((struct ByteBit6 *)&obj->subA->flags351)->bit6 = 0;
        break;
    }
    case 10:
    {
        s8 *count;
        u16 *keys;
        struct PairPart *subB;

        count = &obj->subB->flags355;
        if (*count <= 0x3B)
        {
            const struct CountRecord *rec;
            u32 i;

            (*count)++;
            rec = gCountRecordTable;
            for (i = 0; i < 4; i++, rec++)
            {
                if (rec->count == obj->subB->flags355)
                {
                    obj_load_record(obj->subB->attached36C, rec->record, 0, 0, 0);
                    if (obj->subB->flags355 == 0x3B)
                    {
                        sound_stop_song(obj->subB->unk54 == 0 ? 0x157 : 0x87);
                        set_slot_value(obj->subB->unk54 == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        keys = obj->keysD0;
        slotB = &obj->subB;
        if (*keys & (*slotB)->frames368->half4)
            break;
        subB = *slotB;
        if (subB->flags355 <= 0x3B)
        {
            obj_enter_stage3_unlink(subB);
            (*slotB)->state4 = 0x55;
            ((struct ByteBit6 *)&obj->subA->flags351)->bit6 = 0;
            break;
        }
        sound_stop_song(subB->unk54 == 0 ? 0x158 : 0x156);
        (*slotB)->state4 = 0xB;
        (*slotB)->vt338->step38.fn((u8 *)*slotB + (*slotB)->vt338->step38.offset, 1);
        ((struct ModeBits *)&(*slotB)->sprite294->flags12)->mode = 1;
        set_slot_value((*slotB)->unk54 == 0 ? 0x9C : 0x9A, -1);
        break;
    }
    case 11:
    {
        struct PairPart **slotB2;
        struct PairPart *subB;

        slotB = &obj->subB;
        subB = *slotB;
        if (!(subB->sprite294->flags12 & 8))
            break;
        if (find_obj_contact(subB, 1, obj->entries, obj->range10B) != 0 || probe_obj_cells(*slotB, 1) != 0)
            (*slotB)->flags355 = 5;
        else
            (*slotB)->flags355 = 0x28;
        slotB2 = &obj->subB;
        ((struct Lo3Bits *)&(*slotB2)->state214)->lo3 = 0;
        (*slotB2)->state4 = 0xC;
        obj_load_record((*slotB2)->attached36C, 5, 0, 0, 0);
        ((struct ModeBits *)&(*slotB2)->attached36C->flags12)->mode = 1;
        break;
    }
    case 12:
    {
        struct PairSprite *sprite;
        s8 *count;

        sprite = obj->subB->attached36C;
        if (sprite->unk21 == 5 && (sprite->flags12 & 8))
            obj_load_record(sprite, 6, 0, 0, 0);
        slotB = &obj->subB;
        count = &(*slotB)->flags355;
        if (*count == 0)
            break;
        if (--*count != 0)
            break;
        obj_enter_stage3_unlink(*slotB);
        (*slotB)->state4 = 0x55;
        ((struct ByteBit6 *)&obj->subA->flags351)->bit6 = 0;
        break;
    }
    }

    {
        struct PairPart **slotB3 = &obj->subB;
        struct PairPart *subB;
        struct VtSlot *entry;

        pair_call_entry_routine(obj, *slotB3);
        obj_advance_motion(*slotB3);
        subB = *slotB3;
        entry = &subB->vt338->step68;
        entry->fn((u8 *)subB + entry->offset);
        update_linked_pos(*slotB3, obj->entries, 0, 0);

        switch ((s16)(*slotB3)->state4)
        {
        case 0x51:
        {
            struct PairPart **slot;
            struct PairPart *part;

            slot = &obj->subB;
            part = *slot;
            if (part->unk258 < 0)
            {
                obj->subA->state4 = 0x52;
                part->state4 = 0x52;
            }
            part = *slot;
            if ((((struct Input24Half *)&part->input24)->b7 & 1) || (((struct Input24Bits *)&part->input24)->b15 & 1))
            {
                obj->subA->state4 = 0x54;
                part->state4 = 0x54;
                obj_finish_move_step(*slot);
            }
            else if (part->input24 & 0x7878)
            {
                obj->subA->state4 = 0x53;
                part->state4 = 0x53;
                obj_finish_move_step(*slot);
            }
            break;
        }
        case 0x52:
        {
            struct PairPart **slotB2;
            struct PairPart *jumper;
            struct PairPart *subA;
            struct PairPart *part;

            slotB2 = &obj->subB;
            jumper = *slotB2;
            if (jumper->posZ + jumper->unk18 <= obj->subA->posZ + obj->subA->unk18 + 0x1600)
                jumper->unk18 = obj->subA->posZ + obj->subA->unk18 + 0x1600 - jumper->posZ;
            if (obj_flags_2b5_07_set(*slotB2) != 0)
                break;
            obj_reset_move_state(*slotB2);
            (*slotB2)->unk18 = obj->subA->unk18 + 0x1700;
            ((u8 *)obj)[0x20B] &= 0x7F;
            ((struct Bits3 *)&(*slotB2)->flags20F)->b2 = 0;
            obj->flags208 = (obj->flags208 & 0xFFFE7FFF) | 0x10000;
            part = *slotB2;
            subA = obj->subA;
            subA->state4 = 0x55;
            part->state4 = 0x55;
            break;
        }
        case 0x55:
        {
            struct PairPart *part;

            obj->subB->posX += obj->subA->posX - obj->subA->unk34;
            obj->subB->posY += obj->subA->posY - obj->subA->unk38;
            obj->subB->posZ += obj->subA->posZ - obj->subA->unk3C;
            obj->subB->unk18 += obj->subA->unk18 - obj->subA->unk40;
            if (obj->mode12A != 2)
                break;
            if (obj_test_mode(obj, 0))
                reset_slot_50(obj);
            if (!obj_test_mode(obj, 1))
                break;
            part = obj->subB;
            switch (part->frames368->byte2)
            {
            case 1:
                obj_enter_stage4_slot(part, (obj->flagsFB >> 2) & 1);
                ((struct ByteBit6 *)&obj->subA->flags351)->bit6 = 1;
                break;
            case 2:
                obj_enter_stage4_aux(part);
                ((struct ByteBit6 *)&obj->subA->flags351)->bit6 = 1;
                break;
            case 9:
                sub_08034FFC(obj);
                break;
            }
            break;
        }
        case 0x53:
        case 0x56:
        {
            struct PairPart *part = obj->subB;

            if (part->unk258 < 0)
            {
                part->state4++;
                obj->subA->state4++;
            }
        }
        case 0x54:
        case 0x57:
        {
            u8 *state;
            struct PairPart **slotB4;
            struct PairPart **slotA2;
            struct PairFrames *framesA;
            struct PairFrames *framesB;
            struct PairPart *part;
            struct PairPart *subA;
            struct PairPart *subB1;
            struct PairPart *subA2;
            struct PairPart *subB2;
            struct PairPart *subA3;
            struct PairPart *subB3;

            state = &obj->state246;
            if (!(*state & 2))
            {
                if (obj_compare_depth(obj->subB, obj->subA) != 0)
                {
                    obj->subB->posX = obj->subB->unk34;
                    obj->subB->posY = obj->subB->unk38;
                    obj->subB->posZ = obj->subB->unk3C;
                    obj->subB->unk18 = obj->subB->unk40;
                    obj_finish_move_step(obj->subB);
                    ((struct Bits1 *)state)->b1 = 1;
                }
            }
            slotB4 = &obj->subB;
            part = *slotB4;
            if (part->unk18 > 0 && part->unk29 == -1)
                break;
            obj_finish_move_step(part);
            obj_reset_move_state(*slotB4);
            framesB = (*slotB4)->frames368;
            slotA2 = &obj->subA;
            framesA = (*slotA2)->frames368;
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
            ((struct Lo3Bits *)&(*slotB4)->state214)->lo3 = 3;
            obj_set_id(*slotA2, 0x1046);
            ((u8 *)obj)[0x20B] &= 0x7F;
            pair_turn_and_sample(obj, 0);
            if (((u8 *)obj)[0x20A] & 2)
                sub_08034884(obj, *slotA2);
            else
                advance_anim_frame(obj, *slotB4, 1, 0);
            break;
        }
        }
    }
}
