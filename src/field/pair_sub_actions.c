/* Pair state checks and helpers, sub-action start and stop, the pair's animation update and the
 * step of both members. */

#include "global.h"
#include "struct/room.h"
#include "struct/pair_sprite.h"
#include "struct/bits2_a9.h"
#include "struct/bits20_a.h"
#include "structs.h"
#include "field/map_loader.h"
#include "field/obj_entry_update.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "field/obj_settle_on_tiles.h"
#include "field/pair_steps.h"
#include "field/pair_sub_actions.h"
#include "field/pair_units.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "scene/pair_frame.h"
#include "text/text_window.h"
#include "field/obj_child_forward.h"
#include "field/obj_collision.h"
#include "scene/scene_modes.h"
#include "system/agb_main.h"
#include "globals.h"
#include "struct/pair_frames.h"
#include "struct/pair_vtbl.h"
#include "struct/field_obj.h"

struct Bits208
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct TileSrc
{
    u8 filler0[8];
    u8 *base;
};

struct TileCtxX
{
    u8 filler0[0x10];
    struct TileSrc *src;
};

struct TileCtx
{
    u8 filler0[0x1C];
    struct TileCtxX *x;
};

struct Flags2A9
{
    u8 lo2 : 2;
    u8 st : 3;
    u8 rest : 3;
};

/* Room.flags2A8 as bits at their own offset: the entry index of the unit's source and whether to
 * use that entry's f344.ptr instead */
struct PairFlagBits2A8
{
    u8 filler0[0x2A8];
    u8 srcIdx : 5;
    u8 srcLinked : 1;
    u8 hi : 2;
};

struct CtlBits12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct Flags291
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 mid : 3;
    u8 rest : 2;
};

extern const u8 gEntryValueRemap[];

/* Sets both sub-objects of the pair (subA and subB) to state 0xB2. */
void set_sub_pair_state_b2(struct Room *obj)
{
    struct FieldObj *b = obj->subB;
    struct FieldObj *a = obj->subA;
    a->action = 0xB2;
    b->action = 0xB2;
}

/* 1 when subA's kind byte (union f344) is 0x1C or 0x15, otherwise 0. Script condition 8 tests it. */
u32 test_sub_a_kind_1c_15(struct Room *pair)
{
    u32 hit = 0;
    s8 kind = pair->subA->u.bro.pose;
    if (kind == 0x1C || kind == 0x15)
    {
        hit = 1;
    }
    return hit;
}

/* Returns 1 while the sub-pair's subA is in state 0x2A or 0x2B (busy). Otherwise clears bits 7 and 8
 * (mask ~0x180) of the pair's halfword at +0x20A and returns 0. */
u32 wait_sub_a_state_2a_2b(struct Room *obj)
{
    u16 *flags;
    s32 mask = ~0x180;
    if ((u16)(obj->subA->action - 0x2A) <= 1)
        return 1;
    flags = (u16 *)((u8 *)obj + 0x20A);
    *flags = mask & *flags;
    return 0;
}

/* Returns 1 while sub A is in state 0x27 or 0x28 (the pair is busy). Once it has left, clears bits 7 and 8
 * of the pair's flags20A-flags20B halfword and returns 0. */
u32 wait_sub_a_state_27_28(struct Room *pair)
{
    u16 *flags;
    s32 mask = ~0x180;
    if ((u16)(pair->subA->action - 0x27) <= 1)
        return 1;
    flags = (u16 *)&pair->flags20A;
    *flags = mask & *flags;
    return 0;
}

/* 1 while the pair is mid-jump: subA's state is in 0x10-0x18 (B jumps onto A) or
 * 0x1D-0x21 (B jumps over to A's spot), otherwise 0. */
u32 is_pair_mid_jump(struct Room *pair)
{
    u16 state = pair->subA->action;
    if ((u16)(state - 0x10) <= 8)
    {
        return 1;
    }
    if ((u16)(state - 0x1D) > 4)
    {
        return 0;
    }
    return 1;
}

/* Returns 1 when either sub of the pair has a state above 12, 0 when both are at 12 or below. */
u32 is_either_sub_above_12(struct Room *pair)
{
    if ((s16)pair->subA->action > 12)
    {
        return 1;
    }
    if ((s16)pair->subB->action > 12)
    {
        return 1;
    }
    return 0;
}

/* Script command 172: runs pair_kind8_step for the pair's phase with snapStuck set. */
void call_faf8_pair(struct Room *pair, u32 phase)
{
    pair_kind8_step(pair, phase, 1);
}

/* Returns the story stage (0-3) from the game flags: 3 if flag 0x205 is set, 2 if flag 0x204 is set,
   otherwise 1 if flag 0x203 is set and 0 if not. */
u32 test_flag_stage(void *obj)
{
    u32 stage;
    if (test_flag(gSaveData + 0x38C, NULL, 0x205) == 0)
    {
        if (test_flag(gSaveData + 0x38C, NULL, 0x204) == 0)
        {
            stage = test_flag(gSaveData + 0x38C, NULL, 0x203) != 0;
        }
        else
        {
            stage = 2;
        }
    }
    else
    {
        stage = 3;
    }
    return stage;
}

/* Advances both sub-parts' motion. When neither is still moving, it picks the new leader and
   samples the follower's trail. */
void refresh_sub_pair_lists(struct Room *obj)
{
    advance_obj_motion((struct FieldObj *)obj->subA, (struct ShapeRef **)obj->entries);
    advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)obj->entries);
    if (obj_flags_2b5_07_set((struct FieldObj *)obj->subA) == 0)
    {
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB) == 0)
        {
            select_sub_pair(obj);
            pair_turn_and_sample(obj, 0);
        }
    }
}

/* Sets bit 3 of the pair object's flags208 to value (0 or 1). */
void set_flags_208_bit3(struct Room *obj, u32 value)
{
    ((struct Bits208 *)&obj->flags208)->bit3 = value;
}

/* Stops the songs of the paired sound slots: 0x157/0x87 (the song pair chosen by broIndex) and 0xDB/0xDA.
 * 0xDA is stopped twice, as in the original. */
void reset_pair_slots(struct Room *obj)
{
    sound_stop_song(0x157);
    sound_stop_song(0x87);
    sound_stop_song(0xDB);
    sound_stop_song(0xDA);
    sound_stop_song(0xDA);
}

/* Moves the pair's subA on from its current state: states 5-9 start that state's routine,
 * states 10-12 enter the unlink stage. */
void advance_sub_a_state(struct Room *obj)
{
    struct FieldObj *sub = obj->subA;
    u16 state = sub->action;
    if ((u16)(state - 5) <= 4)
    {
        obj_start_state(sub);
    }
    else if ((u16)(state - 0xA) <= 2)
    {
        obj_enter_stage3_unlink((struct FieldObj *)sub);
    }
}

/* Reads one of the pair's two counters for entry idx. Bit 7 of mode352 picks the counter (cnt10 or cnt11,
 * the bytes at frames + 0x10), and the value is run through gEntryValueRemap when that bit is set, when
 * flags208 bit 4 is clear, or when the frame count is 0xA. */
u32 entry_table_value(struct Room *obj, u32 idx)
{
    struct FieldObj *entry = obj->entries[idx];
    struct PairFrames *frames = (struct PairFrames *)((u8 *)entry->u.bro.slot);
    u32 mode = entry->u.bro.touch.bytes.b352;
    u32 index = (mode >> 7) ^ 1;
    u8 *counters = (u8 *)frames + 0x10;
    u8 value = counters[index];
    u32 flag = 0x80;
    flag &= mode;
    if (flag != 0 || (obj->flags208 & 0x10) == 0 || frames->count == 0xA)
        value = gEntryValueRemap[value];
    return value;
}

/* Updates the pair's sub-objects selected by subMask (bit 0: subA, bit 1: subB): shifts each one's
 * state slots, then advances its animation frame. subB's part index is bit 4 of obj->flags208. */
void shift_and_advance_pair_subs(struct Room *obj, u32 subMask)
{
    if ((subMask & 1) != 0)
    {
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((subMask & 2) != 0)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

/* Steps the frame animation of the pair's units picked by unitMask: bit 0 for subA, bit 1 for subB.
 * Each unit's frame counter (cnt10 / cnt11) is reset, then its animation is advanced. */
void advance_pair_frames(struct Room *obj, u32 unitMask)
{
    if ((unitMask & 1) != 0)
    {
        ((struct PairFrames *)((u8 *)obj->subA->u.bro.slot))->cnt10 = 0;
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((unitMask & 2) != 0)
    {
        ((struct PairFrames *)((u8 *)obj->subB->u.bro.slot))->cnt11 = 0;
        advance_anim_frame(obj, obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

/* Queues the DMA of the current animation frame's tiles into OBJ VRAM. The frame's first tile comes
 * from gRomTileOfsA and its tile count from gRomTileOfsB; the tiles go to the sub's bank at
 * 0x06010DC0 + group54 * 0x400. */
void dma_tile_frame(struct TileCtx *ctx, struct FieldObj *sub)
{
    struct TileSrc *tileSrc = ctx->x->src;
    const u8 *firstTileOfs = gRomTileOfsA;
    u32 frame = ((struct PairFrames *)((u8 *)sub->u.bro.slot))->frame;
    u8 *src = tileSrc->base + (firstTileOfs[frame] << 5);
    u32 dst = 0x06010DC0 + (sub->index << 10);
    dma_copy_or_queue(src, (void *)dst, gRomTileOfsB[frame] << 5, 0x20, 0);
}

/* Marks the link slot for entry idx as used in the low nibble of obj->linkFA. The first time a slot
 * is marked, its layer-3 entries are loaded and slot 0x53 is set. Slots that are already marked, and
 * entries with no link slot, do nothing. */
void mark_link_entry(struct Room *obj, struct FieldObj *idx)
{
    struct LinkBits
    {
        u8 low : 4;
        u8 high : 4;
    } __attribute__((packed));

    s32 linkIdx = obj_link_index(idx);
    if (linkIdx >= 0)
    {
        struct LinkBits *linkMask = (struct LinkBits *)&obj->linkFA.byte;
        u32 used = linkMask->low;
        u32 bit = 1 << linkIdx;
        if ((used & bit) == 0)
        {
            u32 value;
            layer3_entries_by_attr(obj->map304, linkIdx);
            value = linkMask->low;
            value |= bit;
            linkMask->low = value;
            set_slot_value(0x53, -1);
        }
    }
}

/* For a sub of the pair with flags35B bit 4 set: scans its contacts from the pair's own box (at
 * +0x30, the height field10B - 2) and, when a ledge is found, sets bit 0 of its frame flags
 * (lo16), unless its frame count is 7. */
void scan_ledge_contact(struct Room *pair, struct FieldObj *sub)
{
    if ((sub->u.bro.flags.bytes.b35B & 0x10) != 0)
    {
        obj_scan_contacts((struct TileObj *)sub, (struct TileObj **)((u8 *)pair + 0x30),
                          pair->entryCount - 2);
        if (obj_probe_ledge((struct FieldObj *)sub) != 0)
        {
            struct PairFrames *frames = (struct PairFrames *)((u8 *)sub->u.bro.slot);
            if (frames->count != 7)
            {
                frames->lo16 |= 1;
            }
        }
    }
}

/* Sets the pair's mode with flag 1 (copy the sub-unit stats when they overlap). */
void call_9a20_pair(struct Room *obj, u32 mode)
{
    pair_set_mode(obj, mode, 1);
}

/* Starts (flag set) or stops the pair's sub action. Both subs are marked; when started, the unit picked
   by the pair's flags is set up for the action its mode bits name (move, hold or stop) and, if flag
   0x40 is set, the pair's sprites move to subB's spot, offset by the screen centre (0x78). Stopping
   clears the sprite state; either way byte12A gets 10. */
void set_sub_pair_action(struct Room *obj, u32 unused, u32 flag)
{
    struct Flags291 *bits;
    struct FieldObj *a;
    struct FieldObj *b;
    struct FieldObj *unit;
    struct FieldObj *src;
    struct FieldObj *e;
    struct PairSprite *sprite;
    struct PairCtl *ctl;
    u8 active;
    u32 flags;
    u32 kind;
    u32 phase;
    s32 srcX;
    s32 srcY;
    s32 refY;
    s32 xfix;
    s32 yfix;
    s32 offX;
    s32 offY;
    u8 *ofs;

    active = flag;
    bits = (struct Flags291 *)&obj->flags291;
    bits->b0 = 1;
    obj->half292 = 0;
    obj->gfxState = 0xFE;
    bits->mid = 2;
    bits->b2 = active;
    a = obj->subA;
    b = obj->subB;
    ((struct HalfBit6 *)&b->u.bro.touch.bytes.b351)->bit6 = 1;
    ((struct HalfBit6 *)&a->u.bro.touch.bytes.b351)->bit6 = 1;
    set_slot_fields(0, 0, 0x10);
    if (active != 0)
    {
        set_flag_2_2(*obj->effect31C);
        flags = obj->flags2A9;
        if ((flags & 0x1C) != 0)
        {
            unit = obj->entries[(flags << 26) >> 31];
            src = obj->entries[((struct PairFlagBits2A8 *)obj)->srcIdx];
            if ((obj->flags2A8 & 0x20) != 0)
            {
                src = (*(struct FieldObj **)&src->u.bro.pose);
            }
            srcX = ((struct PairSprite *)src->sprite)->posX;
            srcY = ((struct PairSprite *)src->sprite)->posY;
            switch ((flags << 27) >> 29)
            {
            case 1:
            case 5:
                motion_obj_set_move_target((struct FieldObj *)unit, 0x10, -1, -1);
                attach_sprite_mode((struct FieldObj *)unit, 0, 0);
                ctl = (struct PairCtl *)((struct PairSprite *)unit->u.bro.attached);
                ((struct CtlBits12 *)&ctl->byte12)->mode = 2;
                if (unit->spriteKind == 0x1001 || unit->spriteKind == 0x1028 || unit->spriteKind == 0x1002)
                {
                    sprite = ((struct PairSprite *)unit->sprite);
                    kind = sprite->byte21;
                    phase = kind % 5;
                    obj_load_record((struct Sprite *)sprite, (u8)phase + 5, 0, NULL, 0);
                }
                goto offs;
            case 2:
                attach_sprite_mode((struct FieldObj *)unit, 0, 1);
            offs:
                ((struct PairSprite *)unit->u.bro.attached)->posX = srcX + 1;
                ((struct PairSprite *)unit->u.bro.attached)->posY = srcY - src->spriteHeight + 2;
                break;
            case 4:
                attach_sprite_mode((struct FieldObj *)unit, 1, 0);
                break;
            case 3:
                obj_stop_motion((struct FieldObj *)unit);
                motion_obj_set_move_target((struct FieldObj *)unit, 0x10, -1, -1);
                attach_sprite_mode((struct FieldObj *)unit, 1, 0);
                break;
            }
        }
        if ((obj->flags2A9 & 0x40) != 0)
        {
            if (obj->subB->linkIndex != -1)
            {
                e = obj->entries[obj->subB->linkIndex];
                refY = e->posZ + e->zOffset;
            }
            else
            {
                refY = obj->subB->posZ;
            }
            xfix = obj->subB->posX;
            if (xfix < 0)
            {
                xfix += 0xFF;
            }
            offX = (xfix >> 8) - 0x78;
            yfix = obj->subB->posY - refY;
            if (yfix < 0)
            {
                yfix += 0xFF;
            }
            offY = yfix >> 8;
            if (obj->subB->jumpFrame != -1)
            {
                ofs = &obj->byte28D;
            }
            else
            {
                ofs = &obj->byte28F;
            }
            sprites_obj_set_move_target(obj, 1, 0, offX, offY - *ofs, 0xC00);
        }
    }
    else
    {
        ((struct Flags2A9 *)&obj->flags2A9)->st = 0;
    }
    obj->phase12A = 0xA;
}

/* Runs one frame of a pair's move: while the pair is in its move state (flags2a9 bit 6) it steps
   the move; a move that ends (byte290 == -2) follows the source's state (2-4 wait, 1, 3, 5 chase the
   source's sprite) and then, when it is done (byte290 == -1), starts the next unit or releases it
   by the source's frame count. Otherwise it updates the pair's graphics and counts down. */
void update_obj_pair_anim(struct Room *obj)
{
    struct PairFlagBits2A9
    {
        u8 filler0[0x2A9];
        u8 lo2 : 2;
        u8 st : 3;
        u8 bit5 : 1;
        u8 bit6 : 1;
        u8 bit7 : 1;
    };
    struct Flags291 *bits;
    struct FieldObj *unit;
    struct FieldObj *src;
    struct FieldObj *a;
    struct FieldObj *b;
    s32 srcX;
    s32 srcY;
    u8 f;

    bits = (struct Flags291 *)&obj->flags291;
    if (bits->b0 == 0)
        return;
    if ((obj->flags2A9 & 0x40) != 0)
    {
        sprites_obj_step_move(obj);
        ((struct Bits2A9 *)&obj->flags2A9)->bit6 = obj_has_pending_bits(obj);
    }
    unit = obj->entries[((struct PairFlagBits2A9 *)obj)->bit5];
    if ((s8)obj->gfxState == -2)
    {
        src = obj->entries[((struct PairFlagBits2A8 *)obj)->srcIdx];
        if ((obj->flags2A8 & 0x20) != 0)
        {
            src = (*(struct FieldObj **)&src->u.bro.pose);
        }
        srcX = ((struct PairSprite *)src->sprite)->posX;
        srcY = ((struct PairSprite *)src->sprite)->posY;
        switch (((struct PairFlagBits2A9 *)obj)->st)
        {
        case 1:
        case 5:
            if (unit->speedZ < 0)
            {
                obj_reset_move_state((struct FieldObj *)unit);
            }
            if ((((struct PairSprite *)unit->u.bro.attached)->flags12.byte & 0x20) != 0)
            {
                obj->half292 = 0;
                obj->gfxState = 0xFF;
            }
            else
            {
                ((struct PairSprite *)unit->u.bro.attached)->posX = srcX + 1;
                ((struct PairSprite *)unit->u.bro.attached)->posY =
                    srcY -
                    ((struct FieldObj *)obj->entries[((struct PairFlagBits2A8 *)obj)->srcIdx])->spriteHeight +
                    2;
            }
            break;
        case 2:
            if ((s16)++obj->half292 == 30)
            {
                obj->half292 = 0;
                obj->gfxState = 0xFF;
            }
            else
            {
                ((struct PairSprite *)unit->u.bro.attached)->posX = srcX + 1;
                ((struct PairSprite *)unit->u.bro.attached)->posY =
                    srcY -
                    ((struct FieldObj *)obj->entries[((struct PairFlagBits2A8 *)obj)->srcIdx])->spriteHeight +
                    2;
            }
            break;
        case 4:
            if ((s16)++obj->half292 == 15)
            {
                obj->half292 = 0;
                obj->gfxState = 0xFF;
            }
            break;
        case 3:
            if (unit->speedZ < 0)
            {
                obj_reset_move_state((struct FieldObj *)unit);
                obj->half292 = 0;
                obj->gfxState = 0xFF;
            }
            break;
        default:
            obj->gfxState |= 0xFF;
            break;
        }
        if ((s8)obj->gfxState == -1)
        {
            if ((obj->subA->u.bro.flags.bytes.b358 & 8) != 0)
            {
                obj_finish_move_step((struct FieldObj *)obj->subA);
                obj_stop_motion((struct FieldObj *)obj->subA);
                obj_finish_move_step((struct FieldObj *)obj->subB);
                obj_stop_motion((struct FieldObj *)obj->subB);
            }
            switch (((struct PairFrames *)((u8 *)obj->subA->u.bro.slot))->count)
            {
            case 5:
                if ((obj->subA->u.bro.flags.bytes.b358 & 8) != 0)
                {
                    release_unit(obj, obj->subA);
                }
                else
                {
                    init_sub_unit_table(obj, obj->subA);
                }
                break;
            case 6:
                if ((obj->subA->u.bro.flags.bytes.b358 & 8) != 0)
                {
                    release_unit(obj, obj->entries[1]);
                    break;
                }
                f = obj->flags208 & 0x10;
                if (f != 0 || unit->index == 1)
                {
                    setup_sub_unit(obj, obj->entries[1]);
                }
                else
                {
                    obj->gfxState = 0;
                }
                break;
            case 9:
                f = obj->flags208 & 0x10;
                if (f != 0)
                {
                    setup_unit_move(obj, obj->entries[1]);
                }
                else
                {
                    obj->gfxState = 0;
                }
                break;
            case 10:
                setup_pair_move_58(obj);
                break;
            case 11:
                if ((s16)obj->subB->action > 100)
                {
                    set_unit_table_flags(obj, obj->entries[0]);
                }
                else if ((obj->subA->u.bro.flags.bytes.b358 & 8) != 0)
                {
                    release_unit(obj, obj->entries[0]);
                }
                else
                {
                    f = obj->flags208 & 0x10;
                    if (f != 0 || unit->index == 0)
                    {
                        set_unit_table_flags(obj, obj->entries[0]);
                    }
                    else
                    {
                        obj->gfxState = 0;
                    }
                }
                break;
            case 12:
            case 13:
            case 14:
            case 15:
            case 16:
            case 17:
                obj->gfxState = 0;
                ((struct Bit0Only *)&obj->state246.byte)->b0 = 1;
                break;
            default:
                obj->gfxState = 0;
                break;
            }
        }
    }
    else if ((s8)obj->gfxState != -1 && (obj->flags2A9 & 0x40) == 0)
    {
        update_obj_gfx_state(obj);
        if (bits->b0)
        {
            obj->half292++;
        }
        else
        {
            unlink_d54((struct Sprite *)((struct PairSprite *)unit->u.bro.attached));
            obj->phase12A = 0;
            a = obj->subA;
            b = obj->subB;
            ((struct Bits352 *)&b->u.bro.touch.bytes.b351)->bit6 = 0;
            ((struct Bits352 *)&a->u.bro.touch.bytes.b351)->bit6 = 0;
        }
    }
}

static inline u32 is_member_step_state(s32 s)
{
    switch (s)
    {
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 0xF:
    case 0x3A:
    case 0x3E:
    case 0x3F:
    case 0x46:
    case 0x47:
    case 0x48:
    case 0x6B:
        return 1;
    default:
        return 0;
    }
}

/*
 * Steps both members of the pair for one frame. While bit 3 of subA's ringFlags358 is set the pair
 * moves together (update_sub_pair_d6ec). Otherwise each member in one of the "member step" states is
 * stepped by step_pair_member; any other member gets sprite flag bit 4 set and just applies its own
 * speed and motion (child_forward_obj_step_motion).
 */
void step_sub_pair(struct Room *pair)
{
    if ((pair->subA->u.bro.flags.bytes.b358 & 8) != 0)
    {
        update_sub_pair_d6ec(pair);
    }
    else
    {
        if (is_member_step_state((s16)pair->subA->action))
        {
            step_pair_member(pair, pair->subA);
        }
        else
        {
            ((struct PairSprite *)pair->subA->sprite)->flags12.bits.bit4 = 1;
            child_forward_obj_step_motion(pair->subA, (struct CtObj **)pair->entries);
        }
        if (is_member_step_state((s16)pair->subB->action))
        {
            step_pair_member(pair, pair->subB);
        }
        else
        {
            ((struct PairSprite *)pair->subB->sprite)->flags12.bits.bit4 = 1;
            child_forward_obj_step_motion(pair->subB, (struct CtObj **)pair->entries);
        }
    }
}

struct RecPair
{
    u16 frame;
    u16 rec;
};

extern const struct RecPair gRecPairs[];
extern const u8 gKindTable14a8[];
extern const u16 gIdTable14b4[];

void step_pair_member(struct Room *obj, struct FieldObj *sub)
{
    u32 i;
    const struct RecPair *pair;
    u8 step;
    u8 last;
    u8 recA;
    u8 recB;
    u8 dir;
    u32 entry;
    u16 id;

    switch ((s16)sub->action)
    {
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
        break;
    case 10:
        if (sub->u.bro.counter <= 0x3B)
        {
            sub->u.bro.counter++;
            for (pair = gRecPairs, i = 0; i < 4; i++, pair++)
            {
                if (pair->frame == sub->u.bro.counter)
                    obj_load_record((struct Sprite *)((struct PairSprite *)sub->u.bro.attached), pair->rec, 0,
                                    NULL, 0);
            }
        }
        if (*obj->keys & ((struct PairFrames *)((u8 *)sub->u.bro.slot))->keys)
            break;
        if (sub->u.bro.counter <= 0x3B)
        {
            obj_enter_stage3_unlink((struct FieldObj *)sub);
            ((struct Bits352 *)&sub->u.bro.partner->u.bro.touch.bytes.b351)->bit6 = 0;
            break;
        }
        sub->action = 0xB;
        ((struct PairVtbl *)((u8 *)sub->klass))
            ->step38.fn((u8 *)sub + ((struct PairVtbl *)((u8 *)sub->klass))->step38.offset, 1);
        ((struct PairSprite *)sub->sprite)->flags12.bits.mode = 1;
        break;
    case 11:
        if (!(((struct PairSprite *)sub->sprite)->flags12.byte & 8))
            break;
        if (find_obj_contact((struct TileObj *)sub, 1, (struct TileObj **)obj->entries, obj->entryCount) ||
            probe_obj_cells((struct TileObj *)sub, 1))
            sub->u.bro.counter = 5;
        else
            sub->u.bro.counter = 0x28;
        ((struct StateLo3 *)&sub->flags.bytes.b214)->lo3 = 0;
        sub->action = 0xC;
        obj_load_record((struct Sprite *)((struct PairSprite *)sub->u.bro.attached), 5, 0, NULL, 0);
        ((struct PairSprite *)sub->u.bro.attached)->flags12.bits.mode = 1;
        break;
    case 12:
        if (((struct PairSprite *)sub->u.bro.attached)->byte21 == 5 &&
            (((struct PairSprite *)sub->u.bro.attached)->flags12.byte & 8))
            obj_load_record((struct Sprite *)((struct PairSprite *)sub->u.bro.attached), 6, 0, NULL, 0);
        if (sub->u.bro.counter != 0 && --sub->u.bro.counter == 0)
        {
            obj_enter_stage3_unlink((struct FieldObj *)sub);
            ((struct Bits352 *)&sub->u.bro.partner->u.bro.touch.bytes.b351)->bit6 = 0;
        }
        break;
    case 0x3A:
        if (--sub->u.bro.counter == 0)
        {
            obj_set_id((struct FieldObj *)sub, 0x1001);
            obj_release_oam(obj->heapBufs[0]);
            obj->gfxState = 0;
            ((struct Bit0Only *)&obj->state246.byte)->b0 = 1;
        }
        break;
    case 0x3E:
        if (!(((struct PairSprite *)sub->sprite)->flags12.byte & 8))
            break;
        ((struct StateLo3 *)&sub->flags.bytes.b214)->lo3 = 2;
        sub->touch.bits.dir = 5;
        motion_obj_set_move_target((struct FieldObj *)sub, 0xC, 0x75 >> (((u32)obj->flagsFB << 29) >> 31),
                                   -1);
        obj_set_id((struct FieldObj *)sub, 0x1002);
        sub->flags.bits.airborne = 0;
        sub->u.bro.counter = 0;
        sub->action = 0x3F;
        break;
    case 0x3F:
        sub->u.bro.counter++;
        if (sub->u.bro.counter &
            ((2 << (((u32)obj->flagsFB << 29) >> 31)) >> ((struct Bits20A *)&obj->flags20A)->b1))
            sub->touch.bits.dir++;
        motion_obj_step_motion((struct FieldObj *)sub);
        update_linked_pos(sub, obj->entries, 0, 0);
        ((struct PairVtbl *)((u8 *)sub->klass))
            ->step38.fn((u8 *)sub + ((struct PairVtbl *)((u8 *)sub->klass))->step38.offset, 1);
        if (sub->speedZ < 0)
        {
            sub->zOffset = sub->prev.zOffset;
            dir = sub->touch.bits.dir;
            if (dir == (sub->heading >> 5))
            {
                obj->gfxState = 0;
                ((struct Bit0Only *)&obj->state246.byte)->b0 = 1;
            }
        }
        break;
    case 0x46:
    case 0x47:
        break;
    case 0x48:
        motion_obj_step_motion((struct FieldObj *)sub);
        update_linked_pos(sub, obj->entries, 0, 0);
        ((struct PairVtbl *)((u8 *)sub->klass))
            ->step38.fn((u8 *)sub + ((struct PairVtbl *)((u8 *)sub->klass))->step38.offset, 1);
        if (sub->speedZ < 0)
        {
            sub->zOffset = sub->prev.zOffset;
            ((struct Bits352 *)&sub->u.bro.touch.bytes.b351)->bit7 = 0;
            obj->gfxState = 0;
            ((struct Bit0Only *)&obj->state246.byte)->b0 = 1;
        }
        break;
    case 0x6B:
        step = gKindTable14a8[sub->u.bro.counter / 4];
        last = step & 0x80;
        recA = ((struct PairSprite *)sub->sprite)->byte21;
        recB = ((struct PairSprite *)sub->sprite)->unk23;
        entry = step & 0x7F;
        id = gIdTable14b4[entry + ((sub->u.bro.flags.bytes.b359 >> 5) << 1)];
        obj_set_id((struct FieldObj *)sub, id);
        obj_load_record((struct Sprite *)((struct PairSprite *)sub->sprite), recA, recB, NULL, 0);
        ((struct PairSprite *)sub->sprite)->half6 =
            gIdTable14b4[(entry + ((sub->u.bro.flags.bytes.b359 >> 5) << 1)) + 1];
        if (last != 0)
        {
            obj->gfxState = 0;
            ((struct Bit0Only *)&obj->state246.byte)->b0 = 1;
        }
        else
        {
            sub->u.bro.counter++;
        }
        break;
    case 0xF:
        if (((s8)sub->blinkTimer) == 0)
        {
            obj->gfxState = 0;
            ((struct Bit0Only *)&obj->state246.byte)->b0 = 1;
        }
        break;
    }
}

extern const u8 gPairSpriteCodeTable[];
extern const u16 gPairSpriteIdTable[];

/* Moves a pair together (the "moves together" branch of step_sub_pair) for the current
 * state of subB: the states of subB alone, the states where subB follows subA, the
 * sprite-frame states of subA, and the states that end the pair's action (state246 bit 0). */
void update_sub_pair_d6ec(struct Room *pair)
{
    u8 frameCode;
    u8 lastFrame;
    u8 recordA;
    u8 recordB;
    u32 spriteIndex;
    u16 spriteId;
    struct FieldObj *sub;

    switch ((s16)pair->subB->action)
    {
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13:
    case 0x17:
    case 0x18:
    case 0x1B:
    case 0x1C:
    case 0x1D:
    case 0x1E:
    case 0x1F:
    case 0x20:
    case 0x25:
    case 0x26:
    case 0x3B:
    case 0x40:
    case 0x41:
    case 0x42:
    case 0x43:
    case 0x44:
    case 0x45:
    case 0x51:
    case 0x52:
    case 0x53:
    case 0x54:
    case 0x56:
    case 0x57:
    case 0x59:
    case 0x5C:
    case 0x5D:
    case 0x5E:
    case 0x5F:
        motion_obj_step_motion((struct FieldObj *)pair->subB);
        update_linked_pos(pair->subB, pair->entries, 0, 0);
        break;
    case 0x19:
    case 0x1A:
    case 0x24:
        motion_obj_step_motion((struct FieldObj *)pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        pair->subB->touch.bits.onUpperFloor = pair->subA->touch.bits.onUpperFloor;
        pair->subB->touch.bits.dir = pair->subA->touch.bits.dir;
        pair->subB->heading = pair->subA->heading;
        pair->subB->posX = pair->subA->posX;
        pair->subB->posY = pair->subA->posY;
        pair->subB->posZ = pair->subA->posZ;
        pair->subB->zOffset = pair->subA->zOffset + 0x1C00;
        pair->subB->cellX = ((u32)pair->subA->cellX);
        pair->subB->cellY = ((u32)pair->subA->cellY);
        break;
    case 0x65:
    case 0x66:
    case 0x67:
    case 0x68:
    case 0x69:
    case 0x6A:
        motion_obj_step_motion((struct FieldObj *)pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        break;
    case 0x6B:
        /* Advance subA's sprite animation one frame code; the code's low 7 bits pick the sprite id,
         * bit 7 marks the last frame, which ends the pair's action. */
        frameCode = gPairSpriteCodeTable[pair->subA->u.bro.counter / 4];
        lastFrame = frameCode & 0x80;
        recordA = ((struct PairSprite *)pair->subA->sprite)->byte21;
        recordB = ((struct PairSprite *)pair->subA->sprite)->unk23;
        spriteIndex = frameCode & 0x7F;
        spriteId = gPairSpriteIdTable[spriteIndex + ((pair->subA->u.bro.flags.bytes.b359 >> 5) << 1)];
        obj_set_id((struct FieldObj *)pair->subA, spriteId);
        obj_load_record((struct Sprite *)((struct PairSprite *)pair->subA->sprite), recordA, recordB, NULL,
                        0);
        ((struct PairSprite *)pair->subA->sprite)->half6 =
            gPairSpriteIdTable[(spriteIndex + ((pair->subA->u.bro.flags.bytes.b359 >> 5) << 1)) + 1];
        if (lastFrame != 0)
        {
            pair->gfxState = 0;
            ((struct Bit0Only *)&pair->state246.byte)->b0 = 1;
        }
        else
        {
            pair->subA->u.bro.counter++;
        }
        break;
    case 0x48:
    case 0x58:
        motion_obj_step_motion((struct FieldObj *)pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        sub = pair->subA;
        if (sub->speedZ < 0)
        {
            sub->zOffset = sub->prev.zOffset;
            pair->gfxState = 0;
            ((struct Bit0Only *)&pair->state246.byte)->b0 = 1;
        }
        break;
    case 0xF:
        ((struct PairSprite *)pair->subB->sprite)->flags12.bits.bit4 = 1;
        if (((s8)pair->subA->blinkTimer) == -1)
        {
            pair->subB->flags.bits.stoppedByTiles = 1;
            pair->subB->flags.bits.airborne = 0;
            pair->subB->flags.bits.unk20D_6 = 1;
            pair->gfxState = 0;
            ((struct Bit0Only *)&pair->state246.byte)->b0 = 1;
        }
        break;
    default:
        motion_obj_step_motion((struct FieldObj *)pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        motion_obj_step_motion((struct FieldObj *)pair->subB);
        update_linked_pos(pair->subB, pair->entries, 0, 0);
        break;
    }
}
