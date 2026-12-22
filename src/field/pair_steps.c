/* Pair state starts for jump, lift, slot and climb states, with the pair tick and its layer
 * helpers. */

#include "global.h"
#include "struct/bit1_bits.h"
#include "struct/bit3_bits.h"
#include "struct/bit6_bits.h"
#include "struct/room.h"
#include "struct/bit5.h"
#include "struct/pair_sprite.h"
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
#include "field/obj_entry_update.h"
#include "struct/pair_anim_src.h"
#include "globals.h"
#include "struct/field_obj.h"

struct FieldObj;

struct PairRoutineSlot
{
    s16 thisOffset;
    u16 filler2;
    void (*fn)(void *self, void *entry, s32 count, s32 zero);
};

/* Per-frame update of the hero pair: the other entries (2 and up) and then the two heroes
 * (entries 0 and 1) get a chance to ride a platform, then the step for hero A's current
 * action (subA->frames[0]) runs, and the contacts of both heroes are updated. */
void obj_pair_tick(struct Room *obj)
{
    s32 i;

    if (obj->phase12A != 0)
    {
        for (i = 2; i < obj->entryCount; i++)
            obj_try_ride_platform(obj->entries[i], (struct FieldObj **)obj->entries);
        obj_update_entities((struct EntObj *)obj);
        process_obj_entries((struct EntObj *)obj);
        for (i = 0; i < 2; i++)
            obj_try_ride_platform(obj->entries[i], (struct FieldObj **)obj->entries);
        if ((obj->flags209 & 0x20) != 0)
            dispatch_sub_state(obj);
        else
        {
            switch (*((u8 *)obj->subA->u.bro.slot))
            {
            case 3:
                pair_b_state_10_1c(obj);
                break;
            case 4:
                pair_frame4_step(obj);
                break;
            case 5:
                pair_state_2e_3a(obj);
                break;
            case 6:
            case 7:
                pair_state_step(obj);
                break;
            case 9:
                pair_state_a_49_4c(obj);
                break;
            case 10:
                pair_b_state_step(obj);
                break;
            case 11:
                pair_ab_step_59_6a(obj);
                break;
            case 12:
                pair_state_6c_76_step(obj);
                break;
            case 13:
                pair_state_7a_7f(obj);
                break;
            case 14:
            case 15:
                pair_b_state_80_8f(obj);
                break;
            case 16:
            case 17:
                pair_b_state_90_9f_step(obj);
                break;
            case 18:
            case 19:
                pair_state_a1_b2_step(obj);
                break;
            }
        }
        if (obj->phase12A <= 2 && (obj->flagsF9 & 0x30) == 0)
        {
            obj_update_contacts((struct CtPair *)obj, (struct CtObj *)obj->subA, 0);
            obj_update_contacts((struct CtPair *)obj, (struct CtObj *)obj->subB, 0);
        }
        else
        {
            obj_shift_state_slots(obj->subA);
            obj_shift_state_slots(obj->subB);
        }
    }
}

/* Step of the bros pair for one action (state246 bits 2-4). It marks the pair (flags20A bit 1)
   and both bros (flags351 bit 6) as busy, then:
   - phase 1, while action 2 runs: unless subB's state is above 100, snaps subB onto subA when
     `snapStuck` is set and subB is stuck in a wall or another object, then calls pair_ab_jump_start;
   - any other phase, once subA's frame number is above 2 and the action isn't 2: runs the action
     (1: subA's state 3A, 3: snap subB as above and restart the bros' states, 4: subA's step,
     5/6: stop the action's sounds). */
void pair_kind8_step(struct Room *pair, u32 phase, u32 snapStuck)
{
    u8 *pairFlags;

    if (phase == 1)
    {
        if (pair->state246.bits.mode != 2)
            return;
        pairFlags = &pair->flags20A;
        *pairFlags |= 2;
        pair->subA->u.bro.touch.bytes.b351 |= 0x40;
        {
            u8 *subFlags = &pair->subB->u.bro.touch.bytes.b351;
            *subFlags |= 0x40;
        }
        if ((s16)pair->subB->action > 100)
            return;
        if (snapStuck != 0 && overlaps_entry_lists(pair, pair->subB))
        {
            pair->subB->posX = pair->subA->posX;
            pair->subB->posY = pair->subA->posY;
            pair->subB->posZ = pair->subA->posZ;
            pair->subB->zOffset = pair->subA->zOffset;
            pair->subB->prev.posX = pair->subA->prev.posX;
            pair->subB->prev.posY = pair->subA->prev.posY;
            pair->subB->prev.posZ = pair->subA->prev.posZ;
            pair->subB->prev.zOffset = pair->subA->prev.zOffset;
        }
        pair_ab_jump_start(pair);
        return;
    }
    if (pair->state246.bits.mode == 2)
        return;
    if (*((u8 *)pair->subA->u.bro.slot) <= 2)
        return;
    pairFlags = &pair->flags20A;
    *pairFlags |= 2;
    pair->subA->u.bro.touch.bytes.b351 |= 0x40;
    {
        u8 *subFlags = &pair->subB->u.bro.touch.bytes.b351;
        *subFlags |= 0x40;
    }
    switch (pair->state246.bits.mode)
    {
    case 0:
    case 2:
        break;
    case 1:
        if ((pair->subA->u.bro.flags.bytes.b358 & 8) == 0)
            pair_sub_state_3a(pair, pair->subA);
        break;
    case 3:
        if (snapStuck != 0 && overlaps_entry_lists(pair, pair->subB))
        {
            pair->subB->posX = pair->subA->posX;
            pair->subB->posY = pair->subA->posY;
            pair->subB->posZ = pair->subA->posZ;
            pair->subB->zOffset = pair->subA->zOffset;
            pair->subB->prev.posX = pair->subA->prev.posX;
            pair->subB->prev.posY = pair->subA->prev.posY;
            pair->subB->prev.posZ = pair->subA->prev.posZ;
            pair->subB->prev.zOffset = pair->subA->prev.zOffset;
        }
        {
            struct FieldObj *second = pair->entries[1];
            u16 state = second->action;
            if (!((u16)(state - 0x40) <= 5 || (u16)(state - 0x3B) <= 2))
                pair_sub_jump_state_3e(pair, second);
        }
        if ((((struct FieldObj *)pair->entries[0])->flags.bytes.b20C & 1) != 0)
        {
            u16 firstState = ((struct FieldObj *)pair->entries[0])->action;
            if ((u16)(firstState - 5) <= 4)
                obj_start_state(pair->entries[0]);
            else if ((u16)(firstState - 0xA) <= 2)
                obj_enter_stage3_unlink(pair->entries[0]);
        }
        break;
    case 4:
        if ((u16)(pair->subA->action - 0x49) > 2)
        {
            if (*((u8 *)pair->subA->u.bro.slot) == 0xA)
                pair_b_hop_off_a_56(pair);
            else
                pair_part_start_move(pair, pair->entries[1]);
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

/* frames[0x16] of a pair sub: which layers it is drawn over (bits 0-6) and whether its tiles were loaded. */
struct FrameLayers
{
    u8 layers : 7;
    u8 loaded : 1;
} __attribute__((packed));

extern const s16 gProbeOffsets083a1288[];
extern const u8 gFrameMaskTable[];

void update_sub_pair_layers(struct Room *obj)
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
    if (obj->subA->u.bro.flags.bytes.b358 & 8)
        return;
    if (obj_compare_depth((struct FieldObj *)obj->subA, (struct FieldObj *)obj->subB) != 0 ||
        (obj->subA->touch.bytes.b26 & 0xC) || (obj->subB->touch.bytes.b26 & 0xC))
        ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
    if (obj_compare_depth((struct FieldObj *)obj->subA, (struct FieldObj *)obj->subB) != 0 &&
        obj->subA->posZ + obj->subA->zOffset != obj->subB->posZ + obj->subB->zOffset)
        ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x10;
    if (obj->subA->index == 1 && obj->subA->standingOn != -1)
        ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x20;
    if (obj_on_tile_18((struct TileObj *)obj->subA))
        ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x20;
    if (!(obj->subA->u.bro.flags.bytes.b35B & 0x10))
    {
        if (obj->subA->touch.bits.dir != obj->subB->touch.bits.dir)
        {
            ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
        }
        else
        {
            switch (obj->subA->touch.bits.dir)
            {
            case 0:
                if ((obj->subA->posX & ~0xFF) != (obj->subB->posX & ~0xFF) ||
                    (obj->subA->posY & ~0xFF) + 0x1000 > (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
                break;
            case 1:
                if ((obj->subA->posX & ~0xFF) - 0xC00 < (obj->subB->posX & ~0xFF) ||
                    (obj->subA->posY & ~0xFF) + 0xC00 > (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
                break;
            case 2:
                if ((obj->subA->posY & ~0xFF) != (obj->subB->posY & ~0xFF) ||
                    (obj->subA->posX & ~0xFF) - 0x1000 < (obj->subB->posX & ~0xFF))
                    ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
                break;
            case 3:
                if ((obj->subA->posX & ~0xFF) - 0xC00 < (obj->subB->posX & ~0xFF) ||
                    (obj->subA->posY & ~0xFF) - 0xC00 < (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
                break;
            case 4:
                if ((obj->subA->posX & ~0xFF) != (obj->subB->posX & ~0xFF) ||
                    (obj->subA->posY & ~0xFF) - 0x1000 < (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
                break;
            case 5:
                if ((obj->subA->posX & ~0xFF) + 0xC00 > (obj->subB->posX & ~0xFF) ||
                    (obj->subA->posY & ~0xFF) - 0xC00 < (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
                break;
            case 6:
                if ((obj->subA->posY & ~0xFF) != (obj->subB->posY & ~0xFF) ||
                    (obj->subA->posX & ~0xFF) + 0x1000 > (obj->subB->posX & ~0xFF))
                    ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
                break;
            case 7:
                if ((obj->subA->posX & ~0xFF) + 0xC00 > (obj->subB->posX & ~0xFF) ||
                    (obj->subA->posY & ~0xFF) + 0xC00 > (obj->subB->posY & ~0xFF))
                    ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
                break;
            }
        }
    }

    for (probe = 0; probe < 4; probe++)
    {
        tile = (struct PairTile *)tile_query(obj->map304, obj->subA->posX + gProbeOffsets083a1288[probe * 2],
                                             obj->subA->posY + gProbeOffsets083a1288[probe * 2 + 1],
                                             &probeLevelA, &probeLevelB, &probeLevelC, (u8)0,
                                             (u8)((obj->subA->flags.bytes.b20D >> 3) & 1));
        if (obj->subA->posZ == probeLevelA)
        {
            if (tile->kindA > 3u)
                ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
            if (obj->state246.bits.mode == 0 && obj->subA->index == 1 && tile->kindA == 1 && tile->kind == 1)
                ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x20;
        }
        else if (obj->subA->posZ == probeLevelC)
        {
            if (tile->slope >= 4 && tile->slope <= 6)
                ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x60;
            if (obj->state246.bits.mode == 0 && obj->subA->index == 1 && tile->kind == 1 && tile->slope == 1)
                ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x20;
        }
        else
        {
            if (obj->state246.bits.mode == 0 && obj->subA->index == 1)
                ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers |= 0x20;
        }
    }

    if (obj->flags2B8 & 0x10)
    {
        ((struct FrameLayers *)&((u8 *)obj->subA->u.bro.slot)[0x16])->loaded = 0;
        ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->loaded = 0;
    }
    else
    {
        layerMask = gFrameMaskTable[((u8 *)obj->subA->u.bro.slot)[2] * 2];
        ((struct FrameLayers *)&((u8 *)obj->subA->u.bro.slot)[0x16])->loaded = 0;
        if (layerMask & ((struct FrameLayers *)&((u8 *)obj->subA->u.bro.slot)[0x16])->layers)
        {
            dmaBusy = ((u8 *)obj->subA->u.bro.slot)[0x17] & 0x80;
            if (dmaBusy == 0)
                dma_copy_or_queue(obj->table->src10->tiles + 0x1100,
                                  (void *)(0x06010FC0 + (obj->subA->index << 10)), 0x80, 0x20, dmaBusy);
            ((struct FrameLayers *)&((u8 *)obj->subA->u.bro.slot)[0x16])->loaded = 1;
        }
        layerMask =
            gFrameMaskTable[((u8 *)obj->subB->u.bro.slot)[2] * 2 + (((u32)obj->flags208 << 27) >> 31)];
        ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->loaded = 0;
        if (layerMask & ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->layers)
        {
            dmaBusy = ((u8 *)obj->subB->u.bro.slot)[0x17] & 0x80;
            if (dmaBusy == 0)
                dma_copy_or_queue(obj->table->src10->tiles + 0x1100,
                                  (void *)(0x06010FC0 + (obj->subB->index << 10)), 0x80, 0x20, dmaBusy);
            ((struct FrameLayers *)&((u8 *)obj->subB->u.bro.slot)[0x16])->loaded = 1;
        }
    }
}

/* Calls sub's method at routine slot 0x60 on the tail of the pair's entry list, entries[start..]
   (entryCount - start of them), for up to two start indices. The first is idx10E when it's set and
   sub's mode352 bit 7 is on, else idx110; the second is the first set one of idx114, idx116 and
   idx11A. A start of 0 means no call. */
void pair_call_entry_routine(struct Room *obj, struct FieldObj *sub)
{
    s32 start;
    u8 *first;
    u8 *index;
    u8 value;

    first = &obj->first1;
    if (*first != 0 && (sub->u.bro.touch.bytes.b352 & 0x80) != 0)
        start = *first;
    else
    {
        index = &obj->listAStart;
        value = *index;
        start = 0;
        if (value != 0)
            start = value;
    }

    if (start > 0)
    {
        struct PairRoutineSlot *method = (struct PairRoutineSlot *)(((u8 *)sub->klass) + 0x60);
        method->fn((u8 *)sub + method->thisOffset, &obj->entries[start], obj->entryCount - start, 0);
    }
    index = &obj->listB1Start;
    if (*index != 0)
        start = *index;
    else
    {
        index = &obj->listB2Start;
        if (*index != 0)
            start = *index;
        else
        {
            index = &obj->animStart;
            if (*index != 0)
                start = *index;
            else
                start = 0;
        }
    }

    if (start > 0)
    {
        struct PairRoutineSlot *method = (struct PairRoutineSlot *)(((u8 *)sub->klass) + 0x60);
        method->fn((u8 *)sub + method->thisOffset, &obj->entries[start], obj->entryCount - start, 0);
    }
}

/* Common start of the pair state starts: facing, slots, animation. */
static inline void pair_start_begin(struct Room *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    obj_shift_state_slots(obj->subA);
    advance_anim_frame(obj, obj->subA, 0, 0);
    obj->state246.bits.bit1 = 0;
}

// Pair state 0x10: B jumps onto A. B's position is snapped to whole pixels (or onto A
// when within 4 pixels), both enter state 0x10, and B starts a jump to A's position high
// enough to clear the difference in height.
void pair_start_state_10(struct Room *obj)
{
    s32 maxHeight;
    s32 jumpHeight;

    pair_start_begin(obj);
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    obj->subB->posX &= ~0xFF;
    obj->subB->posY &= ~0xFF;
    obj->subB->prev.posX = obj->subB->posX;
    obj->subB->prev.posY = obj->subB->posY;
    /* B snaps onto A when it is within 4 pixels. */
    if (obj->subB->posX >= obj->subA->posX - 0x400 && obj->subB->posX <= obj->subA->posX + 0x400 &&
        obj->subB->posY >= obj->subA->posY - 0x400 && obj->subB->posY <= obj->subA->posY + 0x400)
    {
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
    }
    {
        u8 *framesB = (u8 *)obj->subB->u.bro.slot;
        *((u8 *)obj->subA->u.bro.slot) = 3;
        *framesB = 3;
    }
    {
        struct FieldObj *subB = obj->subB;
        obj->subA->action = 0x10;
        subB->action = 0x10;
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

    /* The jump is 0x20 high, more when A stands higher on a shared layer. */
    maxHeight = 0x20;
    if (obj->subA->posZ > obj->subB->posZ)
    {
        u8 layersA = obj->subA->touch.bytes.b26;
        u8 layersB = obj->subB->touch.bytes.b26;
        if ((((u32)(layersA & layersB)) << 26) >> 30)
            maxHeight = obj->subA->posZ - obj->subB->posZ + 0x20;
    }
    jumpHeight =
        ((obj->subA->posZ + obj->subA->zOffset) - (obj->subB->posZ + obj->subB->zOffset)) / 0x100 + 0x20;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    /* flagFB bit 2 halves the gravity and stretches the jump from 8 to 14 frames. */
    motion_obj_set_move_target((struct FieldObj *)obj->subB, jumpHeight,
                               0xEE >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, 2, 0, obj->subA->posX / 0x100,
                            obj->subA->posY / 0x100, 0, (obj->flagsFB & 4) ? 0xE : 8);
    ((struct Bit7Bits *)&obj->flags20B)->bit7 = 1;
    set_slot_value(0x2B, -1);
}

struct Bit3Set
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 rest : 4;
};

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

/* Room.flagsFB bit 2: half gravity, slower jumps */
#define PAIR_SLOW_JUMP 4
/* the gravity of a pair jump, halved by PAIR_SLOW_JUMP */
#define PAIR_JUMP_GRAVITY 0xEE

/* Facing, slot shift and animation step for A at the start of a pair state. */
static inline void pair_start_anim(struct Room *obj)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    obj_shift_state_slots(obj->subA);
    advance_anim_frame(obj, obj->subA, 0, 0);
}

extern const s8 gHopCurveHeights[];

void pair_b_state_10_1c(struct Room *obj)
{
    s32 h;
    u16 frames;
    s32 x;
    s32 y;
    s32 dy;
    u32 dir;
    u32 turn;
    struct FieldObj **pb;

    switch ((s16)(obj->subB->action - 0x10))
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
        obj->subB->posZ = obj->subA->posZ;
        obj->subB->zOffset = obj->subA->zOffset + h - 0x400;
        ((struct PairSprite *)obj->subA->sprite)->half6 = h / 32;
        break;
    case 9:
    case 10:
        follow_obj_move_step((struct FollowObj *)obj, (u16 *)obj->keys);
        child_forward_obj_step_motion(obj->subA, (struct CtObj **)((u8 *)obj + 0x28));
        break;
    }
    pair_call_entry_routine(obj, obj->subA);
    obj_advance_motion((struct FieldObj *)obj->subA);
    {
        struct VtSlot68 *slot = (struct VtSlot68 *)(((u8 *)obj->subA->klass) + 0x68);

        slot->fn((u8 *)obj->subA + slot->off);
    }
    update_linked_pos(obj->subA, (void **)((u8 *)obj + 0x28), 0, 0);
    if ((u16)(obj->subB->action - 0x19) <= 1)
    {
        obj->subB->touch.bits.onUpperFloor = obj->subA->touch.bits.onUpperFloor;
        ((u8 *)obj->subB)[2] = ((u8 *)obj->subA)[2];
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
        obj->subB->posZ = obj->subA->posZ;
        obj->subB->zOffset = obj->subA->zOffset + 0x1C00;
        obj->subB->cellX = ((u32)obj->subA->cellX);
        obj->subB->cellY = ((u32)obj->subA->cellY);
    }
    else
    {
        pair_call_entry_routine(obj, obj->subB);
        obj_advance_motion((struct FieldObj *)obj->subB);
        {
            struct VtSlot68 *slot = (struct VtSlot68 *)(((u8 *)obj->subB->klass) + 0x68);

            slot->fn((u8 *)obj->subB + slot->off);
        }
        update_linked_pos(obj->subB, (void **)((u8 *)obj + 0x28), 0, 0);
    }
    switch ((s16)(obj->subB->action - 0x10))
    {
    case 0:
        if (obj->subB->speedZ < 0)
        {
            if (((((u32) * (u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1 ||
                ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
            {
                {
                    struct FieldObj *b = obj->subB;
                    obj->subA->action = 0x13;
                    b->action = 0x13;
                }
                frames = obj->subB->moveTime;
                obj_finish_move_step((struct FieldObj *)obj->subB);
                contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY,
                                        0, frames);
                ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 2;
            }
            else
            {
                struct FieldObj *b = obj->subB;
                obj->subA->action = 0x11;
                b->action = 0x11;
            }
        }
        if ((s16)obj->subB->action == 0x13)
            break;
        if (!(*(u16 *)((u8 *)obj->subB + 0x24) & 0x7878))
            break;
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0x12;
            b->action = 0x12;
        }
        obj_finish_move_step((struct FieldObj *)obj->subB);
        break;
    case 1:
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB))
            break;
        if (!obj_tile_corners_check((struct TileObj *)obj->subB))
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0x14;
            b->action = 0x14;
        }
        else
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0x16;
            b->action = 0x16;
        }
        ((u8 *)obj->subA)[0x23B] = 0xFF;
        *(u32 *)((u8 *)obj->subB + 0x20C) &= 0xFFFC7FFF;
        ((u8 *)obj)[0x250] = 0;
        ((u8 *)obj->subB)[2] = ((u8 *)obj->subA)[2];
        obj->subB->touch.bits.dir = obj->subA->touch.bits.dir;
        obj->subB->touch.bits.onUpperFloor = obj->subA->touch.bits.onUpperFloor;
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
        break;
    case 4:
        if ((((u8 *)obj)[0x20A] & 2) || obj_test_mode(obj, 0) ||
            ((((u32) * (u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1 ||
            ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0x16;
            b->action = 0x16;
        }
        else if (obj_test_mode(obj, 1))
        {
            if ((u8)(((u8 *)obj)[0x250] - 4) <= 0x11)
            {
                struct PairSprite *sprite;
                u16 zero;

                obj->subB->zOffset = obj->subA->zOffset + 0x1C00;
                sprite = ((struct PairSprite *)obj->subA->sprite);
                zero = 0;
                sprite->half6 = 0x100;
                ((u8 *)obj->subA)[0x23B] = zero;
                {
                    struct FieldObj *b = obj->subB;
                    ((struct Bits352 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
                    ((struct Bits352 *)&b->u.bro.touch.bytes.b351)->bit6 = 0;
                }
                obj->subA->posX &= 0xFFFFFF00;
                obj->subA->posY &= 0xFFFFFF00;
                obj->subA->prev.posX = obj->subA->posX;
                obj->subA->prev.posY = obj->subA->posY;
                if (obj->flagsFB & PAIR_SLOW_JUMP)
                {
                    obj_init_motion((struct FieldObj *)obj->subA, 0x3E8, 0x20, -1);
                    obj->subA->moveSpeed = 0x80;
                }
                else
                {
                    obj_init_motion((struct FieldObj *)obj->subA, 0x75E, 0x75, -1);
                    obj->subA->moveSpeed = 0x100;
                }
                obj->subA->boxHeight = obj->subA->boxHeight + obj->subB->boxHeight - 0x800;
                obj->subA->tileBoxHeight = obj->subA->tileBoxHeight + obj->subB->tileBoxHeight - 0x800;
                ((struct PairSprite *)obj->subA->sprite)->half4 = 0x100;
                {
                    struct FieldObj *b = obj->subB;
                    obj->subA->action = 0x19;
                    b->action = 0x19;
                }
                set_slot_value(0xAC, -1);
            }
            else
            {
                struct FieldObj *b = obj->subB;
                obj->subA->action = 0x15;
                b->action = 0x15;
            }
        }
    case 5:
    case 6:
        if (++((u8 *)obj)[0x250] != 0x19)
            break;
        if ((s16)obj->subB->action == 0x16)
        {
            motion_obj_set_move_target((struct FieldObj *)obj->subB, 4,
                                       PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
            contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                                    (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
            ((u8 *)obj->subA)[0x23B] = 0;
            *(u32 *)((u8 *)obj->subB + 0x20C) = (*(u32 *)((u8 *)obj->subB + 0x20C) & 0xFFFC7FFF) | 0x8000;
            ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 2;
            {
                struct FieldObj *b = obj->subB;
                obj->subA->action = 0x1B;
                b->action = 0x1B;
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
                struct FieldObj *b = obj->subB;
                obj->subA->action = 0x17;
                b->action = 0x17;
            }
            set_slot_value(0x2B, -1);
        }
        break;
    case 7:
        if (obj->subB->speedZ > 0)
            break;
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0x18;
            b->action = 0x18;
        }
        break;
    case 8:
    {
        struct FieldObj *b = obj->subB;
        struct FieldObj *a = obj->subA;

        if (b->zOffset > a->zOffset + 0x1C00)
            break;
        a->action = 0x14;
        b->action = 0x14;
        ((u8 *)obj)[0x250] = 0;
    }
    break;
    case 9:
        if (((((u32) * (u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1 ||
            ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
        {
            obj->subA->zOffset = obj->subB->zOffset - 0x1C00;
            obj->subA->speedZ = -obj->subA->speedZ;
        }
        if (obj->subA->speedZ < 0)
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0x1A;
            b->action = 0x1A;
        }
    case 10:
        if (obj->subA->jumpFrame != -1)
            break;
        {
            s8 c = ((s8 *)obj->subA)[1];

            if (c != -1 && (((struct FieldObj *)obj->entries[c])->flags.bytes.b20E & 0x38) == 0x18)
                break;
        }
        obj->subA->posX &= 0xFFFFFF00;
        obj->subA->posY &= 0xFFFFFF00;
        obj->subB->posX &= 0xFFFFFF00;
        obj->subB->posY &= 0xFFFFFF00;
        x = obj->subB->posX / 0x100 + gDirVectors[(dir = obj->subB->touch.bits.dir, dir ^= 4) * 2] / 16;
        dy = gDirVectors[dir * 2 + 1];
        y = obj->subB->posY / 0x100 + ((((u8 *)obj->subA)[0x353] & 0x30) ? dy / 32 : dy / 16);
        {
            struct FieldObj *b = obj->subB;
            ((struct Bits352 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 1;
            ((struct Bits352 *)&b->u.bro.touch.bytes.b351)->bit6 = 1;
        }
        {
            struct FieldObj *b = obj->subB;

            b->speedY = 0;
            b->speedX = 0;
        }
        {
            struct FieldObj *a = obj->subA;

            a->speedY = 0;
            a->speedX = 0;
        }
        obj->subA->moveSpeed = obj->move100;
        motion_obj_set_move_target((struct FieldObj *)obj->subB, 4,
                                   PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, x, y, 0,
                                (obj->flagsFB & PAIR_SLOW_JUMP) ? 14 : 8);
        *(u32 *)((u8 *)obj->subB + 0x20C) = (*(u32 *)((u8 *)obj->subB + 0x20C) & 0xFFFC7FFF) | 0x8000;
        ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 2;
        obj->subA->boxHeight = obj->subA->boxHeight - obj->subB->boxHeight + 0x800;
        obj->subA->tileBoxHeight = obj->subA->tileBoxHeight - obj->subB->tileBoxHeight + 0x800;
        obj->subB->linkIndex = obj->subA->linkIndex;
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0x1B;
            b->action = 0x1B;
        }
        set_slot_value(0x2B, -1);
        break;
    case 2:
        if (obj->subB->speedZ >= 0)
            goto settle;
        obj_finish_move_step((struct FieldObj *)obj->subB);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                                (obj->flagsFB & PAIR_SLOW_JUMP) ? 14 : 8);
        ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 2;
    case 11:
        if (obj->subB->speedZ < 0)
        {
            obj->subB->action++;
            obj->subA->action++;
        }
    case 3:
    case 12:
    settle:
        if (!obj->state246.bits.bit1 &&
            obj_compare_depth((struct FieldObj *)obj->subB, (struct FieldObj *)obj->subA))
        {
            obj->subB->posX = obj->subB->prev.posX & 0xFFFFFF00;
            obj->subB->posY = obj->subB->prev.posY & 0xFFFFFF00;
            obj->subB->zOffset += obj->subB->posZ;
            obj->subB->posZ = obj->subB->prev.posZ;
            obj->subB->zOffset -= obj->subB->posZ;
            obj_finish_move_step((struct FieldObj *)obj->subB);
            obj->subB->linkIndex = ((u8)obj->subB->u.bro.prevLinkIndex);
            obj->state246.bits.bit1 = 1;
        }
        pb = &obj->subB;
        if ((*pb)->jumpFrame != -1)
            break;
        turn = 0;
        if ((s16)(*pb)->action == 0x1C)
            turn = 1;
        {
            u8 *bState = (u8 *)(*pb)->u.bro.slot;
            s32 zero;

            *((u8 *)obj->subA->u.bro.slot) = zero = 0;
            *bState = zero;
            {
                struct FieldObj *b = *pb;
                obj->subA->action = zero;
                b->action = zero;
            }
        }
        {
            struct FieldObj *b = *pb;
            ((struct Bit3Set *)&obj->subA->u.bro.flags.bytes.b358)->bit3 = 0;
            ((struct Bit3Set *)&b->u.bro.flags.bytes.b358)->bit3 = 0;
        }
        {
            struct FieldObj *b = *pb;
            ((struct Bits352 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct Bits352 *)&b->u.bro.touch.bytes.b351)->bit6 = 0;
        }
        ((struct StateLo3 *)&(*pb)->flags.bytes.b214)->lo3 = 3;
        obj_finish_move_step((struct FieldObj *)(*pb));
        ((u8 *)*pb)[2] = ((u8 *)*pb)[0x24] << 5;
        ((struct Bit7 *)&obj->flags20B)->bit7 = 0;
        if (turn)
            pair_turn_and_sample(obj, 0);
        break;
    }
}

/*
 * A and B start state 0x2E (B jumps onto A): the pair keeps B's pixel spot, B jumps 32 pixels plus
 * the height A stands above it, landing on A's spot in MOVE_BY_FRAMES (10 frames, 16 when slow),
 * and both sprites' +0x20 (and the subs' +0x239) take flagsFB bits 3-7.
 */
void pair_start_state_2e(struct Room *obj)
{
    pair_start_begin(obj);
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    {
        struct FieldObj *b = obj->subB;
        obj->subA->action = 0x2E;
        b->action = 0x2E;
    }
    {
        struct FieldObj *b = obj->subB;
        ((struct Bits352 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 1;
        ((struct Bits352 *)&b->u.bro.touch.bytes.b351)->bit6 = 1;
    }
    {
        struct FieldObj *b = obj->subB;
        ((struct Bit3Set *)&obj->subA->u.bro.flags.bytes.b358)->bit3 = 1;
        ((struct Bit3Set *)&b->u.bro.flags.bytes.b358)->bit3 = 1;
    }
    motion_obj_set_move_target((struct FieldObj *)obj->subB, (obj->subA->posZ - obj->subB->posZ) / 0x100 + 32,
                               PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100,
                            obj->subA->posY / 0x100, 0, (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
    {
        struct FieldObj *a;
        struct PairSprite *aSprite;
        struct FieldObj *b;
        struct PairSprite *bSprite;
        u8 value;

        a = obj->subA;
        aSprite = ((struct PairSprite *)a->sprite);
        b = obj->subB;
        bSprite = ((struct PairSprite *)b->sprite);
        value = obj->flagsFB >> 3;
        bSprite->prio20 = value;
        b->animSpeed = value;
        aSprite->prio20 = value;
        a->animSpeed = value;
    }
    ((struct Bit7 *)&obj->flags20B)->bit7 = 1;
    set_slot_value(0x2B, -1);
}

/*
 * A and B start state 0x37 (pair mode 4, B's entry 1): B gets object id 0x103F and jumps 16 pixels
 * (PAIR_JUMP_GRAVITY, halved when PAIR_SLOW_JUMP is set), both sprites' +0x20 (and the subs' +0x239)
 * take flagsFB bits 3-7, B's sprite mode becomes 1 and slot 0x3C is set.
 */
void pair_start_state_37(struct Room *obj)
{
    pair_start_anim(obj);
    ((struct Bits352 *)&obj->subB->flags.bytes.b212)->bit6 = 1;
    {
        struct FieldObj *b = obj->subB;
        obj->subA->action = 0x37;
        b->action = 0x37;
    }
    {
        struct FieldObj *b = obj->subB;
        ((struct Bits352 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 1;
        ((struct Bits352 *)&b->u.bro.touch.bytes.b351)->bit6 = 1;
    }
    {
        struct FieldObj *b = obj->subB;
        ((struct Bit3Set *)&obj->subA->u.bro.flags.bytes.b358)->bit3 = 1;
        ((struct Bit3Set *)&b->u.bro.flags.bytes.b358)->bit3 = 1;
    }
    obj->subB->flags.bits.airborne = 1;
    obj->subB->u.bro.flags.bits.onTileCorners = 0;
    ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)obj->subB, 0x103F);
    motion_obj_set_move_target((struct FieldObj *)obj->subB, 16,
                               PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    {
        struct FieldObj *a;
        struct PairSprite *aSprite;
        struct FieldObj *b;
        struct PairSprite *bSprite;
        u8 value;

        a = obj->subA;
        aSprite = ((struct PairSprite *)a->sprite);
        b = obj->subB;
        bSprite = ((struct PairSprite *)b->sprite);
        value = obj->flagsFB >> 3;
        bSprite->prio20 = value;
        b->animSpeed = value;
        aSprite->prio20 = value;
        a->animSpeed = value;
    }
    ((struct PairSprite *)obj->subB->sprite)->flags12.bits.mode = 1;
    ((struct Bit7 *)&obj->flags20B)->bit7 = 1;
    set_slot_value(0x3C, -1);
}

/*
 * A and B start state 0x3A: both get sprite mode 4, B object id 0x1041 and A 0x1030, both sprites'
 * +0x20 (and the subs' +0x239) take flagsFB bits 3-7, A is set up from slot 0's table, +0x26E is set
 * to 70 and slot 0x56 is set.
 */
void pair_start_state_3a(struct Room *obj)
{
    pair_start_anim(obj);
    {
        struct FieldObj *b = obj->subB;
        obj->subA->action = 0x3A;
        b->action = 0x3A;
    }
    {
        struct FieldObj *b = obj->subB;
        ((struct Bits352 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 1;
        ((struct Bits352 *)&b->u.bro.touch.bytes.b351)->bit6 = 1;
    }
    {
        struct FieldObj *b = obj->subB;
        ((struct Bit3Set *)&obj->subA->u.bro.flags.bytes.b358)->bit3 = 1;
        ((struct Bit3Set *)&b->u.bro.flags.bytes.b358)->bit3 = 1;
    }
    ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)obj->subB, 0x1041);
    ((struct StateLo3 *)&obj->subA->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)obj->subA, 0x1030);
    {
        struct FieldObj *a;
        struct PairSprite *aSprite;
        struct FieldObj *b;
        struct PairSprite *bSprite;
        u8 value;

        a = obj->subA;
        aSprite = ((struct PairSprite *)a->sprite);
        b = obj->subB;
        bSprite = ((struct PairSprite *)b->sprite);
        value = obj->flagsFB >> 3;
        bSprite->prio20 = value;
        b->animSpeed = value;
        aSprite->prio20 = value;
        a->animSpeed = value;
    }
    obj_init_from_table(obj->heapBufs[0], 4, (struct TileObj *)obj->subA, 0);
    obj->timer26E = 70;
    ((struct Bit7 *)&obj->flags20B)->bit7 = 1;
    set_slot_value(0x56, -1);
}

/*
 * One brother (sub) starts state 0x3A on his own, like pair_start_state_3a does for both: sprite
 * mode 4 and object id 0x1030, his sprite's +0x20 (and his +0x239) take flagsFB bits 3-7, A is set
 * up from slot 0's table, +0x355 is set to 70 and sound 0x56 plays (set_slot_value queues it).
 */
void pair_sub_state_3a(struct Room *pair, struct FieldObj *sub)
{
    struct PairSprite *sprite;
    u8 value;

    update_pair_facing((struct FollowObj *)pair, 1, 1);
    sub->action = 0x3A;
    ((struct Bits352 *)&sub->u.bro.touch.bytes.b351)->bit6 = 1;
    sub->spriteOfsY = 0;
    ((struct StateLo3 *)&sub->flags.bytes.b214)->lo3 = 4;
    obj_set_id((struct FieldObj *)sub, 0x1030);
    sprite = ((struct PairSprite *)sub->sprite);
    value = pair->flagsFB >> 3;
    sprite->prio20 = value;
    sub->animSpeed = value;
    obj_init_from_table(pair->heapBufs[0], 4, (struct TileObj *)pair->subA, 0);
    sub->u.bro.counter = 70;
    ((struct Bit7 *)&pair->flags20B)->bit7 = 1;
    set_slot_value(0x56, -1);
}

/* Kind of the pair's first active slot (flag 0x40 of its first byte), from the slot's kind bits 3-5:
 * 0x10 gives 2, 0x18 gives 3, anything else 4. With no active slot, 1 if the pair's action is 4, else 0. */
u32 pair_slot_kind(struct Room *pair)
{
    s32 slot;
    u8 *entry;

    for (slot = 0; slot < 8; slot++)
    {
        entry = pair->heapBufs[slot];
        if (*entry & 0x40)
            return (*entry & 0x38) == 0x10 ? 2 : (*entry & 0x38) == 0x18 ? 3 : 4;
    }
    return pair->state246.bits.mode == 1;
}

extern const u16 gSpriteAnimTable2e3a[];
extern const u16 gStepTable2e3a[];

void pair_state_2e_3a(struct Room *obj)
{
    s32 h;

    if ((s16)obj->subB->action == 0x3A)
    {
        if (--obj->timer26E != 0)
            return;
        {
            u8 *bState = (u8 *)obj->subB->u.bro.slot;

            *((u8 *)obj->subA->u.bro.slot) = 0;
            *bState = 0;
        }
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0;
            b->action = 0;
        }
        {
            struct FieldObj *b = obj->subB;
            struct FieldObj *a = obj->subA;

            a->moveSpeed = obj->move100;
            b->moveSpeed = obj->move100;
            a->walkSpeed = obj->move100;
            b->walkSpeed = obj->move100;
        }
        {
            struct FieldObj *b = obj->subB;
            ((struct Bit3Set *)&obj->subA->u.bro.flags.bytes.b358)->bit3 = 0;
            ((struct Bit3Set *)&b->u.bro.flags.bytes.b358)->bit3 = 0;
        }
        {
            struct FieldObj *b = obj->subB;
            ((struct Bits352 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct Bits352 *)&b->u.bro.touch.bytes.b351)->bit6 = 0;
        }
        ((struct Bit5 *)((u8 *)obj->subA + 0x35B))->bit5 = 0;
        obj->state246.bits.mode = 0;
        ((struct Bit1Bits *)&obj->flags208)->bit0 = 1;
        ((struct Bit7 *)&obj->flags20B)->bit7 = 0;
        ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 3;
        obj_set_id((struct FieldObj *)obj->subB, 0x1002);
        ((struct StateLo3 *)&obj->subA->flags.bytes.b214)->lo3 = 3;
        obj_set_id((struct FieldObj *)obj->subA, 0x1001);
        ((u8 *)obj->subA->u.bro.slot)[0x10] = ((u8 *)obj->subA->u.bro.slot)[0x12];
        ((u8 *)obj->subA->u.bro.slot)[0x12] = 0xFF;
        advance_anim_frame(obj, obj->subA, 0, 0);
        obj_release_oam(obj->heapBufs[0]);
        pair_turn_and_sample(obj, 0);
        return;
    }
    if ((u16)(obj->subB->action - 0x37) <= 2)
    {
        obj_advance_motion((struct FieldObj *)obj->subA);
        switch ((s16)obj->subB->action)
        {
        case 0x37:
            motion_obj_step_motion((struct FieldObj *)obj->subB);
            if (obj->flags20A & 2)
                motion_obj_step_motion((struct FieldObj *)obj->subB);
            if (!(obj->flags209 & 0x40))
            {
                struct FieldObj *b = obj->subB;

                if (b->posZ + b->zOffset < obj->subA->posZ + obj->subA->zOffset)
                    b->zOffset = obj->subA->posZ + obj->subA->zOffset - b->posZ;
            }
            {
                u8 *bSprite = (u8 *)((struct PairSprite *)obj->subB->sprite);

                if (*(s16 *)(bSprite + 0x2A) <= (u32)(obj->flagsFB >> 3))
                {
                    ((struct PairSprite *)obj->subA->sprite)->half6 = gSpriteAnimTable2e3a[bSprite[0x23]];
                    if (((u8 *)((struct PairSprite *)obj->subB->sprite))[0x23] == 4)
                    {
                        obj->slotUse.bits.count--;
                        obj_init_from_table(obj->heapBufs[obj->slotUse.bits.count], 3,
                                            (struct TileObj *)obj->subA, 0);
                        set_slot_value(0x57, -1);
                    }
                }
            }
            if (!(((struct PairSprite *)obj->subB->sprite)->flags12.byte & 8))
                return;
            obj->timer26E = 0x14;
            {
                u8 *bSprite = (u8 *)((struct PairSprite *)obj->subB->sprite);

                obj_load_record((struct Sprite *)bSprite, bSprite[0x21] + 5, 0, NULL, 0);
            }
            {
                struct FieldObj *b = obj->subB;
                obj->subA->action = 0x38;
                b->action = 0x38;
            }
            return;
        case 0x38:
            if ((obj->timer26E -= 1 << ((struct PackedBit1 *)&obj->flags20A)->b1) > 0)
                return;
            obj->timer26E = 0;
            ((struct PairSprite *)obj->subA->sprite)->half6 = 0x100;
            ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 3;
            obj_set_id((struct FieldObj *)obj->subB, 0x1002);
            if (!(obj->flags209 & 0x40))
                contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_SPEED, 0,
                                        obj->subA->posX / 0x100, obj->subA->posY / 0x100,
                                        obj->subA->posZ / 0x100, obj->move100);
            {
                struct FieldObj *b = obj->subB;
                obj->subA->action = 0x39;
                b->action = 0x39;
            }
            ((struct Bits352 *)&obj->subB->flags.bytes.b212)->bit6 = 0;
            if (obj->slotUse.bits.count != 0)
                return;
            obj_set_id((struct FieldObj *)obj->subA, 0x1001);
            ((struct PairSprite *)obj->subA->sprite)->half6 = 0x100;
            return;
        case 0x39:
        {
            struct FieldObj **slot = &obj->subB;

            if ((overlaps_entry_lists(obj, (*slot)) == 0 && (*slot)->zOffset == 0) ||
                obj_flags_2b5_07_set((struct FieldObj *)(*slot)) == 0)
            {
                if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB) == 1)
                {
                    obj->subB->posX &= 0xFFFFFF00;
                    obj->subB->posY &= 0xFFFFFF00;
                }
                obj_finish_move_step((struct FieldObj *)obj->subB);
                {
                    struct FieldObj *b = obj->subB;
                    obj->subA->action = 0;
                    b->action = 0;
                }
                {
                    struct FieldObj *b = obj->subB;
                    ((struct Bit3Set *)&obj->subA->u.bro.flags.bytes.b358)->bit3 = 0;
                    ((struct Bit3Set *)&b->u.bro.flags.bytes.b358)->bit3 = 0;
                }
                {
                    struct FieldObj *b = obj->subB;
                    ((struct Bits352 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
                    ((struct Bits352 *)&b->u.bro.touch.bytes.b351)->bit6 = 0;
                }
                obj->subB->flags.bits.airborne = 0;
                obj->subB->flags.bits.unk20D_6 = 1;
                obj->subB->u.bro.flags.bits.onTileCorners = 0;
                pair_turn_and_sample(obj, 0);
                ((struct Bit7 *)&obj->flags20B)->bit7 = 0;
                if (obj->slotUse.bits.count == 0)
                {
                    {
                        u8 *bState = (u8 *)obj->subB->u.bro.slot;

                        *((u8 *)obj->subA->u.bro.slot) = 0;
                        *bState = 0;
                    }
                    {
                        struct FieldObj *b = obj->subB;
                        struct FieldObj *a = obj->subA;

                        a->savedMoveSpeed = obj->move100;
                        b->savedMoveSpeed = obj->move100;
                        a->moveSpeed = obj->move100;
                        b->moveSpeed = obj->move100;
                        a->walkSpeed = obj->move100;
                        b->walkSpeed = obj->move100;
                    }
                    ((struct Bit5 *)((u8 *)obj->subA + 0x35B))->bit5 = 0;
                    ((u8 *)obj->subA->u.bro.slot)[0x10] = ((u8 *)obj->subA->u.bro.slot)[0x12];
                    ((u8 *)obj->subA->u.bro.slot)[0x12] = 0xFF;
                    advance_anim_frame(obj, obj->subA, 0, 0);
                    ((struct Bit1Bits *)&obj->flags208)->bit0 = 1;
                    obj->state246.bits.mode = 0;
                }
                else if (obj->flags20A & 2)
                    pair_sub_state_3a(obj, obj->subA);
            }
            else
            {
                advance_obj_motion((struct FieldObj *)(*slot), (struct ShapeRef **)((u8 *)obj + 0x28));
                obj_advance_motion((struct FieldObj *)(*slot));
                update_linked_pos((*slot), (void **)((u8 *)obj + 0x28), 0, 0);
            }
            return;
        }
        }
        return;
    }
    switch ((s16)(obj->subB->action - 0x2E))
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
        obj->timer26E--;
        if (obj->step250 >= 0)
        {
            h = gStepTable2e3a[(8 - obj->step250) * 2] << 8;
            obj->subB->zOffset = h - 0x400;
            ((struct PairSprite *)obj->subA->sprite)->half6 = h / 32;
            ((struct PairSprite *)obj->subA->sprite)->half4 = gStepTable2e3a[(8 - obj->step250) * 2 + 1];
        }
        break;
    case 5:
        obj->timer26E--;
        break;
    case 6:
        obj->step250++;
        h = gStepTable2e3a[(8 - obj->step250) * 2] << 8;
        obj->subB->zOffset = h - 0x400;
        ((struct PairSprite *)obj->subA->sprite)->half6 = h / 32;
        ((struct PairSprite *)obj->subA->sprite)->half4 = gStepTable2e3a[(8 - obj->step250) * 2 + 1];
        break;
    }
    pair_call_entry_routine(obj, obj->subA);
    obj_advance_motion((struct FieldObj *)obj->subA);
    {
        struct VtSlot68 *slot = (struct VtSlot68 *)(((u8 *)obj->subA->klass) + 0x68);

        slot->fn((u8 *)obj->subA + slot->off);
    }
    update_linked_pos(obj->subA, (void **)((u8 *)obj + 0x28), 0, 0);
    pair_call_entry_routine(obj, obj->subB);
    obj_advance_motion((struct FieldObj *)obj->subB);
    {
        struct VtSlot68 *slot = (struct VtSlot68 *)(((u8 *)obj->subB->klass) + 0x68);

        slot->fn((u8 *)obj->subB + slot->off);
    }
    update_linked_pos(obj->subB, (void **)((u8 *)obj + 0x28), 0, 0);
    switch ((s16)(obj->subB->action - 0x2E))
    {
    case 0:
        if (obj->subB->speedZ < 0)
        {
            if (((((u32) * (u16 *)((u8 *)obj->subB + 0x24)) << 23) >> 30) & 1 ||
                ((*(u32 *)((u8 *)obj->subB + 0x24) << 15) >> 30) & 1)
            {
                u16 frames;

                {
                    struct FieldObj *b = obj->subB;
                    obj->subA->action = 0x31;
                    b->action = 0x31;
                }
                frames = obj->subB->moveTime;
                obj_finish_move_step((struct FieldObj *)obj->subB);
                contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY,
                                        0, frames);
                ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 2;
            }
            else
            {
                struct FieldObj *b = obj->subB;
                obj->subA->action = 0x2F;
                b->action = 0x2F;
            }
        }
        if ((s16)obj->subB->action == 0x31)
            break;
        if (!(*(u16 *)((u8 *)obj->subB + 0x24) & 0x7878))
            break;
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0x30;
            b->action = 0x30;
        }
        obj_finish_move_step((struct FieldObj *)obj->subB);
        break;
    case 1:
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB))
            break;
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0x32;
            b->action = 0x32;
        }
        obj->step250 = 8;
        ((u8 *)obj->subB)[2] = ((u8 *)obj->subA)[2];
        obj->subB->touch.bits.dir = obj->subA->touch.bits.dir;
        obj->timer272 = 4;
        break;
    case 4:
        if (--obj->timer272 == 0)
            set_slot_value(0x56, -1);
        if (obj->step250 >= 0)
            break;
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0x33;
            b->action = 0x33;
        }
        obj->slotUse.bits.count = 0;
        obj->timer26E = 0x3C;
        break;
    case 5:
        if (obj->timer26E < 0)
        {
            ((struct Bit1Bits *)&obj->flags208)->bit0 = 1;
            obj_set_id((struct FieldObj *)obj->subA, 0x1001);
            obj->subA->spriteKind = 0x1001;
            ((struct Bit7 *)&obj->subA->flags.bytes.b214)->bit7 = 0;
            ((struct Bits352 *)&obj->subA->flags.bytes.b214)->bit6 = 0;
            {
                struct FieldObj *b = obj->subB;
                obj->subA->action = 0x34;
                b->action = 0x34;
            }
            break;
        }
        obj_init_from_table(obj->heapBufs[obj->slotUse.bits.count], 2, (struct TileObj *)obj->subA,
                            obj->timer26E / 4);
        obj->slotUse.bits.count++;
        break;
    case 6:
        if (obj->step250 != 8)
            break;
        motion_obj_set_move_target((struct FieldObj *)obj->subB, 4,
                                   PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                                (obj->flagsFB & PAIR_SLOW_JUMP) ? 16 : 10);
        ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 2;
        {
            struct FieldObj *b = obj->subB;
            obj->subA->action = 0x35;
            b->action = 0x35;
        }
        break;
    case 2:
        if (obj->subB->speedZ >= 0)
            goto settle;
        obj_finish_move_step((struct FieldObj *)obj->subB);
        contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                                (obj->flagsFB & PAIR_SLOW_JUMP) ? 14 : 8);
        ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 2;
    case 7:
        if (obj->subB->speedZ < 0)
        {
            obj->subB->action++;
            obj->subA->action++;
        }
    case 3:
    case 8:
    settle:
        if (!obj->state246.bits.bit1 &&
            obj_compare_depth((struct FieldObj *)obj->subB, (struct FieldObj *)obj->subA))
        {
            obj->subB->posX = obj->subB->prev.posX;
            obj->subB->posY = obj->subB->prev.posY;
            obj->subB->posZ = obj->subB->prev.posZ;
            obj->subB->zOffset = obj->subB->prev.zOffset;
            obj_finish_move_step((struct FieldObj *)obj->subB);
            obj->state246.bits.bit1 = 1;
        }
        if (obj->subB->jumpFrame != -1)
            break;
        {
            u32 turn;

            if ((s16)obj->subB->action == 0x36)
            {
                {
                    u8 *bState = (u8 *)obj->subB->u.bro.slot;

                    *((u8 *)obj->subA->u.bro.slot) = 0;
                    *bState = 0;
                }
                {
                    struct FieldObj *b = obj->subB;
                    struct FieldObj *a = obj->subA;

                    a->moveSpeed = obj->move100;
                    b->moveSpeed = obj->move100;
                    a->walkSpeed = obj->move100;
                    b->walkSpeed = obj->move100;
                }
                ((struct Bit5 *)((u8 *)obj->subA + 0x35B))->bit5 = 0;
                ((u8 *)obj->subA->u.bro.slot)[0x10] = ((u8 *)obj->subA->u.bro.slot)[0x12];
                ((u8 *)obj->subA->u.bro.slot)[0x12] = 0xFF;
                advance_anim_frame(obj, obj->subA, 0, 0);
                obj->slotUse.bits.count = 0;
                obj->state246.bits.mode = 0;
                turn = 1;
            }
            else
                turn = 0;
            {
                struct FieldObj *b = obj->subB;
                obj->subA->action = 0;
                b->action = 0;
            }
            {
                struct FieldObj *b = obj->subB;
                ((struct Bit3Set *)&obj->subA->u.bro.flags.bytes.b358)->bit3 = 0;
                ((struct Bit3Set *)&b->u.bro.flags.bytes.b358)->bit3 = 0;
            }
            {
                struct FieldObj *b = obj->subB;
                ((struct Bits352 *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 0;
                ((struct Bits352 *)&b->u.bro.touch.bytes.b351)->bit6 = 0;
            }
            ((struct StateLo3 *)&obj->subB->flags.bytes.b214)->lo3 = 3;
            obj_finish_move_step((struct FieldObj *)obj->subB);
            ((u8 *)obj->subB)[2] = ((u8 *)obj->subB)[0x24] << 5;
            ((struct Bit7 *)&obj->flags20B)->bit7 = 0;
            if (turn)
                pair_turn_and_sample(obj, 0);
        }
        if (obj->flags20A & 2)
            pair_sub_state_3a(obj, obj->subA);
        break;
    }
}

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

/* The entry that the slot byte of a sub object selects. */
static inline struct FieldObj *pair_slot_entry(struct Room *obj, struct FieldObj *sub)
{
    return obj->entries[(sub->u.bro.contact.byte << 25) >> 25];
}

/*
 * A and B start state 0x1D: B jumps over to A's spot in MOVE_BY_FRAMES (8 frames, 14 when slow).
 * The jump is 0x24 pixels plus the height A stands above B, capped at 0x24 unless A is higher
 * on a layer both share.
 */
void pair_start_state_1d(struct Room *obj)
{
    s32 maxHeight;
    s32 jumpHeight;

    update_pair_facing((struct FollowObj *)obj, 1, 1);
    pair_shift_advance(obj, 1);
    obj->state246.bits.bit1 = 0;
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    {
        u8 *framesB = (u8 *)obj->subB->u.bro.slot;
        *((u8 *)obj->subA->u.bro.slot) = 4;
        *framesB = 4;
    }
    {
        struct FieldObj *subB = obj->subB;
        obj->subA->action = 0x1D;
        subB->action = 0x1D;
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
    obj->field258 = 0;
    obj->state246.bits.hi3 = obj->subA->touch.bits.dir;

    maxHeight = 0x24;
    if (obj->subA->posZ + obj->subA->zOffset > obj->subB->posZ + obj->subB->zOffset)
    {
        /* type26 bits 4-5: the layers the object stands on */
        u8 layersA = obj->subA->touch.bytes.b26;
        u8 layersB = obj->subB->touch.bytes.b26;
        if ((((u32)(layersA & layersB)) << 26) >> 30)
            maxHeight = obj->subA->posZ - obj->subB->posZ + 0x24;
    }
    jumpHeight =
        ((obj->subA->posZ + obj->subA->zOffset) - (obj->subB->posZ + obj->subB->zOffset)) / 0x100 + 0x24;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    motion_obj_set_move_target((struct FieldObj *)obj->subB, jumpHeight,
                               PAIR_JUMP_GRAVITY >> (((u32)obj->flagsFB << 29) >> 31), obj->move100);
    contacts_obj_start_move((struct MoveObj *)obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100,
                            obj->subA->posY / 0x100, 0, (obj->flagsFB & PAIR_SLOW_JUMP) ? 0xE : 8);
    ((struct Bit7Bits *)&obj->flags20B)->bit7 = 1;
    set_slot_value(0x2B, -1);
}

/*
 * A in state 0x23 or 0x29 and within 8 pixels of the height of its slot entry: A and B start
 * state 0x27, A moves onto the entry (keeping its own height), A's sprite takes the entry's base
 * layer (bits 2-3) and B's sprite the layer the entry is drawn on now (bits 0-1).
 */
void pair_start_state_27(struct Room *obj)
{
    struct FieldObj *entry;
    s32 heightA;
    s32 entryHeight;
    s32 reach;

    if ((s16)obj->subA->action != 0x23 && (s16)obj->subA->action != 0x29)
        return;
    heightA = (obj->subA->posZ + obj->subA->zOffset) / 0x100;
    entry = pair_slot_entry(obj, obj->subA);
    entryHeight = entry->posZ + entry->zOffset;
    if (entryHeight < 0)
        entryHeight += 0xFF;
    entryHeight >>= 8;
    reach = heightA + 8;
    if (reach < entryHeight)
        return; /* the entry is more than 8 pixels above A */
    if (reach - 0x10 > entryHeight)
        return; /* A is more than 8 pixels above the entry */
    {
        struct FieldObj *subB = obj->subB;
        obj->subA->action = 0x27;
        subB->action = 0x27;
    }
    {
        struct FieldObj *subB = obj->subB;
        ((struct Bit6Bits *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 1;
        ((struct Bit6Bits *)&subB->u.bro.touch.bytes.b351)->bit6 = 1;
    }
    /* A moves to the entry's x/y, keeping its own height */
    entry = pair_slot_entry(obj, obj->subA);
    contacts_obj_start_move((struct MoveObj *)obj->subA, MOVE_BY_SPEED, 0, entry->posX / 0x100,
                            entry->posY / 0x100, (obj->subA->posZ + obj->subA->zOffset) / 0x100, 0);
    ((struct Half20A *)&obj->flags20A)->b78 = 1;
    ((struct Bit0Bits *)(union PairSubFlags20DByte *)&obj->subA->flags.bytes.b20D)->bit0 = 1;
    obj->subA->flags.bits.autoPriority = 0;
    /* A takes the entry's base layer, B the layer the entry is drawn on */
    {
        struct PairSprite *sprite = (struct PairSprite *)obj->subA->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23 =
            ((struct SprLayerP *)&((struct PairSprite *)pair_slot_entry(obj, obj->subA)->sprite)->flags1F)
                ->b23;
    }
    obj->subB->flags.bits.autoPriority = 0;
    {
        struct PairSprite *sprite = (struct PairSprite *)obj->subB->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23 =
            ((struct SprLayerP *)&((struct PairSprite *)pair_slot_entry(obj, obj->subA)->sprite)->flags1F)
                ->lo2;
    }
    sound_stop_song(0x5D);
    set_slot_value(0x8E, -1);
}

/*
 * A in state 0x21-0x24 or 0x2C: A and B start state 0x2A and A moves onto its slot entry. The
 * pair remembers the slot and a height 0x60 pixels above the entry; A's and B's sprites take the
 * entry's layer, and the entry is drawn one layer below.
 */
void pair_start_state_2a(struct Room *obj)
{
    struct FieldObj *entry;
    s32 slot;
    u16 state;

    state = obj->subA->action;
    if ((u16)(state - 0x21) > 3 && state != 0x2C)
        return;
    slot = obj->subA->u.bro.contact.bits.index;
    entry = obj->entries[slot];
    obj->field25C = slot;
    obj->field254 = entry->posZ + entry->zOffset + 0x6000;
    {
        struct FieldObj *subB = obj->subB;
        obj->subA->action = 0x2A;
        subB->action = 0x2A;
    }
    {
        struct FieldObj *subB = obj->subB;
        ((struct Bit6Bits *)&obj->subA->u.bro.touch.bytes.b351)->bit6 = 1;
        ((struct Bit6Bits *)&subB->u.bro.touch.bytes.b351)->bit6 = 1;
    }
    /* A moves to the entry's x/y, keeping its own height */
    contacts_obj_start_move((struct MoveObj *)obj->subA, 1, 0, entry->posX / 0x100, entry->posY / 0x100,
                            (obj->subA->posZ + obj->subA->zOffset) / 0x100, 0);
    ((struct Half20A *)&obj->flags20A)->b78 = 1;
    obj->field252 = 2;
    ((struct Bit0Bits *)(union PairSubFlags20DByte *)&obj->subA->flags.bytes.b20D)->bit0 = 1;
    obj->subA->flags.bits.autoPriority = 0;
    /* A and B are drawn on the entry's layer */
    {
        struct PairSprite *sprite = (struct PairSprite *)obj->subA->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23 =
            ((struct SprLayerP *)&((struct PairSprite *)entry->sprite)->flags1F)->b23;
    }
    obj->subB->flags.bits.autoPriority = 0;
    {
        struct PairSprite *sprite = (struct PairSprite *)obj->subB->sprite;
        ((struct SprLayerBits *)&sprite->flags1F)->lo2 = ((struct SprLayerBits *)&sprite->flags1F)->b23 =
            ((struct SprLayerP *)&((struct PairSprite *)entry->sprite)->flags1F)->b23;
    }
    /* and the entry one layer below */
    ((struct SprLayerBits *)&((struct PairSprite *)entry->sprite)->flags1F)->lo2 =
        ((struct SprLayerP *)&((struct PairSprite *)entry->sprite)->flags1F)->b23 - 1;
    entry->flags.bits.autoPriority = 0;
    obj->subA->flags.bits.unk20D_6 = 0;
    {
        struct FieldObj *subB = obj->subB;
        ((struct StateLo3 *)&obj->subA->flags.bytes.b214)->lo3 = 2;
        ((struct StateLo3 *)&subB->flags.bytes.b214)->lo3 = 2;
    }
}
