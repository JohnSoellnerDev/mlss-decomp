/* Pair state starts for jump, lift, slot and climb states, with the pair tick and its layer
 * helpers. */

#include "global.h"
#include "struct/bit1_bits.h"
#include "struct/bit3_bits.h"
#include "struct/bit6_bits.h"
#include "struct/pair_sub.h"
#include "struct/pair_obj.h"
#include "struct/bit5.h"
#include "struct/pair_spr.h"
#include "struct/bit4_bits.h"
#include "struct/bit0_bits.h"
#include "structs.h"
#include "field/obj_child_forward.h"
#include "field/obj_motion.h"
#include "field/pair_ab_step.h"
#include "field/pair_frame4_step.h"
#include "field/pair_moves.h"
#include "field/pair_setup.h"
#include "field/pair_state_6c_76.h"
#include "field/pair_state_77_7f.h"
#include "field/pair_state_80_8f.h"
#include "field/pair_state_90_9f.h"
#include "field/pair_steps.h"
#include "hero/hero_follow.h"
#include "scene/entity_update.h"
#include "field/obj_tile_collide.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "stack_arg.h"
#include "field/obj_collision.h"
#include "gfx/sprite_parts.h"
#include "field/obj_flags.h"

struct FieldObj;
s32 obj_compare_depth(struct FieldObj *a, struct FieldObj *b);
struct UnitObj;

struct PairRoutineSlot
{
    s16 thisOffset;
    u16 filler2;
    void (*fn)(void *self, void *entry, s32 count, s32 zero);
};

struct PairModeBits
{
    u8 lo2 : 2;
    u8 mode : 3;
    u8 hi3 : 3;
} __attribute__((packed));

struct PairAnimSrc
{
    u8 filler0[8];
    u8 *tiles;
};

struct PairAnim
{
    u8 filler0[0x10];
    struct PairAnimSrc *src10;
};

void obj_enter_stage3_unlink(struct UnitObj *obj);

/* Per-frame update of the hero pair: the other entries (2 and up) and then the two heroes
 * (entries 0 and 1) get a chance to ride a platform, then the step for hero A's current
 * action (subA->frames[0]) runs, and the contacts of both heroes are updated. */
void obj_pair_tick(struct PairObj *obj)
{
    s32 i;

    if (obj->byte12A != 0)
    {
        for (i = 2; i < obj->entryCount; i++)
            obj_try_ride_platform((struct ContactObj *)obj->entries[i], (struct ContactObj **)obj->entries);
        obj_update_entities((struct EntObj *)obj);
        process_obj_entries((struct EntObj *)obj);
        for (i = 0; i < 2; i++)
            obj_try_ride_platform((struct ContactObj *)obj->entries[i], (struct ContactObj **)obj->entries);
        if ((obj->flags209 & 0x20) != 0)
            dispatch_sub_state((struct SceneObj *)obj);
        else
        {
            switch (*obj->subA->frames)
            {
            case 3: pair_b_state_10_1c(obj); break;
            case 4: pair_frame4_step(obj); break;
            case 5: pair_state_2e_3a(obj); break;
            case 6:
            case 7: pair_state_step(obj); break;
            case 9: pair_state_a_49_4c(obj); break;
            case 10: pair_b_state_step(obj); break;
            case 11: pair_ab_step_59_6a(obj); break;
            case 12: pair_state_6c_76_step(obj); break;
            case 13: pair_state_7a_7f(obj); break;
            case 14:
            case 15: pair_b_state_80_8f(obj); break;
            case 16:
            case 17: pair_b_state_90_9f_step(obj); break;
            case 18:
            case 19: pair_state_a1_b2_step(obj); break;
            }
        }
        if (obj->byte12A <= 2 && (obj->flagF9 & 0x30) == 0)
        {
            obj_update_contacts((struct CtPair *)obj, (struct CtObj *)obj->subA, 0);
            obj_update_contacts((struct CtPair *)obj, (struct CtObj *)obj->subB, 0);
        }
        else
        {
            obj_shift_state_slots((struct Obj *)obj->subA);
            obj_shift_state_slots((struct Obj *)obj->subB);
        }
    }
}

/* Step of the bros pair for one action (state246 bits 2-4). It marks the pair (flags20A bit 1)
   and both bros (flags351 bit 6) as busy, then:
   - phase 1, while action 2 runs: unless subB's state is above 100, snaps subB onto subA when
     `snapStuck` is set and subB is stuck in a wall or another object, then calls sub_08035988;
   - any other phase, once subA's frame number is above 2 and the action isn't 2: runs the action
     (1: subA's state 3A, 3: snap subB as above and restart the bros' states, 4: subA's step,
     5/6: stop the action's sounds). */
void pair_kind8_step(struct PairObj *pair, u32 phase, u32 snapStuck)
{
    u8 *pairFlags;

    if (phase == 1)
    {
        if ((pair->state246 & 0x1C) != 8)
            return;
        pairFlags = &pair->flags20A;
        *pairFlags |= 2;
        pair->subA->flags351 |= 0x40;
        { u8 *subFlags = &pair->subB->flags351; *subFlags |= 0x40; }
        if ((s16)pair->subB->state4 > 100)
            return;
        if (snapStuck != 0 && overlaps_entry_lists((struct SceneObj *)pair, (struct SubPart *)pair->subB))
        {
            pair->subB->posX = pair->subA->posX;
            pair->subB->posY = pair->subA->posY;
            pair->subB->posZ = pair->subA->posZ;
            pair->subB->posZB = pair->subA->posZB;
            pair->subB->unk34 = pair->subA->unk34;
            pair->subB->unk38 = pair->subA->unk38;
            pair->subB->unk3C = pair->subA->unk3C;
            pair->subB->unk40 = pair->subA->unk40;
        }
        sub_08035988(pair);
        return;
    }
    if ((pair->state246 & 0x1C) == 8)
        return;
    if (*pair->subA->frames <= 2)
        return;
    pairFlags = &pair->flags20A;
    *pairFlags |= 2;
    pair->subA->flags351 |= 0x40;
    { u8 *subFlags = &pair->subB->flags351; *subFlags |= 0x40; }
    switch ((((u32)pair->state246) << 27) >> 29)
    {
    case 0:
    case 2:
        break;
    case 1:
        if ((pair->subA->flags358 & 8) == 0)
            pair_sub_state_3a(pair, pair->subA);
        break;
    case 3:
        if (snapStuck != 0 && overlaps_entry_lists((struct SceneObj *)pair, (struct SubPart *)pair->subB))
        {
            pair->subB->posX = pair->subA->posX;
            pair->subB->posY = pair->subA->posY;
            pair->subB->posZ = pair->subA->posZ;
            pair->subB->posZB = pair->subA->posZB;
            pair->subB->unk34 = pair->subA->unk34;
            pair->subB->unk38 = pair->subA->unk38;
            pair->subB->unk3C = pair->subA->unk3C;
            pair->subB->unk40 = pair->subA->unk40;
        }
        {
            struct PairSub *second = pair->entries[1];
            u16 state = second->state4;
            if (!((u16)(state - 0x40) <= 5 || (u16)(state - 0x3B) <= 2))
                sub_08033BAC(pair, second);
        }
        if (((pair->entries[0])->flags20C & 1) != 0)
        {
            u16 firstState = (pair->entries[0])->state4;
            if ((u16)(firstState - 5) <= 4)
                obj_start_state((void *)pair->entries[0]);
            else if ((u16)(firstState - 0xA) <= 2)
                obj_enter_stage3_unlink((void *)pair->entries[0]);
        }
        break;
    case 4:
        if ((u16)(pair->subA->state4 - 0x49) > 2)
        {
            if (*pair->subA->frames == 0xA)
                sub_08034FFC(pair);
            else
                sub_08034884(pair, (void *)pair->entries[1]);
        }
        break;
    case 5:
    case 6:
        sound_stop_song(0x157);
        sound_stop_song(0x87);
        sound_stop_song(0xDB);
        sound_stop_song(0xDA);
        sound_stop_song(0xDA);
        break;
    }
}

/* A map cell as tile_query returns it, read as one word (heights in 1/16 tiles). */
struct PairTile
{
    u32 kindA : 3;
    u32 kind : 4;
    u32 high : 1;
    u32 floor : 4;
    u32 height : 4;
    u32 slope : 4;
    u32 top : 4;
    u32 unk24 : 8;
};

struct MapTile;
struct MapTile *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, ByteArg adjustArg, ByteArg flagArg);
/* frames[0x16] of a pair sub: which layers it is drawn over (bits 0-6) and whether its tiles were loaded. */
struct FrameLayers
{
    u8 layers : 7;
    u8 loaded : 1;
} __attribute__((packed));
extern const s16 gProbeOffsets083a1288[];
extern const u8 gFrameMaskTable[];

void update_sub_pair_layers(struct PairObj *obj)
{
    s32 probeLevelA;
    s32 probeLevelB;
    s32 probeLevelC;
    struct PairTile *tile;
    u32 probe;
    u8 layerMask;
    u8 dmaBusy;

    /* Decides which sprite layers of the paired sub-object need reloading this frame,
       from the relative position, direction and the tiles under the first object's probes. */
    if (obj->subA->flags358 & 8)
        return;
    if (obj_compare_depth((struct FieldObj *)obj->subA, (struct FieldObj *)obj->subB) != 0 || (obj->subA->type26.byte & 0xC) || (obj->subB->type26.byte & 0xC))
        ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
    if (obj_compare_depth((struct FieldObj *)obj->subA, (struct FieldObj *)obj->subB) != 0
        && obj->subA->posZ + obj->subA->posZB != obj->subB->posZ + obj->subB->posZB)
        ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x10;
    if (obj->subA->byte54 == 1 && obj->subA->unk01 != -1)
        ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x20;
    if (obj_on_tile_18((struct TileObj *)obj->subA))
        ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x20;
    if (!(obj->subA->flags35B & 0x10))
    {
        if (obj->subA->dir24.dir != obj->subB->dir24.dir)
        {
            ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
        }
        else
        {
            switch (obj->subA->dir24.dir)
            {
            case 0:
                if ((obj->subA->posX & ~0xFF) != (obj->subB->posX & ~0xFF)
                    || (obj->subA->posY & ~0xFF) + 0x1000 > (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
                break;
            case 1:
                if ((obj->subA->posX & ~0xFF) - 0xC00 < (obj->subB->posX & ~0xFF)
                    || (obj->subA->posY & ~0xFF) + 0xC00 > (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
                break;
            case 2:
                if ((obj->subA->posY & ~0xFF) != (obj->subB->posY & ~0xFF)
                    || (obj->subA->posX & ~0xFF) - 0x1000 < (obj->subB->posX & ~0xFF))
                    ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
                break;
            case 3:
                if ((obj->subA->posX & ~0xFF) - 0xC00 < (obj->subB->posX & ~0xFF)
                    || (obj->subA->posY & ~0xFF) - 0xC00 < (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
                break;
            case 4:
                if ((obj->subA->posX & ~0xFF) != (obj->subB->posX & ~0xFF)
                    || (obj->subA->posY & ~0xFF) - 0x1000 < (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
                break;
            case 5:
                if ((obj->subA->posX & ~0xFF) + 0xC00 > (obj->subB->posX & ~0xFF)
                    || (obj->subA->posY & ~0xFF) - 0xC00 < (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
                break;
            case 6:
                if ((obj->subA->posY & ~0xFF) != (obj->subB->posY & ~0xFF)
                    || (obj->subA->posX & ~0xFF) + 0x1000 > (obj->subB->posX & ~0xFF))
                    ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
                break;
            case 7:
                if ((obj->subA->posX & ~0xFF) + 0xC00 > (obj->subB->posX & ~0xFF)
                    || (obj->subA->posY & ~0xFF) + 0xC00 > (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
                break;
            }
        }
    }

    for (probe = 0; probe < 4; probe++)
    {
        tile = (struct PairTile *)tile_query(obj->world304, obj->subA->posX + gProbeOffsets083a1288[probe * 2],
                          obj->subA->posY + gProbeOffsets083a1288[probe * 2 + 1], &probeLevelA, &probeLevelB, &probeLevelC,
                          (u8)0, (u8)((obj->subA->flags20D >> 3) & 1));
        if (obj->subA->posZ == probeLevelA)
        {
            if (tile->kindA > 3u)
                ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
            if (((struct PairModeBits *)&obj->state246)->mode == 0 && obj->subA->byte54 == 1
                && tile->kindA == 1 && tile->kind == 1)
                ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x20;
        }
        else if (obj->subA->posZ == probeLevelC)
        {
            if (tile->slope >= 4 && tile->slope <= 6)
                ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x60;
            if (((struct PairModeBits *)&obj->state246)->mode == 0 && obj->subA->byte54 == 1
                && tile->kind == 1 && tile->slope == 1)
                ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x20;
        }
        else
        {
            if (((struct PairModeBits *)&obj->state246)->mode == 0 && obj->subA->byte54 == 1)
                ((struct FrameLayers *)&obj->subB->frames[0x16])->layers |= 0x20;
        }
    }

    if (obj->flags2B8 & 0x10)
    {
        ((struct FrameLayers *)&obj->subA->frames[0x16])->loaded = 0;
        ((struct FrameLayers *)&obj->subB->frames[0x16])->loaded = 0;
    }
    else
    {
        layerMask = gFrameMaskTable[obj->subA->frames[2] * 2];
        ((struct FrameLayers *)&obj->subA->frames[0x16])->loaded = 0;
        if (layerMask & ((struct FrameLayers *)&obj->subA->frames[0x16])->layers)
        {
            dmaBusy = obj->subA->frames[0x17] & 0x80;
            if (dmaBusy == 0)
                dma_copy_or_queue(obj->anim->src10->tiles + 0x1100, (void *)(0x06010FC0 + (obj->subA->byte54 << 10)), 0x80, 0x20, dmaBusy);
            ((struct FrameLayers *)&obj->subA->frames[0x16])->loaded = 1;
        }
        layerMask = gFrameMaskTable[obj->subB->frames[2] * 2 + (((u32)obj->flags208 << 27) >> 31)];
        ((struct FrameLayers *)&obj->subB->frames[0x16])->loaded = 0;
        if (layerMask & ((struct FrameLayers *)&obj->subB->frames[0x16])->layers)
        {
            dmaBusy = obj->subB->frames[0x17] & 0x80;
            if (dmaBusy == 0)
                dma_copy_or_queue(obj->anim->src10->tiles + 0x1100, (void *)(0x06010FC0 + (obj->subB->byte54 << 10)), 0x80, 0x20, dmaBusy);
            ((struct FrameLayers *)&obj->subB->frames[0x16])->loaded = 1;
        }
    }
}

/* Calls sub's method at routine slot 0x60 on the tail of the pair's entry list, entries[start..]
   (entryCount - start of them), for up to two start indices. The first is idx10E when it's set and
   sub's mode352 bit 7 is on, else idx110; the second is the first set one of idx114, idx116 and
   idx11A. A start of 0 means no call. */
void pair_call_entry_routine(struct PairObj *obj, struct PairSub *sub)
{
    s32 start;
    u8 *first;
    u8 *index;
    u8 value;

    first = &obj->idx10E;
    if (*first != 0 && (sub->mode352 & 0x80) != 0)
        start = *first;
    else
    {
        index = &obj->idx110;
        value = *index;
        start = 0;
        if (value != 0)
            start = value;
    }

    if (start > 0)
    {
        struct PairRoutineSlot *method = (struct PairRoutineSlot *)(sub->routines + 0x60);
        method->fn((u8 *)sub + method->thisOffset, &obj->entries[start], obj->entryCount - start, 0);
    }
    index = &obj->idx114;
    if (*index != 0)
        start = *index;
    else
    {
        index = &obj->idx116;
        if (*index != 0)
            start = *index;
        else
        {
            index = &obj->idx11A;
            if (*index != 0)
                start = *index;
            else
                start = 0;
        }
    }

    if (start > 0)
    {
        struct PairRoutineSlot *method = (struct PairRoutineSlot *)(sub->routines + 0x60);
        method->fn((u8 *)sub + method->thisOffset, &obj->entries[start], obj->entryCount - start, 0);
    }
}

/* Common start of the pair state starts: facing, slots, animation. */
static inline void pair_start_begin(struct PairObj *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    obj_shift_state_slots((struct Obj *)obj->subA);
    advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
    ((struct Bit1Bits *)&obj->state246)->bit1 = 0;
}

// Pair state 0x10: B jumps onto A. B's position is snapped to whole pixels (or onto A
// when within 4 pixels), both enter state 0x10, and B starts a jump to A's position high
// enough to clear the difference in height.
void pair_start_state_10(struct PairObj *obj)
{
    s32 maxHeight;
    s32 jumpHeight;

    pair_start_begin(obj);
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    obj->subB->posX &= ~0xFF;
    obj->subB->posY &= ~0xFF;
    obj->subB->unk34 = obj->subB->posX;
    obj->subB->unk38 = obj->subB->posY;
    /* B snaps onto A when it is within 4 pixels. */
    if (obj->subB->posX >= obj->subA->posX - 0x400 && obj->subB->posX <= obj->subA->posX + 0x400
        && obj->subB->posY >= obj->subA->posY - 0x400 && obj->subB->posY <= obj->subA->posY + 0x400)
    {
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
    }
    {
        u8 *framesB = obj->subB->frames;
        *obj->subA->frames = 3;
        *framesB = 3;
    }
    {
        struct PairSub *subB = obj->subB;
        obj->subA->state4 = 0x10;
        subB->state4 = 0x10;
    }
    {
        struct PairSub *subB = obj->subB;
        ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bit6Bits *)&subB->flags351)->bit6 = 1;
    }
    {
        struct PairSub *subB = obj->subB;
        ((struct Bit3Bits *)&obj->subA->flags358)->bit3 = 1;
        ((struct Bit3Bits *)&subB->flags358)->bit3 = 1;
    }

    /* The jump is 0x20 high, more when A stands higher on a shared layer. */
    maxHeight = 0x20;
    if (obj->subA->posZ > obj->subB->posZ)
    {
        u8 layersA = obj->subA->type26.byte;
        u8 layersB = obj->subB->type26.byte;
        if ((((u32)(layersA & layersB)) << 26) >> 30)
            maxHeight = obj->subA->posZ - obj->subB->posZ + 0x20;
    }
    jumpHeight = ((obj->subA->posZ + obj->subA->posZB) - (obj->subB->posZ + obj->subB->posZB)) / 0x100 + 0x20;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    /* flagFB bit 2 halves the gravity and stretches the jump from 8 to 14 frames. */
    motion_obj_set_move_target((struct FieldObj *)obj->subB, jumpHeight, 0xEE >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, 2, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100, 0,
        (obj->flagsFB & 4) ? 0xE : 8);
    ((struct Bit7Bits *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x2B, -1);
}

struct Bit3Set
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct Mid3
{
    u8 lo2 : 2;
    u8 mid3 : 3;
    u8 hi3 : 3;
} __attribute__((packed));

struct Hi3
{
    u8 lo5 : 5;
    u8 hi3 : 3;
} __attribute__((packed));

/* Byte views copied bit by bit between the two subs. */
struct PackedBit1
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
} __attribute__((packed));

/* An entry of a PairSub's method table (+0x338): call fn on the sub plus off. */
struct VtSlot68
{
    s16 off;
    u16 filler2;
    void (*fn)(void *);
};


enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* PairObj.flagsFB bit 2: half gravity, slower jumps */
#define PAIR_SLOW_JUMP 4
/* the gravity of a pair jump, halved by PAIR_SLOW_JUMP */
#define PAIR_JUMP_GRAVITY 0xEE

/* Facing, slot shift and animation step for A at the start of a pair state. */
static inline void pair_start_anim(struct PairObj *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    obj_shift_state_slots((struct Obj *)obj->subA);
    advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
}

extern const s8 gHopCurveHeights[];
extern const s16 gDirVectors[];
void pair_b_state_10_1c(struct PairObj *obj)
{
    s32 h;
    u16 frames;
    s32 x;
    s32 y;
    s32 dy;
    u32 dir;
    u32 turn;
    struct PairSub **pb;

    switch ((s16)(obj->subB->state4 - 0x10))
    {
    case 0:
    case 1:
    case 2:
    case 3:
    case 7:
    case 8:
    case 11:
    case 12:
        motion_obj_step_motion((struct FieldObj *)obj->subB);
        advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)((u8 *)obj + 0x28));
        if (((u8 *)obj)[0x20A] & 2)
        {
            motion_obj_step_motion((struct FieldObj *)obj->subB);
            advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)((u8 *)obj + 0x28));
        }
        break;
    case 4:
    case 5:
    case 6:
        h = gHopCurveHeights[(s8)((u8 *)obj)[0x250]] << 8;
        *(s32 *)((u8 *)obj->subB + 0x14) = *(s32 *)((u8 *)obj->subA + 0x14);
        *(s32 *)((u8 *)obj->subB + 0x18) = *(s32 *)((u8 *)obj->subA + 0x18) + h - 0x400;
        *(s16 *)((u8 *)obj->subA->sprite + 6) = h / 32;
        break;
    case 9:
    case 10:
        follow_obj_move_step((struct FollowObj *)obj, (u16 *)(*(u32 *)((u8 *)obj + 0xD0)));
        child_forward_obj_step_motion((struct Obj *)obj->subA, (struct CtObj **)((u8 *)obj + 0x28));
        break;
    }
    pair_call_entry_routine(obj, obj->subA);
    obj_advance_motion((struct FieldObj *)obj->subA);
    {
        struct VtSlot68 *slot = (struct VtSlot68 *)(*(u8 **)((u8 *)obj->subA + 0x338) + 0x68);

        slot->fn((u8 *)obj->subA + slot->off);
    }
    update_linked_pos((struct Obj *)obj->subA, (struct Obj **)((u8 *)obj + 0x28), 0, 0);
    if ((u16)(obj->subB->state4 - 0x19) <= 1)
    {
        obj->subB->type26.bits.b1 = obj->subA->type26.bits.b1;
        ((u8 *)obj->subB)[2] = ((u8 *)obj->subA)[2];
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
        obj->subB->posZ = obj->subA->posZ;
        *(s32 *)((u8 *)obj->subB + 0x18) = *(s32 *)((u8 *)obj->subA + 0x18) + 0x1C00;
        *(u32 *)((u8 *)obj->subB + 0x230) = *(u32 *)((u8 *)obj->subA + 0x230);
        *(u32 *)((u8 *)obj->subB + 0x234) = *(u32 *)((u8 *)obj->subA + 0x234);
    }
    else
    {
        pair_call_entry_routine(obj, obj->subB);
        obj_advance_motion((struct FieldObj *)obj->subB);
        {
            struct VtSlot68 *slot = (struct VtSlot68 *)(*(u8 **)((u8 *)obj->subB + 0x338) + 0x68);

            slot->fn((u8 *)obj->subB + slot->off);
        }
        update_linked_pos((struct Obj *)obj->subB, (struct Obj **)((u8 *)obj + 0x28), 0, 0);
    }
    switch ((s16)(obj->subB->state4 - 0x10))
    {
    case 0:
        if (*(s32 *)((u8 *)obj->subB + 0x258) < 0)
        {
            if (((((u32)*(u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1
                || ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
            {
                {
                    struct PairSub *b = obj->subB;
                    obj->subA->state4 = 0x13;
                    b->state4 = 0x13;
                }
                frames = *(u16 *)((u8 *)obj->subB + 0x2DE);
                obj_finish_move_step((struct FieldObj *)obj->subB);
                contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0, frames);
                ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
            }
            else
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x11;
                b->state4 = 0x11;
            }
        }
        if ((s16)obj->subB->state4 == 0x13)
            break;
        if (!(*(u16 *)((u8 *)obj->subB + 0x24) & 0x7878))
            break;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x12;
            b->state4 = 0x12;
        }
        obj_finish_move_step((struct FieldObj *)obj->subB);
        break;
    case 1:
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB))
            break;
        if (!obj_tile_corners_check((struct TileObj *)obj->subB))
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x14;
            b->state4 = 0x14;
        }
        else
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x16;
            b->state4 = 0x16;
        }
        ((u8 *)obj->subA)[0x23B] = 0xFF;
        *(u32 *)((u8 *)obj->subB + 0x20C) &= 0xFFFC7FFF;
        ((u8 *)obj)[0x250] = 0;
        ((u8 *)obj->subB)[2] = ((u8 *)obj->subA)[2];
        obj->subB->dir24.dir = obj->subA->dir24.dir;
        obj->subB->type26.bits.b1 = obj->subA->type26.bits.b1;
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
        break;
    case 4:
        if ((((u8 *)obj)[0x20A] & 2) || obj_test_mode((struct Obj *)obj, 0)
            || ((((u32)*(u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1
            || ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x16;
            b->state4 = 0x16;
        }
        else if (obj_test_mode((struct Obj *)obj, 1))
        {
            if ((u8)(((u8 *)obj)[0x250] - 4) <= 0x11)
            {
                struct PairSpr *sprite;
                u16 zero;

                *(s32 *)((u8 *)obj->subB + 0x18) = *(s32 *)((u8 *)obj->subA + 0x18) + 0x1C00;
                sprite = obj->subA->sprite;
                zero = 0;
                sprite->unk6 = 0x100;
                ((u8 *)obj->subA)[0x23B] = zero;
                {
                    struct PairSub *b = obj->subB;
                    ((struct Bits352 *)&obj->subA->flags351)->bit6 = 0;
                    ((struct Bits352 *)&b->flags351)->bit6 = 0;
                }
                obj->subA->posX &= 0xFFFFFF00;
                obj->subA->posY &= 0xFFFFFF00;
                *(s32 *)((u8 *)obj->subA + 0x34) = obj->subA->posX;
                *(s32 *)((u8 *)obj->subA + 0x38) = obj->subA->posY;
                if (obj->flagsFB & PAIR_SLOW_JUMP)
                {
                    obj_init_motion((struct FieldObj *)obj->subA, 0x3E8, 0x20, -1);
                    *(u16 *)((u8 *)obj->subA + 0x23E) = 0x80;
                }
                else
                {
                    obj_init_motion((struct FieldObj *)obj->subA, 0x75E, 0x75, -1);
                    *(u16 *)((u8 *)obj->subA + 0x23E) = 0x100;
                }
                *(u16 *)((u8 *)obj->subA + 0x274) = *(u16 *)((u8 *)obj->subA + 0x274) + *(u16 *)((u8 *)obj->subB + 0x274) - 0x800;
                *(u16 *)((u8 *)obj->subA + 0x27A) = *(u16 *)((u8 *)obj->subA + 0x27A) + *(u16 *)((u8 *)obj->subB + 0x27A) - 0x800;
                obj->subA->sprite->unk4 = 0x100;
                {
                    struct PairSub *b = obj->subB;
                    obj->subA->state4 = 0x19;
                    b->state4 = 0x19;
                }
                set_slot_value(0xAC, -1);
            }
            else
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x15;
                b->state4 = 0x15;
            }
        }
    case 5:
    case 6:
        if (++((u8 *)obj)[0x250] != 0x19)
            break;
        if ((s16)obj->subB->state4 == 0x16)
        {
            motion_obj_set_move_target((struct FieldObj *)obj->subB, 4, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
                obj->move100);
            contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
            ((u8 *)obj->subA)[0x23B] = 0;
            *(u32 *)((u8 *)obj->subB + 0x20C) = (*(u32 *)((u8 *)obj->subB + 0x20C) & 0xFFFC7FFF) | 0x8000;
            ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x1B;
                b->state4 = 0x1B;
            }
            set_slot_value(0x2B, -1);
        }
        else
        {
            if (obj->flagsFB & PAIR_SLOW_JUMP)
                obj_init_motion((struct FieldObj *)obj->subB, 0x387, 0x35, -1);
            else
                obj_init_motion((struct FieldObj *)obj->subB, 0x52C, 0x75, -1);
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x17;
                b->state4 = 0x17;
            }
            set_slot_value(0x2B, -1);
        }
        break;
    case 7:
        if (*(s32 *)((u8 *)obj->subB + 0x258) > 0)
            break;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x18;
            b->state4 = 0x18;
        }
        break;
    case 8:
        {
            struct PairSub *b = obj->subB;
            struct PairSub *a = obj->subA;

            if (*(s32 *)((u8 *)b + 0x18) > *(s32 *)((u8 *)a + 0x18) + 0x1C00)
                break;
            a->state4 = 0x14;
            b->state4 = 0x14;
            ((u8 *)obj)[0x250] = 0;
        }
        break;
    case 9:
        if (((((u32)*(u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1
            || ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
        {
            *(s32 *)((u8 *)obj->subA + 0x18) = *(s32 *)((u8 *)obj->subB + 0x18) - 0x1C00;
            *(s32 *)((u8 *)obj->subA + 0x258) = -*(s32 *)((u8 *)obj->subA + 0x258);
        }
        if (*(s32 *)((u8 *)obj->subA + 0x258) < 0)
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x1A;
            b->state4 = 0x1A;
        }
    case 10:
        if (*(s32 *)((u8 *)obj->subA + 0x25C) != -1)
            break;
        {
            s8 c = ((s8 *)obj->subA)[1];

            if (c != -1 && (obj->entries[c]->state20E & 0x38) == 0x18)
                break;
        }
        obj->subA->posX &= 0xFFFFFF00;
        obj->subA->posY &= 0xFFFFFF00;
        obj->subB->posX &= 0xFFFFFF00;
        obj->subB->posY &= 0xFFFFFF00;
        x = obj->subB->posX / 0x100 + gDirVectors[(dir = obj->subB->dir24.dir, dir ^= 4) * 2] / 16;
        dy = gDirVectors[dir * 2 + 1];
        y = obj->subB->posY / 0x100 + ((((u8 *)obj->subA)[0x353] & 0x30) ? dy / 32 : dy / 16);
        {
            struct PairSub *b = obj->subB;
            ((struct Bits352 *)&obj->subA->flags351)->bit6 = 1;
            ((struct Bits352 *)&b->flags351)->bit6 = 1;
        }
        {
            struct PairSub *b = obj->subB;

            b->ofsY244 = 0;
            b->ofsX242 = 0;
        }
        {
            struct PairSub *a = obj->subA;

            a->ofsY244 = 0;
            a->ofsX242 = 0;
        }
        obj->subA->move23E = obj->move100;
        motion_obj_set_move_target((struct FieldObj *)obj->subB, 4, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
            obj->move100);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, x, y, 0, (obj->flagsFB & PAIR_SLOW_JUMP) ? 14 : 8);
        *(u32 *)((u8 *)obj->subB + 0x20C) = (*(u32 *)((u8 *)obj->subB + 0x20C) & 0xFFFC7FFF) | 0x8000;
        ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
        *(u16 *)((u8 *)obj->subA + 0x274) = *(u16 *)((u8 *)obj->subA + 0x274) - *(u16 *)((u8 *)obj->subB + 0x274) + 0x800;
        *(u16 *)((u8 *)obj->subA + 0x27A) = *(u16 *)((u8 *)obj->subA + 0x27A) - *(u16 *)((u8 *)obj->subB + 0x27A) + 0x800;
        obj->subB->field238 = obj->subA->field238;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x1B;
            b->state4 = 0x1B;
        }
        set_slot_value(0x2B, -1);
        break;
    case 2:
        if (*(s32 *)((u8 *)obj->subB + 0x258) >= 0)
            goto settle;
        obj_finish_move_step((struct FieldObj *)obj->subB);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
            (obj->flagsFB & PAIR_SLOW_JUMP) ? 14 : 8);
        ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
    case 11:
        if (*(s32 *)((u8 *)obj->subB + 0x258) < 0)
        {
            obj->subB->state4++;
            obj->subA->state4++;
        }
    case 3:
    case 12:
    settle:
        if (!(obj->state246 & 2) && obj_compare_depth((struct FieldObj *)obj->subB, (struct FieldObj *)obj->subA))
        {
            obj->subB->posX = *(s32 *)((u8 *)obj->subB + 0x34) & 0xFFFFFF00;
            obj->subB->posY = *(s32 *)((u8 *)obj->subB + 0x38) & 0xFFFFFF00;
            *(s32 *)((u8 *)obj->subB + 0x18) += obj->subB->posZ;
            obj->subB->posZ = *(s32 *)((u8 *)obj->subB + 0x3C);
            *(s32 *)((u8 *)obj->subB + 0x18) -= obj->subB->posZ;
            obj_finish_move_step((struct FieldObj *)obj->subB);
            obj->subB->field238 = obj->subB->field354;
            ((struct Bit1Bits *)&obj->state246)->bit1 = 1;
        }
        pb = &obj->subB;
        if (*(s32 *)((u8 *)*pb + 0x25C) != -1)
            break;
        turn = 0;
        if ((s16)(*pb)->state4 == 0x1C)
            turn = 1;
        {
            u8 *bState = *(u8 **)((u8 *)*pb + 0x368);
            s32 zero;

            **(u8 **)((u8 *)obj->subA + 0x368) = zero = 0;
            *bState = zero;
            {
                struct PairSub *b = *pb;
                obj->subA->state4 = zero;
                b->state4 = zero;
            }
        }
        {
            struct PairSub *b = *pb;
            ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 0;
            ((struct Bit3Set *)&b->flags358)->bit3 = 0;
        }
        {
            struct PairSub *b = *pb;
            ((struct Bits352 *)&obj->subA->flags351)->bit6 = 0;
            ((struct Bits352 *)&b->flags351)->bit6 = 0;
        }
        ((struct StateLo3 *)&(*pb)->stateBits214)->lo3 = 3;
        obj_finish_move_step((struct FieldObj *)(*pb));
        ((u8 *)*pb)[2] = ((u8 *)*pb)[0x24] << 5;
        ((struct Bit7 *)&obj->select20B)->bit7 = 0;
        if (turn)
            pair_turn_and_sample((struct SceneObj *)obj, 0);
        break;
    }
}

/*
 * A and B start state 0x2E (B jumps onto A): the pair keeps B's pixel spot, B jumps 32 pixels plus
 * the height A stands above it, landing on A's spot in MOVE_BY_FRAMES (10 frames, 16 when slow),
 * and both sprites' +0x20 (and the subs' +0x239) take flagsFB bits 3-7.
 */
void pair_start_state_2e(struct PairObj *obj)
{
    pair_start_begin(obj);
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    {
        struct PairSub *b = obj->subB;
        obj->subA->state4 = 0x2E;
        b->state4 = 0x2E;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bits352 *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bits352 *)&b->flags351)->bit6 = 1;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 1;
        ((struct Bit3Set *)&b->flags358)->bit3 = 1;
    }
    motion_obj_set_move_target((struct FieldObj *)obj->subB, (obj->subA->posZ - obj->subB->posZ) / 0x100 + 32,
        PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100, 0,
        (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
    {
        struct PairSub *a;
        struct PairSpr *aSprite;
        struct PairSub *b;
        struct PairSpr *bSprite;
        u8 value;

        a = obj->subA;
        aSprite = a->sprite;
        b = obj->subB;
        bSprite = b->sprite;
        value = obj->flagsFB >> 3;
        bSprite->value20 = value;
        b->field239 = value;
        aSprite->value20 = value;
        a->field239 = value;
    }
    ((struct Bit7 *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x2B, -1);
}

/*
 * A and B start state 0x37 (pair mode 4, B's entry 1): B gets object id 0x103F and jumps 16 pixels
 * (PAIR_JUMP_GRAVITY, halved when PAIR_SLOW_JUMP is set), both sprites' +0x20 (and the subs' +0x239)
 * take flagsFB bits 3-7, B's sprite mode becomes 1 and slot 0x3C is set.
 */
void pair_start_state_37(struct PairObj *obj)
{
    pair_start_anim(obj);
    ((struct Bits352 *)&obj->subB->flags212)->bit6 = 1;
    {
        struct PairSub *b = obj->subB;
        obj->subA->state4 = 0x37;
        b->state4 = 0x37;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bits352 *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bits352 *)&b->flags351)->bit6 = 1;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 1;
        ((struct Bit3Set *)&b->flags358)->bit3 = 1;
    }
    ((struct Bit5 *)&obj->subB->flags20D)->bit5 = 1;
    ((struct Bit1Bits *)&obj->subB->flags35A)->bit1 = 0;
    ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)obj->subB, 0x103F);
    motion_obj_set_move_target((struct FieldObj *)obj->subB, 16, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
        obj->move100);
    {
        struct PairSub *a;
        struct PairSpr *aSprite;
        struct PairSub *b;
        struct PairSpr *bSprite;
        u8 value;

        a = obj->subA;
        aSprite = a->sprite;
        b = obj->subB;
        bSprite = b->sprite;
        value = obj->flagsFB >> 3;
        bSprite->value20 = value;
        b->field239 = value;
        aSprite->value20 = value;
        a->field239 = value;
    }
    ((struct ModeBits12 *)&obj->subB->sprite->flags12)->mode = 1;
    ((struct Bit7 *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x3C, -1);
}

/*
 * A and B start state 0x3A: both get sprite mode 4, B object id 0x1041 and A 0x1030, both sprites'
 * +0x20 (and the subs' +0x239) take flagsFB bits 3-7, A is set up from slot 0's table, +0x26E is set
 * to 70 and slot 0x56 is set.
 */
void pair_start_state_3a(struct PairObj *obj)
{
    pair_start_anim(obj);
    {
        struct PairSub *b = obj->subB;
        obj->subA->state4 = 0x3A;
        b->state4 = 0x3A;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bits352 *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bits352 *)&b->flags351)->bit6 = 1;
    }
    {
        struct PairSub *b = obj->subB;
        ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 1;
        ((struct Bit3Set *)&b->flags358)->bit3 = 1;
    }
    ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)obj->subB, 0x1041);
    ((struct StateLo3 *)&obj->subA->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)obj->subA, 0x1030);
    {
        struct PairSub *a;
        struct PairSpr *aSprite;
        struct PairSub *b;
        struct PairSpr *bSprite;
        u8 value;

        a = obj->subA;
        aSprite = a->sprite;
        b = obj->subB;
        bSprite = b->sprite;
        value = obj->flagsFB >> 3;
        bSprite->value20 = value;
        b->field239 = value;
        aSprite->value20 = value;
        a->field239 = value;
    }
    obj_init_from_table(obj->slots[0], 4, (struct TileObj *)obj->subA, 0);
    obj->field26E = 70;
    ((struct Bit7 *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x56, -1);
}

/*
 * One brother (sub) starts state 0x3A on his own, like pair_start_state_3a does for both: sprite
 * mode 4 and object id 0x1030, his sprite's +0x20 (and his +0x239) take flagsFB bits 3-7, A is set
 * up from slot 0's table, +0x355 is set to 70 and sound 0x56 plays (set_slot_value queues it).
 */
void pair_sub_state_3a(struct PairObj *pair, struct PairSub *sub)
{
    struct PairSpr *sprite;
    u8 value;

    update_pair_facing((struct FollowObj *)pair, 1, 1);
    sub->state4 = 0x3A;
    ((struct Bits352 *)&sub->flags351)->bit6 = 1;
    sub->field23B = 0;
    ((struct StateLo3 *)&sub->stateBits214)->lo3 = 4;
    obj_set_id((struct UnitObj *)sub, 0x1030);
    sprite = sub->sprite;
    value = pair->flagsFB >> 3;
    sprite->value20 = value;
    sub->field239 = value;
    obj_init_from_table(pair->slots[0], 4, (struct TileObj *)pair->subA, 0);
    sub->field355 = 70;
    ((struct Bit7 *)&pair->select20B)->bit7 = 1;
    set_slot_value(0x56, -1);
}

/* Kind of the pair's first active slot (flag 0x40 of its first byte), from the slot's kind bits 3-5:
 * 0x10 gives 2, 0x18 gives 3, anything else 4. With no active slot, 1 if the pair's action is 4, else 0. */
u32 pair_slot_kind(struct PairObj *pair)
{
    s32 slot;
    u8 *entry;

    for (slot = 0; slot < 8; slot++)
    {
        entry = pair->slots[slot];
        if (*entry & 0x40)
            return (*entry & 0x38) == 0x10 ? 2 : (*entry & 0x38) == 0x18 ? 3 : 4;
    }
    return (pair->state246 & 0x1C) == 4;
}

extern const u16 gSpriteAnimTable2e3a[];
extern const u16 gStepTable2e3a[];
void pair_state_2e_3a(struct PairObj *obj)
{
    s32 h;

    if ((s16)obj->subB->state4 == 0x3A)
    {
        if (--obj->field26E != 0)
            return;
        {
            u8 *bState = *(u8 **)((u8 *)obj->subB + 0x368);

            **(u8 **)((u8 *)obj->subA + 0x368) = 0;
            *bState = 0;
        }
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0;
            b->state4 = 0;
        }
        {
            struct PairSub *b = obj->subB;
            struct PairSub *a = obj->subA;

            a->move23E = obj->move100;
            b->move23E = obj->move100;
            a->move260 = obj->move100;
            b->move260 = obj->move100;
        }
        {
            struct PairSub *b = obj->subB;
            ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 0;
            ((struct Bit3Set *)&b->flags358)->bit3 = 0;
        }
        {
            struct PairSub *b = obj->subB;
            ((struct Bits352 *)&obj->subA->flags351)->bit6 = 0;
            ((struct Bits352 *)&b->flags351)->bit6 = 0;
        }
        ((struct Bit5 *)((u8 *)obj->subA + 0x35B))->bit5 = 0;
        ((struct Mid3 *)&obj->state246)->mid3 = 0;
        ((struct Bit1Bits *)&obj->flags208)->bit0 = 1;
        ((struct Bit7 *)&obj->select20B)->bit7 = 0;
        ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 3;
        obj_set_id((struct UnitObj *)obj->subB, 0x1002);
        ((struct StateLo3 *)&obj->subA->stateBits214)->lo3 = 3;
        obj_set_id((struct UnitObj *)obj->subA, 0x1001);
        (*(u8 **)((u8 *)obj->subA + 0x368))[0x10] = (*(u8 **)((u8 *)obj->subA + 0x368))[0x12];
        (*(u8 **)((u8 *)obj->subA + 0x368))[0x12] = 0xFF;
        advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
        obj_release_oam(obj->slots[0]);
        pair_turn_and_sample((struct SceneObj *)obj, 0);
        return;
    }
    if ((u16)(obj->subB->state4 - 0x37) <= 2)
    {
        obj_advance_motion((struct FieldObj *)obj->subA);
        switch ((s16)obj->subB->state4)
        {
        case 0x37:
            motion_obj_step_motion((struct FieldObj *)obj->subB);
            if (obj->flags20A & 2)
                motion_obj_step_motion((struct FieldObj *)obj->subB);
            if (!(obj->flags209 & 0x40))
            {
                struct PairSub *b = obj->subB;

                if (b->posZ + *(s32 *)((u8 *)b + 0x18) < obj->subA->posZ + *(s32 *)((u8 *)obj->subA + 0x18))
                    *(s32 *)((u8 *)b + 0x18) = obj->subA->posZ + *(s32 *)((u8 *)obj->subA + 0x18) - b->posZ;
            }
            {
                u8 *bSprite = (u8 *)obj->subB->sprite;

                if (*(s16 *)(bSprite + 0x2A) <= (u32)(obj->flagsFB >> 3))
                {
                    obj->subA->sprite->unk6 = gSpriteAnimTable2e3a[bSprite[0x23]];
                    if (((u8 *)obj->subB->sprite)[0x23] == 4)
                    {
                        ((struct Hi3 *)&obj->flags26B)->hi3--;
                        obj_init_from_table(obj->slots[((struct Hi3 *)&obj->flags26B)->hi3], 3, (struct TileObj *)obj->subA, 0);
                        set_slot_value(0x57, -1);
                    }
                }
            }
            if (!(obj->subB->sprite->flags12 & 8))
                return;
            obj->field26E = 0x14;
            {
                u8 *bSprite = (u8 *)obj->subB->sprite;

                obj_load_record((struct RecObj *)bSprite, bSprite[0x21] + 5, 0, (void (*)(void *, s32))0, 0);
            }
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x38;
                b->state4 = 0x38;
            }
            return;
        case 0x38:
            if ((obj->field26E -= 1 << ((struct PackedBit1 *)&obj->flags20A)->b1) > 0)
                return;
            obj->field26E = 0;
            obj->subA->sprite->unk6 = 0x100;
            ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 3;
            obj_set_id((struct UnitObj *)obj->subB, 0x1002);
            if (!(obj->flags209 & 0x40))
                contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_SPEED, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100,
                    obj->subA->posZ / 0x100, (u16)obj->move100);
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x39;
                b->state4 = 0x39;
            }
            ((struct Bits352 *)&obj->subB->flags212)->bit6 = 0;
            if (((struct Hi3 *)&obj->flags26B)->hi3 != 0)
                return;
            obj_set_id((struct UnitObj *)obj->subA, 0x1001);
            obj->subA->sprite->unk6 = 0x100;
            return;
        case 0x39:
        {
            struct PairSub **slot = &obj->subB;

            if ((overlaps_entry_lists((struct SceneObj *)obj, (struct SubPart *)(*slot)) == 0 && *(s32 *)((u8 *)*slot + 0x18) == 0)
                || obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
            {
                if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB) == 1)
                {
                    obj->subB->posX &= 0xFFFFFF00;
                    obj->subB->posY &= 0xFFFFFF00;
                }
                obj_finish_move_step((struct FieldObj *)obj->subB);
                {
                    struct PairSub *b = obj->subB;
                    obj->subA->state4 = 0;
                    b->state4 = 0;
                }
                {
                    struct PairSub *b = obj->subB;
                    ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 0;
                    ((struct Bit3Set *)&b->flags358)->bit3 = 0;
                }
                {
                    struct PairSub *b = obj->subB;
                    ((struct Bits352 *)&obj->subA->flags351)->bit6 = 0;
                    ((struct Bits352 *)&b->flags351)->bit6 = 0;
                }
                ((struct Bit5 *)&obj->subB->flags20D)->bit5 = 0;
                ((struct Bits352 *)&obj->subB->flags20D)->bit6 = 1;
                ((struct Bit1Bits *)&obj->subB->flags35A)->bit1 = 0;
                pair_turn_and_sample((struct SceneObj *)obj, 0);
                ((struct Bit7 *)&obj->select20B)->bit7 = 0;
                if (((struct Hi3 *)&obj->flags26B)->hi3 == 0)
                {
                    {
                        u8 *bState = *(u8 **)((u8 *)obj->subB + 0x368);

                        **(u8 **)((u8 *)obj->subA + 0x368) = 0;
                        *bState = 0;
                    }
                    {
                        struct PairSub *b = obj->subB;
                        struct PairSub *a = obj->subA;

                        a->move240 = obj->move100;
                        b->move240 = obj->move100;
                        a->move23E = obj->move100;
                        b->move23E = obj->move100;
                        a->move260 = obj->move100;
                        b->move260 = obj->move100;
                    }
                    ((struct Bit5 *)((u8 *)obj->subA + 0x35B))->bit5 = 0;
                    (*(u8 **)((u8 *)obj->subA + 0x368))[0x10] = (*(u8 **)((u8 *)obj->subA + 0x368))[0x12];
                    (*(u8 **)((u8 *)obj->subA + 0x368))[0x12] = 0xFF;
                    advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
                    ((struct Bit1Bits *)&obj->flags208)->bit0 = 1;
                    ((struct Mid3 *)&obj->state246)->mid3 = 0;
                }
                else if (obj->flags20A & 2)
                    pair_sub_state_3a(obj, obj->subA);
            }
            else
            {
                advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)((u8 *)obj + 0x28));
                obj_advance_motion((struct FieldObj *)(*slot));
                update_linked_pos((struct Obj *)(*slot), (struct Obj **)((u8 *)obj + 0x28), 0, 0);
            }
            return;
        }
        }
        return;
    }
    switch ((s16)(obj->subB->state4 - 0x2E))
    {
    case 0:
    case 1:
    case 2:
    case 3:
    case 7:
    case 8:
        motion_obj_step_motion((struct FieldObj *)obj->subB);
        advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)((u8 *)obj + 0x28));
        if (obj->flags20A & 2)
        {
            motion_obj_step_motion((struct FieldObj *)obj->subB);
            advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)((u8 *)obj + 0x28));
        }
        break;
    case 4:
        obj->step250--;
        obj->field26E--;
        if (obj->step250 >= 0)
        {
            h = gStepTable2e3a[(8 - obj->step250) * 2] << 8;
            *(s32 *)((u8 *)obj->subB + 0x18) = h - 0x400;
            obj->subA->sprite->unk6 = h / 32;
            obj->subA->sprite->unk4 = gStepTable2e3a[(8 - obj->step250) * 2 + 1];
        }
        break;
    case 5:
        obj->field26E--;
        break;
    case 6:
        obj->step250++;
        h = gStepTable2e3a[(8 - obj->step250) * 2] << 8;
        *(s32 *)((u8 *)obj->subB + 0x18) = h - 0x400;
        obj->subA->sprite->unk6 = h / 32;
        obj->subA->sprite->unk4 = gStepTable2e3a[(8 - obj->step250) * 2 + 1];
        break;
    }
    pair_call_entry_routine(obj, obj->subA);
    obj_advance_motion((struct FieldObj *)obj->subA);
    {
        struct VtSlot68 *slot = (struct VtSlot68 *)(*(u8 **)((u8 *)obj->subA + 0x338) + 0x68);

        slot->fn((u8 *)obj->subA + slot->off);
    }
    update_linked_pos((struct Obj *)obj->subA, (struct Obj **)((u8 *)obj + 0x28), 0, 0);
    pair_call_entry_routine(obj, obj->subB);
    obj_advance_motion((struct FieldObj *)obj->subB);
    {
        struct VtSlot68 *slot = (struct VtSlot68 *)(*(u8 **)((u8 *)obj->subB + 0x338) + 0x68);

        slot->fn((u8 *)obj->subB + slot->off);
    }
    update_linked_pos((struct Obj *)obj->subB, (struct Obj **)((u8 *)obj + 0x28), 0, 0);
    switch ((s16)(obj->subB->state4 - 0x2E))
    {
    case 0:
        if (*(s32 *)((u8 *)obj->subB + 0x258) < 0)
        {
            if (((((u32)*(u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1
                || ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
            {
                u16 frames;

                {
                    struct PairSub *b = obj->subB;
                    obj->subA->state4 = 0x31;
                    b->state4 = 0x31;
                }
                frames = *(u16 *)((u8 *)obj->subB + 0x2DE);
                obj_finish_move_step((struct FieldObj *)obj->subB);
                contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0, frames);
                ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
            }
            else
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x2F;
                b->state4 = 0x2F;
            }
        }
        if ((s16)obj->subB->state4 == 0x31)
            break;
        if (!(*(u16 *)((u8 *)obj->subB + 0x24) & 0x7878))
            break;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x30;
            b->state4 = 0x30;
        }
        obj_finish_move_step((struct FieldObj *)obj->subB);
        break;
    case 1:
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB))
            break;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x32;
            b->state4 = 0x32;
        }
        obj->step250 = 8;
        ((u8 *)obj->subB)[2] = ((u8 *)obj->subA)[2];
        obj->subB->dir24.dir = obj->subA->dir24.dir;
        obj->timer272 = 4;
        break;
    case 4:
        if (--obj->timer272 == 0)
            set_slot_value(0x56, -1);
        if (obj->step250 >= 0)
            break;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x33;
            b->state4 = 0x33;
        }
        ((struct Hi3 *)&obj->flags26B)->hi3 = 0;
        obj->field26E = 0x3C;
        break;
    case 5:
        if (obj->field26E < 0)
        {
            ((struct Bit1Bits *)&obj->flags208)->bit0 = 1;
            obj_set_id((struct UnitObj *)obj->subA, 0x1001);
            *(u16 *)((u8 *)obj->subA + 0x218) = 0x1001;
            ((struct Bit7 *)&obj->subA->stateBits214)->bit7 = 0;
            ((struct Bits352 *)&obj->subA->stateBits214)->bit6 = 0;
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0x34;
                b->state4 = 0x34;
            }
            break;
        }
        obj_init_from_table(obj->slots[((struct Hi3 *)&obj->flags26B)->hi3], 2, (struct TileObj *)obj->subA, obj->field26E / 4);
        ((struct Hi3 *)&obj->flags26B)->hi3++;
        break;
    case 6:
        if (obj->step250 != 8)
            break;
        motion_obj_set_move_target((struct FieldObj *)obj->subB, 4, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
            obj->move100);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
            (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
        ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
        {
            struct PairSub *b = obj->subB;
            obj->subA->state4 = 0x35;
            b->state4 = 0x35;
        }
        break;
    case 2:
        if (*(s32 *)((u8 *)obj->subB + 0x258) >= 0)
            goto settle;
        obj_finish_move_step((struct FieldObj *)obj->subB);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
            (obj->flagsFB & PAIR_SLOW_JUMP) ? 14 : 8);
        ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 2;
    case 7:
        if (*(s32 *)((u8 *)obj->subB + 0x258) < 0)
        {
            obj->subB->state4++;
            obj->subA->state4++;
        }
    case 3:
    case 8:
    settle:
        if (!(obj->state246 & 2) && obj_compare_depth((struct FieldObj *)obj->subB, (struct FieldObj *)obj->subA))
        {
            obj->subB->posX = *(s32 *)((u8 *)obj->subB + 0x34);
            obj->subB->posY = *(s32 *)((u8 *)obj->subB + 0x38);
            obj->subB->posZ = *(s32 *)((u8 *)obj->subB + 0x3C);
            *(s32 *)((u8 *)obj->subB + 0x18) = *(s32 *)((u8 *)obj->subB + 0x40);
            obj_finish_move_step((struct FieldObj *)obj->subB);
            ((struct Bit1Bits *)&obj->state246)->bit1 = 1;
        }
        if (*(s32 *)((u8 *)obj->subB + 0x25C) != -1)
            break;
        {
            u32 turn;

            if ((s16)obj->subB->state4 == 0x36)
            {
                {
                    u8 *bState = *(u8 **)((u8 *)obj->subB + 0x368);

                    **(u8 **)((u8 *)obj->subA + 0x368) = 0;
                    *bState = 0;
                }
                {
                    struct PairSub *b = obj->subB;
                    struct PairSub *a = obj->subA;

                    a->move23E = obj->move100;
                    b->move23E = obj->move100;
                    a->move260 = obj->move100;
                    b->move260 = obj->move100;
                }
                ((struct Bit5 *)((u8 *)obj->subA + 0x35B))->bit5 = 0;
                (*(u8 **)((u8 *)obj->subA + 0x368))[0x10] = (*(u8 **)((u8 *)obj->subA + 0x368))[0x12];
                (*(u8 **)((u8 *)obj->subA + 0x368))[0x12] = 0xFF;
                advance_anim_frame((struct SceneObj *)obj, (struct SubPart *)obj->subA, 0, 0);
                ((struct Hi3 *)&obj->flags26B)->hi3 = 0;
                ((struct Mid3 *)&obj->state246)->mid3 = 0;
                turn = 1;
            }
            else
                turn = 0;
            {
                struct PairSub *b = obj->subB;
                obj->subA->state4 = 0;
                b->state4 = 0;
            }
            {
                struct PairSub *b = obj->subB;
                ((struct Bit3Set *)&obj->subA->flags358)->bit3 = 0;
                ((struct Bit3Set *)&b->flags358)->bit3 = 0;
            }
            {
                struct PairSub *b = obj->subB;
                ((struct Bits352 *)&obj->subA->flags351)->bit6 = 0;
                ((struct Bits352 *)&b->flags351)->bit6 = 0;
            }
            ((struct StateLo3 *)&obj->subB->stateBits214)->lo3 = 3;
            obj_finish_move_step((struct FieldObj *)obj->subB);
            ((u8 *)obj->subB)[2] = ((u8 *)obj->subB)[0x24] << 5;
            ((struct Bit7 *)&obj->select20B)->bit7 = 0;
            if (turn)
                pair_turn_and_sample((struct SceneObj *)obj, 0);
        }
        if (obj->flags20A & 2)
            pair_sub_state_3a(obj, obj->subA);
        break;
    }
}

/* bits 0-2 of the sub object byte +0x24 */
struct Cell24Bits
{
    u8 filler0[0x24];
    u8 lo3 : 3;
    u8 rest : 5;
};

/* bits 0-1 and 2-3 of the sprite byte +0x1F */
struct SprLayerBits
{
    u8 lo2 : 2;
    u8 b23 : 2;
    u8 rest : 4;
};

/* the same fields, read as a byte */
struct SprLayerP
{
    u8 lo2 : 2;
    u8 b23 : 2;
    u8 rest : 4;
} __attribute__((packed));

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

/* The entry that the slot byte of a sub object selects. */
static inline struct PairSub *pair_slot_entry(struct PairObj *obj, struct PairSub *sub)
{
    return obj->entries[((s32)(sub->slot33C << 25)) >> 25];
}

/*
 * A and B start state 0x1D: B jumps over to A's spot in MOVE_BY_FRAMES (8 frames, 14 when slow).
 * The jump is 0x24 pixels plus the height A stands above B, capped at 0x24 unless A is higher
 * on a layer both share.
 */
void pair_start_state_1d(struct PairObj *obj)
{
    s32 maxHeight;
    s32 jumpHeight;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);
    ((struct Bit1Bits *)&obj->state246)->bit1 = 0;
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    {
        u8 *framesB = obj->subB->frames;
        *obj->subA->frames = 4;
        *framesB = 4;
    }
    {
        struct PairSub *subB = obj->subB;
        obj->subA->state4 = 0x1D;
        subB->state4 = 0x1D;
    }
    {
        struct PairSub *subB = obj->subB;
        ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bit6Bits *)&subB->flags351)->bit6 = 1;
    }
    {
        struct PairSub *subB = obj->subB;
        ((struct Bit3Bits *)&obj->subA->flags358)->bit3 = 1;
        ((struct Bit3Bits *)&subB->flags358)->bit3 = 1;
    }
    obj->field258 = 0;
    ((struct Hi3Bits *)&obj->state246)->hi3 = ((struct Cell24Bits *)obj->subA)->lo3;

    maxHeight = 0x24;
    if (obj->subA->posZ + obj->subA->posZB > obj->subB->posZ + obj->subB->posZB)
    {
        /* type26 bits 4-5: the layers the object stands on */
        u8 layersA = obj->subA->type26.byte;
        u8 layersB = obj->subB->type26.byte;
        if ((((u32)(layersA & layersB)) << 26) >> 30)
            maxHeight = obj->subA->posZ - obj->subB->posZ + 0x24;
    }
    jumpHeight = ((obj->subA->posZ + obj->subA->posZB) - (obj->subB->posZ + obj->subB->posZB)) / 0x100 + 0x24;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    motion_obj_set_move_target((struct FieldObj *)obj->subB, jumpHeight, PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31),
        obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100, 0,
        (obj->flagsFB & PAIR_SLOW_JUMP) ? 0xE : 8);
    ((struct Bit7Bits *)&obj->select20B)->bit7 = 1;
    set_slot_value(0x2B, -1);
}

/*
 * A in state 0x23 or 0x29 and within 8 pixels of the height of its slot entry: A and B start
 * state 0x27, A moves onto the entry (keeping its own height), A's sprite takes the entry's base
 * layer (bits 2-3) and B's sprite the layer the entry is drawn on now (bits 0-1).
 */
void pair_start_state_27(struct PairObj *obj)
{
    struct PairSub *entry;
    s32 heightA;
    s32 entryHeight;
    s32 reach;

    if ((s16)obj->subA->state4 != 0x23 && (s16)obj->subA->state4 != 0x29)
        return;
    heightA = (obj->subA->posZ + obj->subA->posZB) / 0x100;
    entry = pair_slot_entry(obj, obj->subA);
    entryHeight = entry->posZ + entry->posZB;
    if (entryHeight < 0)
        entryHeight += 0xFF;
    entryHeight >>= 8;
    reach = heightA + 8;
    if (reach < entryHeight)
        return; /* the entry is more than 8 pixels above A */
    if (reach - 0x10 > entryHeight)
        return; /* A is more than 8 pixels above the entry */
    {
        struct PairSub *subB = obj->subB;
        obj->subA->state4 = 0x27;
        subB->state4 = 0x27;
    }
    {
        struct PairSub *subB = obj->subB;
        ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bit6Bits *)&subB->flags351)->bit6 = 1;
    }
    /* A moves to the entry's x/y, keeping its own height */
    entry = pair_slot_entry(obj, obj->subA);
    contacts_obj_start_move((struct MoveObj *)obj->subA, MOVE_BY_SPEED, 0, entry->posX / 0x100, entry->posY / 0x100,
        (obj->subA->posZ + obj->subA->posZB) / 0x100, 0);
    ((struct Half20A *)&obj->flags20A)->b78 = 1;
    ((struct Bit0Bits *)&obj->subA->flags20D)->bit0 = 1;
    ((struct Bit4Bits *)&obj->subA->flags20D)->bit4 = 0;
    /* A takes the entry's base layer, B the layer the entry is drawn on */
    {
        struct PairSpr *sprite = obj->subA->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23
            = ((struct SprLayerP *)&pair_slot_entry(obj, obj->subA)->sprite->flags1F)->b23;
    }
    ((struct Bit4Bits *)&obj->subB->flags20D)->bit4 = 0;
    {
        struct PairSpr *sprite = obj->subB->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23
            = ((struct SprLayerP *)&pair_slot_entry(obj, obj->subA)->sprite->flags1F)->lo2;
    }
    sound_stop_song(0x5D);
    set_slot_value(0x8E, -1);
}

/*
 * A in state 0x21-0x24 or 0x2C: A and B start state 0x2A and A moves onto its slot entry. The
 * pair remembers the slot and a height 0x60 pixels above the entry; A's and B's sprites take the
 * entry's layer, and the entry is drawn one layer below.
 */
void pair_start_state_2a(struct PairObj *obj)
{
    struct PairSub *entry;
    s32 slot;
    u16 state;

    state = obj->subA->state4;
    if ((u16)(state - 0x21) > 3 && state != 0x2C)
        return;
    slot = ((s32)(obj->subA->slot33C << 25)) >> 25;
    entry = obj->entries[slot];
    obj->field25C = slot;
    obj->field254 = entry->posZ + entry->posZB + 0x6000;
    {
        struct PairSub *subB = obj->subB;
        obj->subA->state4 = 0x2A;
        subB->state4 = 0x2A;
    }
    {
        struct PairSub *subB = obj->subB;
        ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
        ((struct Bit6Bits *)&subB->flags351)->bit6 = 1;
    }
    /* A moves to the entry's x/y, keeping its own height */
    contacts_obj_start_move((struct MoveObj *)obj->subA, 1, 0, entry->posX / 0x100, entry->posY / 0x100,
        (obj->subA->posZ + obj->subA->posZB) / 0x100, 0);
    ((struct Half20A *)&obj->flags20A)->b78 = 1;
    obj->field252 = 2;
    ((struct Bit0Bits *)&obj->subA->flags20D)->bit0 = 1;
    ((struct Bit4Bits *)&obj->subA->flags20D)->bit4 = 0;
    /* A and B are drawn on the entry's layer */
    {
        struct PairSpr *sprite = obj->subA->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23
            = ((struct SprLayerP *)&entry->sprite->flags1F)->b23;
    }
    ((struct Bit4Bits *)&obj->subB->flags20D)->bit4 = 0;
    {
        struct PairSpr *sprite = obj->subB->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23
            = ((struct SprLayerP *)&entry->sprite->flags1F)->b23;
    }
    /* and the entry one layer below */
    ((struct SprLayerBits *)&entry->sprite->flags1F)->lo2 = ((struct SprLayerP *)&entry->sprite->flags1F)->b23 - 1;
    ((struct Bit4Bits *)&entry->flags20D)->bit4 = 0;
    ((struct Bit6Bits *)&obj->subA->flags20D)->bit6 = 0;
    {
        struct PairSub *subB = obj->subB;
        ((struct StateLo3 *)&obj->subA->stateBits214)->lo3 = 2;
        ((struct StateLo3 *)&subB->stateBits214)->lo3 = 2;
    }
}
